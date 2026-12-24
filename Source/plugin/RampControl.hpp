#pragma once
#include "ModifyControl.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace lf_plugin {
inline constexpr std::array<Parameter,5> rampTargets{LeftTime,LeftModify,Blend,RightModify,RightTime};
inline int rampTargetIndex(Parameter id) noexcept {
 for(unsigned i=0;i<rampTargets.size();++i)if(rampTargets[i]==id)return int(i);
 return -1;
}
inline float knobUnit(const Snapshot&s,Parameter id) noexcept {
 if(id==LeftModify||id==RightModify)return modifyUnit(s,id==RightModify);
 return get(s,id)/255.f;
}
inline void setKnobUnit(Snapshot&s,Parameter id,float unit) noexcept {
 if(id==LeftModify||id==RightModify)setModifyUnit(s,id==RightModify,unit);
 else set(s,id,unit*255.f);
}
struct RampMotion {
 double phase=0.;bool running=false;uint32_t configuration=0;uint64_t restartSerial=0;
 // Same explicit host speed law as the accepted Onward control layer.
 // This is not a measurement of the physical pedal's controller timing.
 static double travelSeconds(float speed) noexcept {return 8.*std::exp2(-6.*double(speed)/127.);}
 void synchronize(const Snapshot&s,bool hostBypassed,uint64_t serial) noexcept {
  const bool active=(s.flags&rampTargetsMask)&&get(s,RampEnabled)>=.5f&&!hostBypassed&&!(s.flags&1u)&&(s.panel.frame[11]&5u);
  const auto signature=s.flags&0x3beu; // target selection, bounce, sweep and polarity; speed edits preserve phase.
  if(!active||!running||configuration!=signature||restartSerial!=serial)phase=0.;
  configuration=signature;restartSerial=serial;running=active;
 }
 Snapshot effective(const Snapshot&base) const noexcept {
  if(!running)return base;
  auto result=base;
  double progress=get(base,RampBounce)>=.5f?1.-std::abs(1.-std::fmod(phase,2.)):std::min(phase,1.);
  if(get(base,RampPolarity)>=.5f)progress=1.-progress;
  const bool top=get(base,RampSweep)>=.5f;
  for(unsigned i=0;i<rampTargets.size();++i){
   if(!(base.flags&(1u<<(i+1))))continue;
   const auto id=rampTargets[i];const double knob=knobUnit(base,id),lo=top?knob:0.,hi=top?1.:knob;
   setKnobUnit(result,id,float(lo+(hi-lo)*progress));
  }
  return result;
 }
 void advance(const Snapshot&s,double seconds) noexcept {
  if(!running||!(seconds>0.)||!std::isfinite(seconds))return;
  const double next=phase+seconds/travelSeconds(get(s,RampSpeed));
  phase=get(s,RampBounce)>=.5f?std::fmod(next,2.):std::min(next,1.);
 }
};
}
