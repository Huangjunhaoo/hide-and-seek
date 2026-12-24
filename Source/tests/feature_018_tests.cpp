#include "PluginProcessor.hpp"
#include "ParameterDescriptions.hpp"
#include "heap_thread.hpp"
#include <cstdio>
#include <cmath>
#include <cstring>
using namespace lf_plugin;
static unsigned checks=0;
#define CHECK(v) do{++checks;if(!(v)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#v);return 1;}}while(0)
static Snapshot tape(bool trails=true,bool both=false){Snapshot s;s.panel.selectMode(0,0);s.panel.selectMode(1,6);s.panel.frame[11]=both?5:1;s.panel.frame[2]=254;s.panel.frame[3]=80;s.panel.frame[5]=254;s.panel.frame[12]=128;s.outputDB=-20.2f;set(s,Route,1);setModifyUnit(s,0,.6f);setModifyUnit(s,1,.75f);set(s,Trails,trails?1.f:0.f);return s;}
static void signal(juce::AudioBuffer<float>&b,uint64_t at,bool active){for(int c=0;c<2;++c)for(int i=0;i<b.getNumSamples();++i){const double t=double(at+unsigned(i))/48000.;b.setSample(c,i,active?float(.04*std::sin(6.283185307179586*(c?277:220)*t)+.009*std::sin(6.283185307179586*331*t)):0);}}
struct TestHead:juce::AudioPlayHead{double bpm=120;juce::Optional<PositionInfo>getPosition()const override{PositionInfo p;p.setBpm(bpm);p.setIsPlaying(true);return p;}};
int main(){
 juce::ScopedJuceInitialiser_GUI gui;
 {
  auto p=std::make_unique<Processor>();CHECK(p->getParameters().size()==ParameterCount);CHECK(get(p->snapshot(),Sync)==0&&get(p->snapshot(),Trails)==1);
  for(unsigned m=0;m<12;++m){Snapshot s;s.panel.selectMode(0,m);s.panel.selectMode(1,m);CHECK(p->restoreSnapshot(s));float old[2]={-1,-1};
   for(int v=0;v<=127;++v){p->parameter(LeftModify).setValueNotifyingHost(float(v)/127);juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::controllerEvent(3,19,v),0);juce::AudioBuffer<float>zero(2,0);p->processBlock(zero,midi);const auto current=p->snapshot();for(unsigned slot=0;slot<2;++slot){CHECK(mode(current.panel,slot)==m);const float amount=modifyUnit(current,slot);CHECK(amount+1e-6f>=old[slot]);CHECK(std::abs(amount-float(v)/127)<.013f);old[slot]=amount;}}
   CHECK(old[0]==1&&old[1]==1);
   for(unsigned role=0;role<3;++role){const auto id=Parameter(unsigned(RightTime)+role);const auto text=parameterTooltip(p->snapshot(),id,p->parameter(id).getValue(),120);CHECK(text==shortParameterNames[m][role]);CHECK(!text.containsAnyOf(" \n\r\t%0123456789"));}
  }
  auto state=tape();state.panel.selectMode(1,3);set(state,Sync,1);CHECK(timeNote(state,1,128,120)=="1/4");CHECK(timeNote(state,1,40,120)=="1/8T");CHECK(timeNote(state,1,100,120)=="1/8D");CHECK(timeNote(state,1,0,120)=="1/16");state.panel.frame[3]=128;CHECK(std::abs(noteInput(state,RightTime,"1/4",120)-128.f/255)<1e-6);
  state.panel.selectMode(1,9);CHECK(timeNote(state,1,128,120).isEmpty());CHECK(parameterDisplay(state,RightTime,.5f,120)=="50%");
  set(state,Trails,0);auto native=encode(state);CHECK(p->restoreSnapshot(state));juce::MemoryBlock saved;p->getStateInformation(saved);CHECK(saved.getSize()==80);auto fresh=std::make_unique<Processor>();fresh->setStateInformation(saved.getData(),int(saved.getSize()));CHECK(encode(fresh->snapshot())==native);fresh->setStateInformation(native.data(),56);CHECK(encode(fresh->snapshot())==native);
 }
 {
  auto p=std::make_unique<Processor>();TestHead head;p->setPlayHead(&head);auto state=tape();set(state,Sync,1);CHECK(p->restoreSnapshot(state));p->prepareToPlay(48000,512);juce::AudioBuffer<float>b(2,512);juce::MidiBuffer midi;
  for(double bpm:{90.,120.,180.,87.5}){head.bpm=bpm;for(int n=0;n<30;++n){b.clear();p->processBlock(b,midi);}p->settleForTest();CHECK(std::abs(p->synchronizedBPM()-bpm)<1e-6);const double period=p->engineForTest().state().last_control.control.targets.period;CHECK(std::abs(period-std::round(31250.*60./bpm))<.01);CHECK(p->failure()==0);}
  p->setPlayHead(nullptr);
 }
 {
  auto p=std::make_unique<Processor>();auto state=tape();set(state,Sync,1);CHECK(p->restoreSnapshot(state));p->prepareToPlay(48000,512);juce::AudioBuffer<float>b(2,512);juce::MidiBuffer midi;midi.ensureSize(512);unsigned next=0;
  for(unsigned at=0;at<48000;at+=512){const unsigned n=std::min(512u,48000u-at);b.setSize(2,int(n),false,false,true);b.clear();midi.clear();while(next<at+n){midi.addEvent(juce::MidiMessage::midiClock(),int(next-at));next+=1200;}p->processBlock(b,midi);}
  CHECK(std::abs(p->synchronizedBPM()-100)<.001);CHECK(p->midiClockTicks()>30);CHECK(p->midiStats().accepted==0);CHECK(p->failure()==0);
 }
 uint64_t heapCalls=0;double tailEnergy[2]={},newInputError=0,activeToggleDifference=0;
 {
  auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();CHECK(a->restoreSnapshot(tape(true))&&b->restoreSnapshot(tape(false)));a->prepareToPlay(48000,512);b->prepareToPlay(48000,512);juce::AudioBuffer<float>x(2,512),y(2,512);juce::MidiBuffer midi;
  constexpr uint64_t off=48000*4,total=48000*7;
  for(uint64_t at=0;at<total;){const auto n=unsigned(std::min<uint64_t>(512,total-at));x.setSize(2,int(n),false,false,true);y.setSize(2,int(n),false,false,true);signal(x,at,at<off);y.makeCopyOf(x);if(at==off){a->parameter(RightOn).setValueNotifyingHost(0);b->parameter(RightOn).setValueNotifyingHost(0);}host_heap_begin();a->processBlock(x,midi);b->processBlock(y,midi);HostHeapCounts counts;host_heap_end(&counts);for(auto v:counts.v)heapCalls+=v;for(int c=0;c<2;++c)for(unsigned i=0;i<n;++i){CHECK(std::isfinite(x.getSample(c,int(i)))&&std::isfinite(y.getSample(c,int(i))));if(at+i>off+48000){tailEnergy[0]+=std::pow(double(x.getSample(c,int(i))),2);tailEnergy[1]+=std::pow(double(y.getSample(c,int(i))),2);}}CHECK(a->failure()==0&&b->failure()==0);at+=n;}
  CHECK(tailEnergy[0]>1e-9);CHECK(tailEnergy[1]<1e-15);
 }
 {
  auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();CHECK(a->restoreSnapshot(tape(true))&&b->restoreSnapshot(tape(true)));a->prepareToPlay(48000,512);b->prepareToPlay(48000,512);const unsigned latency=unsigned(a->getLatencySamples());juce::AudioBuffer<float>x(2,512),y(2,512);juce::MidiBuffer midi;constexpr uint64_t off=48000*4,newAt=off+48000,total=off+48000*3;
  for(uint64_t at=0;at<total;){const unsigned n=unsigned(std::min<uint64_t>(512,total-at));x.setSize(2,int(n),false,false,true);y.setSize(2,int(n),false,false,true);signal(x,at,at<off);signal(y,at,at<off||at>=newAt);if(at==off){a->parameter(RightOn).setValueNotifyingHost(0);b->parameter(RightOn).setValueNotifyingHost(0);}a->processBlock(x,midi);b->processBlock(y,midi);for(int c=0;c<2;++c)for(unsigned i=0;i<n;++i)if(at+i>newAt+latency+512){const double t=double(at+i-latency)/48000.;const float dry=float(.04*std::sin(6.283185307179586*(c?277:220)*t)+.009*std::sin(6.283185307179586*331*t));newInputError=std::max(newInputError,std::abs(double(y.getSample(c,int(i)))-x.getSample(c,int(i))-dry));}CHECK(a->failure()==0&&b->failure()==0);at+=n;}
  CHECK(newInputError<1e-7);
 }
 {
  auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();CHECK(a->restoreSnapshot(tape(true,true))&&b->restoreSnapshot(tape(true,true)));a->prepareToPlay(48000,512);b->prepareToPlay(48000,512);juce::AudioBuffer<float>x(2,512),y(2,512);juce::MidiBuffer midi;constexpr uint64_t toggle=48000*4,total=48000*6;
  for(uint64_t at=0;at<total;){const unsigned n=unsigned(std::min<uint64_t>(512,total-at));x.setSize(2,int(n),false,false,true);y.setSize(2,int(n),false,false,true);signal(x,at,true);y.makeCopyOf(x);if(at==toggle)b->parameter(Trails).setValueNotifyingHost(0);a->processBlock(x,midi);b->processBlock(y,midi);for(int c=0;c<2;++c)for(unsigned i=0;i<n;++i)activeToggleDifference=std::max(activeToggleDifference,std::abs(double(x.getSample(c,int(i)))-y.getSample(c,int(i))));CHECK(a->failure()==0&&b->failure()==0);at+=n;}
  CHECK(activeToggleDifference==0);
 }
 CHECK(heapCalls==0);
 std::printf("{\"passed\":true,\"checks\":%u,\"all12_Modify_domains_pinned\":true,\"algorithm_tooltip_names\":true,\"Sync_notes_and_native_period\":true,\"MIDI_clock_100_BPM\":true,\"legacy56_and_state80\":true,\"Trails_on_energy\":%.9g,\"Trails_off_energy\":%.9g,\"new_wet_input_max_error\":%.9g,\"active_Trails_toggle_PCM_difference\":%.9g,\"audio_heap_calls\":%llu}\n",checks,tailEnergy[0],tailEnergy[1],newInputError,activeToggleDifference,(unsigned long long)heapCalls);return 0;
}
