#include "readable_internal_control.hpp"
#include <algorithm>
#include <cmath>
namespace lf_control {
namespace {
float normalize(std::uint32_t raw){return std::fmin(std::fmax(float(double(raw)*.004),0.f),1.f);}
float exponential(float x,const Math& m){return m.exp_function?m.exp_function(x):std::exp(x);}
bool valid(const State& s,const ReceivedFrame& f,const ClockSnapshot& c,const Tables& t){
 for(float x:s.hemisphere)if(!(x==0.f||x==1.f))return false;
 const unsigned packed=f.byte[9];for(unsigned shift:{0u,2u,4u})if(((packed>>shift)&3u)==0)return false;
 for(auto x:f.extended)if(x>255)return false;
 if(!(c.effective_period>=0.f&&c.effective_period<=2147483648.f))return false;
 for(unsigned i=0;i<14;++i)if(!(t.subdivision[i]>0.f&&std::isfinite(t.subdivision[i])&&t.delay[i]>0.f&&std::isfinite(t.delay[i])))return false;return true;
}
float clip_blend(int selector){return selector==0?.10000000149011612f:selector==1?0.f:1.f;}
}
bool derive(State& state,const ReceivedFrame& f,const ClockSnapshot& clock,const Tables& tables,Targets& out,const Math& math) noexcept {
 if(!valid(state,f,clock,tables))return false;Targets next{};
 for(unsigned i=0;i<6;++i){next.normalized_front[i]=normalize(f.byte[i+1]);next.normalized_extended[i]=normalize(f.extended[i]);}
 const unsigned flags10=f.byte[10],flags11=f.byte[11],packed=f.byte[9],options=f.extended[6];
 next.route=((packed>>2)&3u)-1;next.clock_source=f.byte[13]==0?0:f.byte[13]==1?1:2;next.free_clock=next.clock_source==0&&((flags10>>2)&1u)==0;
 next.flag10_bit1=(flags10>>1)&1u;next.flag11_bit4=(flags11>>4)&1u;next.flag11_bit7=flags11>>7;
 for(unsigned i=0;i<3;++i)next.selector[i]=int((options>>(2*i))&3u)-1;
 next.extended_mirror[0]=f.extended[7];next.extended_mirror[1]=f.extended[8];
 const float wet_normalized=float(double(f.byte[12])*.004);float wet_exponent=wet_normalized-.5f;wet_exponent=wet_exponent*.6000000238418579f;wet_exponent=wet_exponent*2.3025851249694824f;next.wet_volume=exponential(wet_exponent,math);
 next.period=std::fmax(next.clock_source==0?16384.f:clock.effective_period,100.f);
 next.common_slew=next.free_clock?1.1962790267716628e-5f:.5f/next.period;next.qbase=next.free_clock?1.f:next.period*.0000152587890625f;
 for(unsigned slot=0;slot<2;++slot) {
  auto& p=next.slot[slot];const unsigned raw_modify=f.byte[slot?6:4],raw_time=f.byte[slot?3:1];const float time=next.normalized_front[slot?2:0],alt=next.normalized_extended[slot?2:0];
  if(raw_modify<=112)state.hemisphere[slot]=0.f;else if(raw_modify>=138)state.hemisphere[slot]=1.f;
  const int distance=std::abs(int(raw_modify)-127);const int amount=std::max((22*distance-255)/10,0);
  p.modify=normalize(std::uint32_t(amount))*1.0099999904632568f;p.time=time*1.0099999904632568f;p.alt=alt*1.0099999904632568f;
  const unsigned family=((packed>>(slot?4:0))&3u)-1;const unsigned bank=slot?(((flags10>>3)&1u)*6u):((1u-((flags10>>4)&1u))*6u);
  p.pending_mode=family*2u+std::uint32_t(state.hemisphere[slot])+bank;p.hold=(flags11>>(slot?1:3))&1u;p.engaged=(flags11>>(slot?0:2))&1u;p.amount_active=amount>0?p.engaged:0;
  p.clip_blend=clip_blend(next.selector[slot?2:0]);const float spread_enable=float((~(flags10>>6))&1u);p.spread=slot?(next.selector[1]==0?0.f:spread_enable):(next.selector[1]==0||next.selector[1]==1?spread_enable:0.f);
  p.time_index=next.clock_source==2?std::min(raw_time,12u):(raw_time*13u)>>8;p.alt_index=unsigned(alt*13.f);
  if(next.free_clock) {
   p.resampler_time=std::fmax(std::fma(time*time,1.96875f,.03125f),.03125f);p.subdivision=1.f;
   p.phase_rate=exponential(time*4.382026672363281f,math)*3.999999989900971e-6f;
   p.onset_rate=exponential((1.f-time)*4.382026672363281f,math)*3.999999989900971e-6f;
   p.alt_rate=exponential((1.f-alt)*4.382026672363281f,math)*3.999999989900971e-6f;
  } else {
   p.subdivision=tables.subdivision[p.time_index];p.phase_rate=1.f/next.period;p.onset_rate=1.f/(next.period*p.subdivision);p.alt_rate=1.f/(next.period*tables.subdivision[p.alt_index]);
   float target=(next.period*.0000152587890625f)*tables.delay[p.time_index];while(target>0.f&&target<.03125f)target=target+target;p.resampler_time=std::fmax(target,.03125f);
  }
 }
 out=next;return true;
}
}
extern "C" unsigned lf_internal_control_state_bytes(){return sizeof(lf_control::State);}extern "C" unsigned lf_internal_control_frame_bytes(){return sizeof(lf_control::ReceivedFrame);}extern "C" unsigned lf_internal_control_targets_bytes(){return sizeof(lf_control::Targets);}extern "C" unsigned lf_internal_control_tables_bytes(){return sizeof(lf_control::Tables);}
extern "C" int lf_internal_control_derive(lf_control::State* s,const lf_control::ReceivedFrame* f,const lf_control::ClockSnapshot* c,const lf_control::Tables* t,lf_control::Targets* o,const lf_control::Math* m){if(!s||!f||!c||!t||!o)return 1;return lf_control::derive(*s,*f,*c,*t,*o,m?*m:lf_control::Math{})?0:1;}

