#include "PluginProcessor.hpp"
#include "SyncIndicator.hpp"
#include <cstdio>
#include <cmath>
using namespace lf_plugin;
#define CHECK(x)do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(0)
struct Head:juce::AudioPlayHead{double bpm=120,ppq=0;juce::Optional<PositionInfo>getPosition()const override{PositionInfo v;v.setBpm(bpm);v.setPpqPosition(ppq);v.setIsPlaying(true);return v;}};
int main(){juce::ScopedJuceInitialiser_GUI gui;
 for(double bpm:{60.,100.,120.,180.,300.}){const double period=60000./bpm;unsigned pulses=0;bool old=false;for(unsigned i=0;i<unsigned(std::ceil(period*8));++i){bool on=beatLampAtTime(double(i),0,bpm);if(on&&!old)++pulses;old=on;}CHECK(pulses==8);for(unsigned n=0;n<8;++n){CHECK(beatLampAtTime(n*period+10,0,bpm));CHECK(!beatLampAtTime(n*period+period*.5,0,bpm));}}
 auto p=std::make_unique<Processor>();p->setExternalTempo(100);juce::AudioBuffer<float>b(2,0);juce::MidiBuffer midi;p->processBlock(b,midi);CHECK(p->synchronizedBPM()==100);p->observeIndicatorStart();const double origin=juce::Time::getMillisecondCounterHiRes();for(unsigned i=0;i<96;++i){const double now=origin+25.*i;p->observeIndicatorClock(now,true);if(i%24==0)CHECK(p->syncIndicatorLit(now+10));if(i%24==12)CHECK(!p->syncIndicatorLit(now+10));}CHECK(p->indicatorObservedBeats()==4);
 Head h;p->setPlayHead(&h);for(double ppq:{0.,.25,.75,1.,1.25,2.}){h.ppq=ppq;p->processBlock(b,midi);const bool on=p->syncIndicatorLit();CHECK(on==(ppq==0||ppq==1||ppq==2));}p->setPlayHead(nullptr);CHECK(p->getParameters().size()==ParameterCount);CHECK(p->midiStats().accepted==0);CHECK(p->failure()==0);
 std::puts("{\"passed\":true,\"BPMs\":[60,100,120,180,300],\"exactly_one_flash_per_quarter\":true,\"96_MIDI_ticks_four_beats\":true,\"host_PPQ_phase\":true,\"no_DSP_or_parameter_changes\":true}");return 0;}
