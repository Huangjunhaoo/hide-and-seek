#include "readable_audio_frame_orchestrator.hpp"
#include <cmath>
namespace lf_audio_frame {
namespace {
float unit(float x){return x<=0.f?0.f:x>=1.f?1.f:x;}
float smooth(float x,float target){return std::fma(target-x,.003000000026077032f,x);}
float limited_smooth(float x,float target){return std::fmin(smooth(x,target),1.f);}
lf_shared::Pair scale(lf_shared::Pair x,float gain){return {x.left*gain,x.right*gain};}
lf_shared::Pair add_weighted(lf_shared::Pair a,float wa,lf_shared::Pair b,float wb){float l=a.left*wa,r=a.right*wa;return {std::fma(b.left,wb,l),std::fma(wb,b.right,r)};}
float precondition(int32_t input,float scale){float x=float(input)*scale;float square=x*x;float denominator=std::fma(square,9.f,27.f);return ((square+27.f)*x)/denominator;}
bool valid(const lf_shared::Targets& p){
 const float* glue=&p.glue.normalized_glue;for(unsigned i=0;i<5;++i)if(!std::isfinite(glue[i]))return false;
 if(!std::isfinite(p.input_fade_step)||!std::isfinite(p.serial_wet_target)||!std::isfinite(p.serial_dry_target))return false;
 for(const auto& s:p.slot)if(!std::isfinite(s.eq_target)||s.eq_target<0||s.eq_target>1.01f||!std::isfinite(s.bus_weight_target)||!std::isfinite(s.modify_consumer)||!std::isfinite(s.selected_slew)||s.mode>12)return false;
 return true;
}
}
int begin_frame(lf_shared::State& s,const int32_t input[2],const lf_shared::Targets& target,Stages& c){
 if(!valid(target))return -1;c={};c.targets=target;
 s.input_fade=unit(s.input_fade+target.input_fade_step);float input_scale=s.input_fade>=1.f?0x1p-31f:s.input_fade<=0.f?0.f:s.input_fade*0x1p-31f;
 c.frame.dry={precondition(input[0],input_scale),precondition(input[1],input_scale)};
 glue_stream_control_step(s.glue.stream,target.glue.normalized_glue);
 output_smooth_controls(s.glue.output_controls,{target.glue.dry_mix,target.glue.effect_gate_selector,target.glue.wet_mix,target.glue.master_wet});
 c.frame.eq_gate=s.glue.output_controls.effect_gate;
 for(unsigned j=0;j<2;++j){s.slot[j].eq_position=limited_smooth(s.slot[j].eq_position,target.slot[j].eq_target);s.slot[j].bus_weight=limited_smooth(s.slot[j].bus_weight,target.slot[j].bus_weight_target);}
 s.serial_wet_mix=smooth(s.serial_wet_mix,target.serial_wet_target);s.serial_dry_mix=smooth(s.serial_dry_mix,target.serial_dry_target);
 s.write_index=(s.write_index+1)&65535;c.frame.write_index=s.write_index;
 c.order[0]=target.route==2?1:0;c.order[1]=1-c.order[0];c.serial=(target.route&~uint32_t(2))==0;c.frame.slot_order[0]=c.order[0];c.frame.slot_order[1]=c.order[1];
 c.serial_dry_gain=std::fmin(std::fma(1.f-s.slot[c.order[0]].amount_consumer,1.f-c.frame.eq_gate,s.serial_dry_mix),1.f);c.stage=1;return 0;
}
int request_slot(lf_shared::State& s,Stages& c,uint32_t slot,lf_shared::LeafRequest& request){
 if(c.stage!=1||c.completed>=2||slot!=c.order[c.completed])return -5;
 if(c.serial){if(c.completed==0)s.slot_input[slot]=c.frame.dry;else s.slot_input[slot]=add_weighted(c.frame.dry,c.serial_dry_gain,s.slot_output[c.order[0]],s.serial_wet_mix);}
 else if(c.completed==0){s.slot_input[0]=scale(c.frame.dry,s.slot[0].engage_fade);s.slot_input[1]=scale(c.frame.dry,s.slot[1].engage_fade);}
 auto& v=s.slot[slot];const auto& p=c.targets.slot[slot];
 v.engage_fade=unit(v.engage_fade+(p.engage?.003000000026077032f:-.003000000026077032f));
 v.hold_mix=std::fmax(std::fmin(v.hold_mix+(p.hold?.003000000026077032f:-.003000000026077032f),1.f),0.f);
 v.mode_fade=unit(v.mode_fade+(p.changing==1?-.003000000026077032f:.003000000026077032f));
 float next_amount=v.amount_fade+(p.modify_consumer>.0010000000474974513f?.003000000026077032f:-.003000000026077032f);float effective_amount;
 if(next_amount<=0.f){next_amount=0.f;effective_amount=0.f;}
 else if(next_amount>=1.f){next_amount=1.f;effective_amount=v.engage_fade;}
 else effective_amount=next_amount*v.engage_fade;
 // The first branch must not multiply a possibly signed zero by mode_fade.
 const float input_gain=next_amount==0.f?0.f:next_amount==1.f?v.engage_fade*v.mode_fade:v.mode_fade*effective_amount;
 v.amount_fade=next_amount;v.amount_consumer=effective_amount;
 if(c.targets.configuration_override==1)v.amount_fade=effective_amount;
 v.input_level=unit(v.input_level+(effective_amount==0.f?p.selected_slew:-.004999999888241291f));
 request={};request.slot=slot;request.mode=p.clear?12:p.mode;request.write_index=s.write_index;request.dry_input=s.slot_input[slot];request.input=scale(request.dry_input,input_gain);request.hold_mix=v.hold_mix;request.amount_consumer=v.amount_consumer;request.input_level=v.input_level;request.eq_position=v.eq_position;
 c.request=request;c.frame.slot_input[slot]=request.dry_input;c.frame.leaf_input[slot]=request.input;c.stage=2;return 0;
}
int accept_leaf(lf_shared::State& s,Stages& c,const lf_shared::LeafResult* result){
 if(c.stage!=2)return -5;
 if(c.request.mode!=12){if(!result)return -2;if(!std::isfinite(result->wet.left)||!std::isfinite(result->wet.right)||!std::isfinite(result->amount_consumer_after))return -4;s.leaf_scratch=result->wet;s.slot[c.request.slot].amount_consumer=result->amount_consumer_after;}
 c.frame.leaf_output[c.request.slot]=s.leaf_scratch;c.stage=3;return 0;
}
int finish_slot(lf_shared::State& s,Stages& c,const lf_shared::Math& math){
 if(c.stage!=3)return -5;unsigned slot=c.request.slot;auto& v=s.slot[slot];
 auto order=c.serial||c.completed!=0?lostfound_eq::Order::Shared:lostfound_eq::Order::Inline;
 v.coefficients=lostfound_eq::coefficients(v.eq_position,order,math.eq_exp,math.eq_context);
 float wet_fade=v.mode_fade;if(c.targets.configuration_override==1)wet_fade=v.mode_fade*v.engage_fade;
 const auto weights=lostfound_eq::weights(v.amount_consumer,wet_fade,c.frame.eq_gate);
 s.slot_output[slot]=lostfound_eq::process_pair(v.equalizer,v.coefficients,s.leaf_scratch,s.slot_input[slot],weights,order);c.frame.eq_output[slot]=s.slot_output[slot];++c.completed;c.stage=c.completed==2?4:1;return 0;
}
int finish_frame(lf_shared::State& s,Stages& c,lf_shared::Frame& frame,const lf_shared::Math& math){
 if(c.stage!=4)return -5;unsigned first=c.order[0],second=c.order[1];
 if(c.serial)s.slot[first].bus_weight=std::fmin((s.slot[first].bus_weight+1.f)-s.slot[second].amount_consumer,1.f);
 c.frame.bus=add_weighted(s.slot_output[second],s.slot[second].bus_weight,s.slot_output[first],s.slot[first].bus_weight);
 const float dry[2]={c.frame.dry.left,c.frame.dry.right},bus[2]={c.frame.bus.left,c.frame.bus.right};glue_stream_bus_step(s.glue.stream,bus,c.frame.glue.glue_bus,math.glue);
 const GlueOutputLimiterParameters params[2]{};c.frame.glue.output=output_process_pair(dry,c.frame.glue.glue_bus,s.glue.output_controls,params,s.glue.limiter);frame=c.frame;c.stage=5;return 0;
}
}
