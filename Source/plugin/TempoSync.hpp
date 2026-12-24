#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace lf_plugin {
inline bool tempoValid(double bpm)noexcept{return std::isfinite(bpm)&&bpm>=1.&&bpm<=999.;}
// Single-producer timing window; timestamps may be seconds or audio samples.
struct MidiTempoWindow {
 double first=0,last=0;unsigned intervals=0;bool started=false;
 double tick(double position,double unitsPerSecond)noexcept{
  if(!started||position<=last||(position-last)>unitsPerSecond*2.){first=last=position;intervals=0;started=true;return 0;}
  last=position;if(++intervals<6)return 0;
  const double bpm=60.*unitsPerSecond*double(intervals)/(24.*(position-first));first=position;intervals=0;
  return tempoValid(bpm)?bpm:0.;
 }
};
}
