#include "PluginProcessor.hpp"
#include "heap_thread.hpp"
#include <cstdio>
#include <cmath>
using namespace lf_plugin;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(){
 juce::ScopedJuceInitialiser_GUI gui;unsigned long long heap=0;double peak=0;
 for(unsigned mode=0;mode<12;++mode)for(unsigned sync=0;sync<2;++sync){
  Snapshot s;s.panel.selectMode(0,mode);s.panel.selectMode(1,(mode+5)%12);s.panel.frame[11]=5;setKnobUnit(s,LeftModify,.55f);setKnobUnit(s,RightModify,.65f);set(s,LeftTime,180);set(s,RightTime,170);set(s,Blend,180);set(s,Mix,160);set(s,MasterWet,120);set(s,Route,float(mode%3));set(s,Sync,float(sync));set(s,RampSpeed,127);set(s,RampBounce,1);for(unsigned i=0;i<5;++i)set(s,Parameter(RampLeftTime+i),1);
  auto p=std::make_unique<Processor>();CHECK(p->restoreSnapshot(s));p->prepareToPlay(48000,512);juce::AudioBuffer<float>b(2,512);juce::MidiBuffer midi;midi.ensureSize(128);constexpr unsigned sizes[]={1,31,32,127,257,512};unsigned at=0,nth=0;
  while(at<16000){const unsigned n=std::min(sizes[nth++%6],16000-at);b.setSize(2,int(n),false,false,true);for(int c=0;c<2;++c)for(unsigned i=0;i<n;++i)b.setSample(c,int(i),float(.018*std::sin((at+i)*6.283185307179586*(c?277.:220.)/48000.)));HostHeapCounts h;host_heap_begin();p->processBlock(b,midi);host_heap_end(&h);for(auto x:h.v)heap+=x;CHECK(p->failure()==0);for(int c=0;c<2;++c)for(unsigned i=0;i<n;++i){const double x=b.getSample(c,int(i));CHECK(std::isfinite(x));peak=std::max(peak,std::abs(x));}at+=n;}
  CHECK(encode(p->snapshot())==encode(s));CHECK(p->panelQueueFallbacksForTest()==0);CHECK(p->rampIsRunning());
  p->parameter(Bypass).setValueNotifyingHost(1);b.clear();p->processBlock(b,midi);CHECK(!p->rampIsRunning());CHECK((p->snapshot().flags&~1u)==s.flags);p->parameter(Bypass).setValueNotifyingHost(0);b.clear();p->processBlock(b,midi);CHECK(p->rampIsRunning());
  p->parameter(RampBounce).setValueNotifyingHost(0);for(unsigned i=0;i<200;++i){b.setSize(2,127,false,false,true);b.clear();p->processBlock(b,midi);}CHECK(std::abs(p->displayedKnobUnit(Blend)-knobUnit(s,Blend))<.005);
 }
 CHECK(heap==0&&peak>0&&peak<1);
 std::printf("{\"passed\":true,\"checks\":%u,\"all_12_modes_with_Ramp\":true,\"Sync_off_and_on\":true,\"block_sizes\":[1,31,32,127,257,512],\"audio_thread_heap_calls\":%llu,\"base_parameters_unchanged\":true,\"bypass_restart_and_one_shot_completion\":true,\"peak\":%.9g,\"device_access\":false}\n",checks,heap,peak);
}
