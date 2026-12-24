#pragma once
#include "Controls.hpp"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
namespace lf_plugin {
struct ModeDescription {const char*name;const char*time;const char*modify;const char*alt;};
inline constexpr ModeDescription descriptions[]={
 {"Slow-verb","Size","Decay","Diffusion"},
 {"Useful Ambience","Size","Decay","Diffusion"},
 {"Orchestral Swell","Swell Time","Pitch","Feedback"},
 {"Pitch Repeater","Delay","Pitch","Number of Repeats"},
 {"Pinging Phaser","Rate","Poles","Resonance"},
 {"Spectral Modulator","Rate","Depth","Resonance"},
 {"Tape Echo","Delay Time","Feedback","Stability"},
 {"Grain Tumbler","Grain Size","Feedback","Grain Shape"},
 {"Impulse Synthesizer","Portamento","Texture","Attack / Release"},
 {"Sympathetic Resonator","Onset","Feedback","Octave"},
 {"Ensemble Expander","Rate","Depth","Number of Voices"},
 {"Gen Lite","Rate","Depth","Crinkles and Snags"}
};
inline bool timeHasNote(unsigned algorithm)noexcept{return algorithm==3||algorithm==6;}
inline juce::String noteForBeats(double beats){
 struct Note{double beats;const char*text;};
 static constexpr Note notes[]={{.125,"1/32"},{.25,"1/16"},{1./3,"1/8T"},{.5,"1/8"},{2./3,"1/4T"},{.75,"1/8D"},{1,"1/4"},{4./3,"1/2T"},{1.5,"1/4D"},{2,"1/2"},{8./3,"1/1T"},{3,"1/2D"},{4,"1/1"},{16./3,"2/1T"},{6,"1/1D"},{8,"2/1"},{16,"4/1"}};
 for(const auto&n:notes)if(std::abs(beats-n.beats)<.0001)return n.text;
 return juce::String(beats,2)+" beats";
}
inline juce::String timeNote(const Snapshot&s,unsigned slot,unsigned raw,double bpm){
 if(get(s,Sync)<.5f||!timeHasNote(mode(s.panel,slot)))return {};
 static constexpr double divisions[]={.125,.25,.33333298563957214,.5,.6666666865348816,.75,1,1.3333333730697632,1.5,2,3,4,8};
 double beats=divisions[std::min((raw*13u)>>8,12u)];
 const double period=std::clamp(std::round(31250.*60./std::max(1.,bpm)),100.,1048576.);
 // Native short-delay folding doubles the subdivision, rather than clipping it.
 while((period/65536.)*beats<.03125)beats*=2;
 return noteForBeats(beats);
}
inline juce::String parameterDisplay(const Snapshot&s,Parameter id,float unit,double bpm){
 if(id==LeftTime||id==RightTime){auto note=timeNote(s,id==RightTime,unsigned(std::lround(std::clamp(unit,0.f,1.f)*255)),bpm);if(note.isNotEmpty())return note;}
 return juce::String(int(std::lround(unit*100.f)))+"%";
}
inline float noteInput(const Snapshot&s,Parameter id,const juce::String&text,double bpm){
 if((id!=LeftTime&&id!=RightTime)||get(s,Sync)<.5f||!text.containsChar('/'))return -1;
 const auto wanted=text.removeCharacters(" ").toUpperCase();const auto slot=id==RightTime;const int old=int(get(s,id));int selected=-1,best=1000;
 for(unsigned raw=0;raw<256;++raw)if(timeNote(s,slot,raw,bpm).toUpperCase()==wanted&&std::abs(int(raw)-old)<best){best=std::abs(int(raw)-old);selected=int(raw);}
 return selected<0?-1.f:float(selected)/255.f;
}
// Short display labels only; native parameter maps and tempo readouts are unchanged.
inline constexpr const char*shortParameterNames[][3]={
 {"Size","Decay","Diffusion"},{"Size","Decay","Diffusion"},
 {"Swell","Pitch","Feedback"},{"Delay","Pitch","Repeats"},
 {"Rate","Poles","Resonance"},{"Rate","Depth","Resonance"},
 {"Delay","Feedback","Stability"},{"Size","Feedback","Shape"},
 {"Portamento","Texture","Envelope"},{"Onset","Feedback","Octave"},
 {"Rate","Depth","Voices"},{"Rate","Depth","Wear"}
};
inline juce::String parameterTooltip(const Snapshot&s,Parameter id,float,double){
 int slot=-1,role=-1;
 if(id>=LeftTime&&id<=LeftAlt){slot=0;role=int(id)-int(LeftTime);}
 if(id>=RightTime&&id<=RightAlt){slot=1;role=int(id)-int(RightTime);}
 return slot<0?juce::String():juce::String(shortParameterNames[mode(s.panel,unsigned(slot))][role]);
}
}
