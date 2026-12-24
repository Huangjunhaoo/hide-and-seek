#pragma once
#include "Controls.hpp"
#include <algorithm>
#include <cmath>
namespace lf_plugin {
// Display/control adapter only. The native amount equation and DSP stay frozen.
inline float modifyUnit(unsigned raw) noexcept {
 const int amount=std::max((22*std::abs(int(raw)-127)-255)/10,0);
 return std::clamp(float(double(amount)*.004),0.f,1.f);
}
inline float modifyUnit(const Snapshot&s,unsigned slot)noexcept{return modifyUnit(s.panel.frame[slot?6:4]);}
inline void setModifyUnit(Snapshot&s,unsigned slot,float value)noexcept{
 if(slot>1||!std::isfinite(value))return;
 const bool b=((s.panel.hemisphere>>slot)&1u)!=0;const float target=std::clamp(value,0.f,1.f);
 unsigned best=b?139u:115u;float error=std::abs(modifyUnit(best)-target);
 const int center=int(std::lround((double(target)*2500.+255.)/22.));
 for(int d=std::max(12,center-2);d<=std::min(128,center+2);++d){
  const int candidate=127+(b?d:-d);if(candidate<0||candidate>255)continue;
  const float delta=std::abs(modifyUnit(unsigned(candidate))-target);
  if(delta<error){error=delta;best=unsigned(candidate);}
 }
 // Keep the selected algorithm's hemisphere even in the zero-amount deadband.
 s.panel.frame[slot?6:4]=uint8_t(best);
}
}