namespace lf_control {
bool derive_mix(const Targets& control,const CommittedSnapshot& committed,MixTargets& out,const MixMath& math) noexcept {
 const auto unit=[](float x){return x>=0.f&&x<=1.f;};
 if(control.route>2||committed.route>2||committed.flag10_bit1>1||control.flag10_bit1>1||control.flag11_bit4>1)return false;
 for(float x:control.normalized_front)if(!unit(x))return false;for(float x:control.normalized_extended)if(!unit(x))return false;
 for(unsigned i=0;i<2;++i)if(control.slot[i].pending_mode>11||committed.mode[i]>12||committed.request[i]>1||control.slot[i].engaged>1||control.slot[i].amount_active>1||!unit(control.slot[i].spread)||!unit(committed.spread[i]))return false;
 MixTargets next{};const bool engaged[2]={control.slot[0].engaged!=0,control.slot[1].engaged!=0};
 const float blend=control.normalized_front[4];float left=control.route==2?blend:1.f-blend,right=control.route==2?1.f-blend:blend;
 float normalization=1.f;
 if(engaged[0]&&engaged[1]) {
  const float squared=std::fma(left,left,right*right);if(squared!=0.f){const float root=math.sqrt_function?math.sqrt_function(squared):std::sqrt(squared);normalization=1.f/root;}
 } else {if(!engaged[0])right=1.f;if(!engaged[1])left=1.f;}
 next.blend_gain[0]=normalization*left;next.blend_gain[1]=normalization*right;
 next.blend_target[0]=next.blend_gain[0]*1.0099999904632568f;next.blend_target[1]=next.blend_gain[1]*1.0099999904632568f;
 const float mix=control.normalized_front[1],dry=1.f-mix;
 if(control.flag11_bit4){next.dry_mix=0.f;next.wet_mix=mix;}else{next.dry_mix=std::fmin(dry+dry,1.f);next.wet_mix=std::fmin(mix+mix,1.f);}
 next.glue=control.normalized_extended[4];next.shared_gate_target=next.glue>0.f&&((engaged[0]&&!control.slot[0].amount_active)||(engaged[1]&&!control.slot[1].amount_active))?1.f:0.f;
 if(engaged[0]&&engaged[1]) {const float spill=control.normalized_extended[1];const float squared=spill*spill;const float root=math.sqrt_function?math.sqrt_function(squared+1.f):std::sqrt(squared+1.f);next.spill_normalizer=1.f/root;next.spill_gain=spill*next.spill_normalizer;}
 next.eq_target[0]=control.normalized_extended[3]*1.0099999904632568f;next.eq_target[1]=control.normalized_extended[5]*1.0099999904632568f;next.engagement_delta=engaged[0]||engaged[1]?.004999999888241291f:-.004999999888241291f;
 const bool both=control.route!=committed.route||control.flag10_bit1!=committed.flag10_bit1;
 for(unsigned i=0;i<2;++i)next.request[i]=committed.request[i]||both||control.slot[i].pending_mode!=committed.mode[i]||control.slot[i].spread!=committed.spread[i]?1u:0u;
 out=next;return true;
}
}
extern "C" unsigned lf_internal_control_mix_bytes(){return sizeof(lf_control::MixTargets);}extern "C" unsigned lf_internal_control_committed_bytes(){return sizeof(lf_control::CommittedSnapshot);}
extern "C" int lf_internal_control_derive_mix(const lf_control::Targets* t,const lf_control::CommittedSnapshot* c,lf_control::MixTargets* o,const lf_control::MixMath* m){if(!t||!c||!o)return 1;return lf_control::derive_mix(*t,*c,*o,m?*m:lf_control::MixMath{})?0:1;}
