#include "readable_shared_chain.hpp"
#include <cmath>
namespace lf_shared {
namespace {
float unit(float x){return x<=0.f?0.f:x>=1.f?1.f:x;}
float smooth(float x,float target){return std::fma(target-x,.003000000026077032f,x);}
float limited_smooth(float x,float target){return std::fmin(smooth(x,target),1.f);}
Pair scale(Pair x,float gain){return {x.left*gain,x.right*gain};}
Pair add_weighted(Pair a,float weight_a,Pair b,float weight_b){float l=a.left*weight_a,r=a.right*weight_a;return {std::fma(b.left,weight_b,l),std::fma(weight_b,b.right,r)};}
float precondition(int32_t input,float scale){float x=float(input)*scale;float square=x*x;float denominator=std::fma(square,9.f,27.f);return ((square+27.f)*x)/denominator;}
bool valid(const Targets& p){
 const float* glue=&p.glue.normalized_glue;for(unsigned i=0;i<5;++i)if(!std::isfinite(glue[i]))return false;
 if(!std::isfinite(p.input_fade_step)||!std::isfinite(p.serial_wet_target)||!std::isfinite(p.serial_dry_target))return false;
 for(const SlotTargets& s:p.slot)if(!std::isfinite(s.eq_target)||s.eq_target<0||s.eq_target>1.01f||!std::isfinite(s.bus_weight_target)||!std::isfinite(s.modify_consumer)||!std::isfinite(s.selected_slew)||s.mode>12)return false;
 return true;
}
int run_slot(State& s,unsigned slot,const Targets& t,LeafFunction leaf,void* context,Frame& frame,const Math& math,lostfound_eq::Order order){
 SlotState& v=s.slot[slot];const SlotTargets& p=t.slot[slot];
 v.engage_fade=unit(v.engage_fade+(p.engage?.003000000026077032f:-.003000000026077032f));
 v.hold_mix=std::fmax(std::fmin(v.hold_mix+(p.hold?.003000000026077032f:-.003000000026077032f),1.f),0.f);
 v.mode_fade=unit(v.mode_fade+(p.changing==1?-.003000000026077032f:.003000000026077032f));
 float next_amount=v.amount_fade+(p.modify_consumer>.0010000000474974513f?.003000000026077032f:-.003000000026077032f);
 float effective_amount,input_gain;
 if(next_amount<=0.f){next_amount=0.f;effective_amount=0.f;input_gain=0.f;}
 else if(next_amount>=1.f){next_amount=1.f;effective_amount=v.engage_fade;input_gain=v.engage_fade*v.mode_fade;}
 else {effective_amount=next_amount*v.engage_fade;input_gain=v.mode_fade*effective_amount;}
 v.amount_fade=next_amount;v.amount_consumer=effective_amount;float wet_fade=v.mode_fade;
 if(t.configuration_override==1){wet_fade=v.mode_fade*v.engage_fade;v.amount_fade=effective_amount;}
 v.input_level=unit(v.input_level+(effective_amount==0.f?p.selected_slew:-.004999999888241291f));
 LeafRequest request;request.slot=slot;request.mode=p.clear?12:p.mode;request.write_index=s.write_index;request.dry_input=s.slot_input[slot];request.input=scale(request.dry_input,input_gain);request.hold_mix=v.hold_mix;request.amount_consumer=v.amount_consumer;request.input_level=v.input_level;request.eq_position=v.eq_position;
 frame.slot_input[slot]=request.dry_input;frame.leaf_input[slot]=request.input;
 if(request.mode!=12){if(!leaf)return -2;LeafResult result{s.leaf_scratch,v.amount_consumer};int status=leaf(&request,&result,context);if(status)return -3;if(!std::isfinite(result.wet.left)||!std::isfinite(result.wet.right)||!std::isfinite(result.amount_consumer_after))return -4;s.leaf_scratch=result.wet;v.amount_consumer=result.amount_consumer_after;}
 frame.leaf_output[slot]=s.leaf_scratch;v.coefficients=lostfound_eq::coefficients(v.eq_position,order,math.eq_exp,math.eq_context);
 const auto weights=lostfound_eq::weights(v.amount_consumer,wet_fade,frame.eq_gate);
 s.slot_output[slot]=lostfound_eq::process_pair(v.equalizer,v.coefficients,s.leaf_scratch,s.slot_input[slot],weights,order);frame.eq_output[slot]=s.slot_output[slot];return 0;
}
}
int process(State& s,const int32_t input[2],const Targets& target,LeafFunction leaf,void* context,Frame& frame,const Math& math){
 if(!valid(target))return -1;frame={};s.input_fade=unit(s.input_fade+target.input_fade_step);float input_scale=s.input_fade>=1.f?0x1p-31f:s.input_fade<=0.f?0.f:s.input_fade*0x1p-31f;
 frame.dry={precondition(input[0],input_scale),precondition(input[1],input_scale)};
 frame.eq_gate=lostfound_eq::advance_gate(s.glue.output_controls.effect_gate,target.glue.effect_gate_selector);
 for(unsigned j=0;j<2;++j){s.slot[j].eq_position=limited_smooth(s.slot[j].eq_position,target.slot[j].eq_target);s.slot[j].bus_weight=limited_smooth(s.slot[j].bus_weight,target.slot[j].bus_weight_target);}
 s.serial_wet_mix=smooth(s.serial_wet_mix,target.serial_wet_target);s.serial_dry_mix=smooth(s.serial_dry_mix,target.serial_dry_target);
 s.write_index=(s.write_index+1)&65535;frame.write_index=s.write_index;
 const unsigned first=target.route==2?1:0,second=1-first;const bool serial=(target.route&~uint32_t(2))==0;frame.slot_order[0]=first;frame.slot_order[1]=second;
 const float serial_dry_gain=std::fmin(std::fma(1.f-s.slot[first].amount_consumer,1.f-frame.eq_gate,s.serial_dry_mix),1.f);
 if(serial)s.slot_input[first]=frame.dry;
 else {s.slot_input[0]=scale(frame.dry,s.slot[0].engage_fade);s.slot_input[1]=scale(frame.dry,s.slot[1].engage_fade);}
 int status=run_slot(s,first,target,leaf,context,frame,math,serial?lostfound_eq::Order::Shared:lostfound_eq::Order::Inline);if(status)return status;
 if(serial)s.slot_input[second]=add_weighted(frame.dry,serial_dry_gain,s.slot_output[first],s.serial_wet_mix);
 status=run_slot(s,second,target,leaf,context,frame,math,lostfound_eq::Order::Shared);if(status)return status;
 if(serial)s.slot[first].bus_weight=std::fmin((s.slot[first].bus_weight+1.f)-s.slot[second].amount_consumer,1.f);
 frame.bus=add_weighted(s.slot_output[second],s.slot[second].bus_weight,s.slot_output[first],s.slot[first].bus_weight);
 const float dry[2]={frame.dry.left,frame.dry.right},bus[2]={frame.bus.left,frame.bus.right};glue_processor_process(s.glue,dry,bus,target.glue,frame.glue,math.glue);return 0;
}
}
extern "C" {
uint32_t readable_shared_chain_state_size(){return sizeof(lf_shared::State);}uint32_t readable_shared_chain_slot_size(){return sizeof(lf_shared::SlotState);}uint32_t readable_shared_chain_targets_size(){return sizeof(lf_shared::Targets);}uint32_t readable_shared_chain_frame_size(){return sizeof(lf_shared::Frame);}uint32_t readable_shared_chain_request_size(){return sizeof(lf_shared::LeafRequest);}uint32_t readable_shared_chain_result_size(){return sizeof(lf_shared::LeafResult);}
void readable_shared_chain_reset(lf_shared::State* s){if(s)*s=lf_shared::State{};}
int readable_shared_chain_process(lf_shared::State* s,const int32_t* input,const lf_shared::Targets* target,lf_shared::LeafFunction fn,void* context,lf_shared::Frame* out,const lf_shared::Math* math){if(!s||!input||!target||!out)return -1;return lf_shared::process(*s,input,*target,fn,context,*out,math?*math:lf_shared::Math{});}
int readable_shared_chain_process_block(lf_shared::State* s,const int32_t* input,const lf_shared::Targets* per_frame,const lf_shared::Targets* constant,lf_shared::LeafFunction fn,void* context,float* limited,int32_t* pcm,uint32_t frames,const lf_shared::Math* math){
 if(!frames)return 0;if(!s||!input||(!per_frame&&!constant))return -1;
 for(uint32_t n=0;n<frames;++n){const int32_t pair[2]={input[2*n],input[2*n+1]};lf_shared::Frame frame;int status=readable_shared_chain_process(s,pair,per_frame?per_frame+n:constant,fn,context,&frame,math);if(status)return status;if(limited){limited[2*n]=frame.glue.output.limited[0];limited[2*n+1]=frame.glue.output.limited[1];}if(pcm){pcm[2*n]=frame.glue.output.pcm[0];pcm[2*n+1]=frame.glue.output.pcm[1];}}
 return 0;
}
}
