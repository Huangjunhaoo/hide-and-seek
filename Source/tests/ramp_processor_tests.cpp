#include "KnobEditor.hpp"
#include "heap_thread.hpp"
#include <cstdio>
#include <cmath>
using namespace lf_plugin;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static Snapshot tone(){Snapshot s;s.panel.selectMode(0,0);s.panel.selectMode(1,6);s.panel.frame[11]=5;set(s,LeftTime,180);set(s,RightTime,170);setKnobUnit(s,LeftModify,.55f);setKnobUnit(s,RightModify,.7f);set(s,Mix,170);set(s,Blend,200);set(s,MasterWet,120);set(s,Route,1);set(s,RampSpeed,127);set(s,RampBounce,1);for(unsigned i=0;i<5;++i)set(s,Parameter(RampLeftTime+i),1);return s;}
static void saveImage(juce::Component&c,const juce::File&file){auto out=file.createOutputStream();if(out)juce::PNGImageFormat{}.writeImageToStream(c.createComponentSnapshot(c.getLocalBounds()),*out);}
int main(int argc,char**argv){
 juce::ScopedJuceInitialiser_GUI gui;unsigned long long heap=0;double peak=0;unsigned audioSamples=0;auto s=tone();
 for(double rate:{44100.,48000.,96000.}){
  auto p=std::make_unique<Processor>();CHECK(p->restoreSnapshot(s));p->prepareToPlay(rate,512);juce::AudioBuffer<float>b(2,127);juce::MidiBuffer midi;midi.ensureSize(1024);float low=1,high=0;
  for(unsigned n=0;n<220;++n){for(int c=0;c<2;++c)for(int j=0;j<b.getNumSamples();++j)b.setSample(c,j,float(.025*std::sin((audioSamples+unsigned(j))*6.283185307179586*220/rate)));HostHeapCounts counts;host_heap_begin();p->processBlock(b,midi);host_heap_end(&counts);for(auto x:counts.v)heap+=x;
   CHECK(p->failure()==0);low=std::min(low,p->displayedKnobUnit(Blend));high=std::max(high,p->displayedKnobUnit(Blend));for(int c=0;c<2;++c)for(int j=0;j<b.getNumSamples();++j){const double x=b.getSample(c,j);CHECK(std::isfinite(x));peak=std::max(peak,std::abs(x));}audioSamples+=unsigned(b.getNumSamples());
  }
  CHECK(high-low>.6f);CHECK(p->snapshot().flags==s.flags&&encode(p->snapshot())==encode(s));CHECK(p->panelQueueFallbacksForTest()==0);p->releaseResources();
 }
 CHECK(heap==0&&peak>0&&peak<1);
 auto p=std::make_unique<Processor>();CHECK(p->restoreSnapshot(s));CHECK(p->saveProgram(110,"Ramp test"));p->prepareToPlay(48000,512);juce::AudioBuffer<float>b(2,512);juce::MidiBuffer midi;midi.ensureSize(128);b.clear();p->processBlock(b,midi);CHECK(!p->isProgramEdited());
 {RampPanel panel(*p);CHECK(panel.exerciseForTest());if(argc==2)saveImage(panel,juce::File(argv[1]).getChildFile("Ramp_panel.png"));}
 CHECK(p->isProgramEdited());p->setCurrentProgram(110);CHECK(encode(p->snapshot())==encode(s));juce::MemoryBlock saved;p->getStateInformation(saved);CHECK(saved.getSize()==80);auto q=std::make_unique<Processor>();q->setStateInformation(saved.getData(),int(saved.getSize()));CHECK(encode(q->snapshot())==encode(s));
 {
  KnobEditor editor(*p);editor.updateDisplayForTest();const double first=editor.displayedKnobForTest(9);for(unsigned i=0;i<5;++i){b.clear();p->processBlock(b,midi);}editor.updateDisplayForTest();const double next=editor.displayedKnobForTest(9);CHECK(std::abs(first-next)>.1);CHECK(std::abs(next-p->displayedKnobUnit(Blend))<.002);CHECK(encode(p->snapshot())==encode(s));
  if(argc==2)saveImage(editor,juce::File(argv[1]).getChildFile("Main_Ramp.png"));
  editor.openRampMenu(); // A live callout must also be safely destroyed with its editor.
  if(argc==2)saveImage(editor,juce::File(argv[1]).getChildFile("Main_Ramp_menu.png"));
 }
 CHECK(p->saveProgram(111,"Ramp PC"));p->parameter(RampEnabled).setValueNotifyingHost(0);CHECK(get(p->snapshot(),RampEnabled)==0);midi.addEvent(juce::MidiMessage::programChange(3,111),37);b.clear();p->processBlock(b,midi);CHECK(encode(p->snapshot())==encode(s));CHECK(!p->isProgramEdited());
 const auto before=encode(p->snapshot());midi.addEvent(juce::MidiMessage::programChange(3,109),0);b.clear();p->processBlock(b,midi);CHECK(encode(p->snapshot())==before);
 const uint8_t cc[]={0xb2,66,0};midi.addEvent(cc,3,31);b.clear();p->processBlock(b,midi);CHECK(get(p->snapshot(),RampBounce)==0);CHECK(p->failure()==0);
 p->parameter(RampEnabled).setValueNotifyingHost(0);b.clear();p->processBlock(b,midi);CHECK(!p->rampIsRunning());CHECK(std::abs(p->displayedKnobUnit(Blend)-p->parameter(Blend).getValue())<1e-6);
 std::printf("{\"passed\":true,\"checks\":%u,\"sample_rates\":[44100,48000,96000],\"audio_thread_heap_calls\":%llu,\"base_presets_and_PC_restored\":true,\"animated_knobs_follow_effective_values\":true,\"audio_peak\":%.8g,\"audio_device_opened\":false}\n",checks,heap,peak);
}
