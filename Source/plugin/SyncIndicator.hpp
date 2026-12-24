#pragma once
#include <algorithm>
#include <cmath>
namespace lf_plugin {
inline bool beatLampAtPhase(double quarterBeats,double bpm)noexcept{
 if(!std::isfinite(quarterBeats)||!std::isfinite(bpm)||bpm<=0)return false;
 const double period=60000./bpm,window=std::min(65.,period*.28);
 const double fraction=quarterBeats-std::floor(quarterBeats);
 return fraction*period<window;
}
inline bool beatLampAtTime(double milliseconds,double origin,double bpm)noexcept{
 if(!std::isfinite(milliseconds)||!std::isfinite(origin)||!std::isfinite(bpm)||bpm<=0)return false;
 return beatLampAtPhase(std::max(0.,milliseconds-origin)*bpm/60000.,bpm);
}
}
