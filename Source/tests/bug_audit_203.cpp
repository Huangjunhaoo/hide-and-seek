#include "KnobEditor.hpp"
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <new>
static thread_local bool pauseNextAllocation=false;
static std::atomic<bool>allocationHeld{false},releaseAllocation{false};
void* operator new(std::size_t n){if(pauseNextAllocation){pauseNextAllocation=false;allocationHeld=true;while(!releaseAllocation.load())std::this_thread::yield();}if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}
void operator delete[](void*p)noexcept{std::free(p);}
void operator delete(void*p,std::size_t)noexcept{std::free(p);}
void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
using namespace lf_plugin;
static Snapshot tone(unsigned n=0){Snapshot s;s.panel.selectMode(0,n?3:0);s.panel.selectMode(1,n?9:6);s.panel.frame[11]=5;set(s,Blend,204);set(s,RampBlend,1);set(s,RampBounce,1);set(s,RampSpeed,127);return s;}
static void process(Processor&p,unsigned times=1){juce::AudioBuffer<float>b(2,512);juce::MidiBuffer midi;for(unsigned i=0;i<times;++i){b.clear();p.processBlock(b,midi);}}
static juce::TextEditor*nameBox(KnobEditor&e){for(auto*c:e.getChildren())if(c->getName()=="Preset name")return dynamic_cast<juce::TextEditor*>(c);return nullptr;}
static void pump(double seconds){const auto end=juce::Time::getMillisecondCounterHiRes()+seconds*1000.;while(juce::Time::getMillisecondCounterHiRes()<end)CFRunLoopRunInMode(kCFRunLoopDefaultMode,.02,false);}
int main(int argc,char**argv){juce::ScopedJuceInitialiser_GUI gui;if(argc!=2)return 2;const juce::String test(argv[1]);
 if(test=="stop"){
  auto p=std::make_unique<Processor>();p->restoreSnapshot(tone());p->prepareToPlay(48000,512);process(*p,5);const auto moving=p->displayedKnobUnit(Blend);p->releaseResources();p->parameter(Blend).setValueNotifyingHost(.9f);KnobEditor editor(*p);editor.updateDisplayForTest();const double display=editor.displayedKnobForTest(9),base=p->parameter(Blend).getValue();const bool pass=!p->rampIsRunning()&&std::abs(display-base)<.002;
  std::printf("{\"check\":\"stopped_audio_knob_edits\",\"passed\":%s,\"old_moving_value\":%.8g,\"new_base_value\":%.8g,\"display_after_stop_and_edit\":%.8g,\"reports_running_after_release\":%s}\n",pass?"true":"false",moving,base,display,p->rampIsRunning()?"true":"false");return pass?0:1;
 }
 if(test=="rename"||test=="rename_draft"){
  auto p=std::make_unique<Processor>();p->restoreSnapshot(tone());p->saveProgram(3,"Before");p->setCurrentProgram(3);KnobEditor editor(*p);auto*box=nameBox(editor);if(!box)return 3;const auto first=box->getText();if(test=="rename_draft")box->setText("My draft",false);ProgramBank other;other.save(3,"After",p->snapshot());pump(1.3);editor.updateDisplayForTest();const auto shown=box->getText();const bool pass=p->getProgramName(3)=="After"&&shown==(test=="rename_draft"?"My draft":"After");
  std::printf("{\"check\":\"external_preset_rename\",\"passed\":%s,\"initial\":\"%s\",\"bank_name\":\"%s\",\"displayed_name\":\"%s\"}\n",pass?"true":"false",first.toRawUTF8(),p->getProgramName(3).toRawUTF8(),shown.toRawUTF8());return pass?0:1;
 }
 if(test=="save_newer"){
  auto p=std::make_unique<Processor>();for(unsigned i=0;i<2;++i){p->restoreSnapshot(tone(i));if(!p->saveProgram(int(i),"slot"+juce::String(i)))return 4;}p->setCurrentProgram(0);const auto captured=encode(p->snapshot());const juce::String name("Saved while PC arrives");bool saved=false;
  std::thread saver([&]{pauseNextAllocation=true;saved=p->saveProgram(9,name);});const auto deadline=juce::Time::getMillisecondCounterHiRes()+10000.;while(!allocationHeld&&juce::Time::getMillisecondCounterHiRes()<deadline)std::this_thread::yield();if(!allocationHeld){releaseAllocation=true;saver.join();return 3;}p->setCurrentProgram(1);const int during=p->getCurrentProgram();releaseAllocation=true;saver.join();Snapshot disk;ProgramBank verify;const bool pass=saved&&during==1&&p->getCurrentProgram()==1&&verify.read(9,disk)&&encode(disk)==captured;
  std::printf("{\"check\":\"newer_PC_during_save_keeps_selection\",\"passed\":%s,\"save_completed\":%s,\"selected_during_IO\":%d,\"selected_after_save\":%d,\"disk_contains_captured_tone\":%s}\n",pass?"true":"false",saved?"true":"false",during,p->getCurrentProgram(),verify.read(9,disk)&&encode(disk)==captured?"true":"false");return pass?0:1;
 }
 if(test=="save_pending"||test=="save_failed_pending"){
  auto p=std::make_unique<Processor>();for(unsigned i=0;i<2;++i){p->restoreSnapshot(tone(i));if(!p->saveProgram(int(i),"slot"+juce::String(i)))return 4;}p->setCurrentProgram(0);std::atomic<bool>stop{false};std::atomic<unsigned>ready{0};std::vector<std::thread>writers;
  for(unsigned t=0;t<8;++t)writers.emplace_back([&,t]{++ready;unsigned n=t;while(!stop.load(std::memory_order_relaxed))p->parameter(LeftEQ).setValue(float(n++%256)/255);});while(ready!=8)std::this_thread::yield();int queued=-1;unsigned attempts=0;
  for(;attempts<500000;++attempts){const int n=1-p->getCurrentProgram();p->setCurrentProgram(n);if(p->getCurrentProgram()!=n){queued=n;break;}}
  stop=true;for(auto&t:writers)t.join();if(queued<0){std::puts("{\"check\":\"save_pending_PC_setup\",\"inconclusive\":true}");return 3;}
  if(test=="save_failed_pending"){
   const auto folder=p->programDirectory();if(juce::SystemStats::getEnvironmentVariable("LF_RESEARCH_PROGRAMS_DIR",{}).isEmpty())return 4;if(!folder.moveFileTo(folder.getSiblingFile(folder.getFileName()+"-saved"))||!folder.replaceWithText("blocked folder for isolated failure test"))return 4;const bool rejected=!p->saveProgram(9,"Cannot save");juce::AudioBuffer<float>b(2,0);juce::MidiBuffer m;p->processBlock(b,m);const bool pass=rejected&&p->getCurrentProgram()==queued;
   std::printf("{\"check\":\"failed_save_preserves_prior_pending_PC\",\"passed\":%s,\"save_rejected\":%s,\"expected_PC\":%d,\"selected_after_audio\":%d}\n",pass?"true":"false",rejected?"true":"false",queued,p->getCurrentProgram());return pass?0:1;
  }
  const auto expected=encode(p->snapshot());if(!p->saveProgram(9,"New Save"))return 4;const int before=p->getCurrentProgram();juce::AudioBuffer<float>b(2,0);juce::MidiBuffer midi;p->processBlock(b,midi);const bool pass=p->getCurrentProgram()==9&&encode(p->snapshot())==expected;
  std::printf("{\"check\":\"save_cancels_older_deferred_PC\",\"passed\":%s,\"deferred_PC_reproduced\":true,\"attempts\":%u,\"old_deferred_PC\":%d,\"selected_after_save\":%d,\"selected_after_audio\":%d,\"saved_tone_held\":%s}\n",pass?"true":"false",attempts,queued,before,p->getCurrentProgram(),encode(p->snapshot())==expected?"true":"false");return pass?0:1;
 }
 if(test=="menus"){
  auto p=std::make_unique<Processor>();for(unsigned n=0;n<80;++n){KnobEditor editor(*p);for(unsigned i=0;i<5;++i){editor.openRampMenu();editor.openRampMenu();pump(.005);} }std::puts("{\"check\":\"menu_open_close_editor_destruction\",\"passed\":true,\"editors\":80}");return 0;
 }
 return 2;
}
