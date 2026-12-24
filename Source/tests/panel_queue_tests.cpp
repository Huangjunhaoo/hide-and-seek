#include "PluginProcessor.hpp"
#include "FloatEnvironment.hpp"
#include "../baseline/PluginProcessor.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <cmath>
using lf_plugin::Snapshot;
static void put(lf_baseline::Processor&a,lf_plugin::Processor&b,const Snapshot&s){auto w=lf_plugin::encode(s);a.setStateInformation(w.data(),int(w.size()));b.setStateInformation(w.data(),int(w.size()));}
static bool state(const lf_baseline::Processor&a,const lf_plugin::Processor&b){return std::memcmp(&a.engineForTest().state(),&b.engineForTest().state(),sizeof(lf_engine::State))==0;}
static bool render(lf_baseline::Processor&a,lf_plugin::Processor&b,unsigned n){juce::AudioBuffer<float>x(2,int(n)),y(2,int(n));for(unsigned i=0;i<n;++i){x.setSample(0,int(i),float(.17*std::sin(i*.13)));x.setSample(1,int(i),float(.15*std::cos(i*.071)));}y.makeCopyOf(x);juce::MidiBuffer m;a.processBlock(x,m);b.processBlock(y,m);return std::memcmp(x.getReadPointer(0),y.getReadPointer(0),n*4)==0&&std::memcmp(x.getReadPointer(1),y.getReadPointer(1),n*4)==0;}
int main(){juce::ScopedJuceInitialiser_GUI init;lf_plugin::FloatEnvironment fp;bool pass=true;unsigned cases=0;
 for(double rate:{44100.,48000.,96000.}){
  auto a=std::make_unique<lf_baseline::Processor>();auto b=std::make_unique<lf_plugin::Processor>();Snapshot controls;put(*a,*b,controls);a->prepareToPlay(rate,32);b->prepareToPlay(rate,32);
  unsigned prefix=0;while(!b->engineForTest().pending()&&prefix++<512)pass&=render(*a,*b,1);
  pass&=b->engineForTest().pending()>0;juce::AudioBuffer<float>zero(2,0);juce::MidiBuffer midi;
  for(unsigned i=0;i<600;++i){
   lf_plugin::set(controls,lf_plugin::LeftMode,float(i%12));lf_plugin::set(controls,lf_plugin::RightMode,float((11-i%12)));
   lf_plugin::set(controls,lf_plugin::LeftModify,125);lf_plugin::set(controls,lf_plugin::RightModify,125);
   lf_plugin::set(controls,lf_plugin::LeftTime,float((i*37)&255));put(*a,*b,controls);
   a->processBlock(zero,midi);b->processBlock(zero,midi);
  }
  const auto max=b->maximumQueuedPanelsForTest();const auto fallback=b->panelQueueFallbacksForTest();b->settleForTest();
  const bool exact=state(*a,*b)&&b->panelsQueuedForTest()==b->panelsDeliveredForTest()&&!b->queuedPanelsForTest()&&max==256&&fallback>0;
  pass&=exact;pass&=render(*a,*b,4096);b->settleForTest();pass&=state(*a,*b);++cases;
  std::printf("{\"rate\":%.0f,\"zero_frame_updates\":600,\"maximum_queue\":%u,\"fallbacks\":%llu,\"delivered\":%llu,\"queued\":%llu,\"zero_MOD_seed_FG_and_full_State_exact\":%s}\n",rate,max,fallback,b->panelsDeliveredForTest(),b->panelsQueuedForTest(),exact?"true":"false");
  // Reset while one audio block and new control traffic are still deferred.
  prefix=0;while(!b->engineForTest().pending()&&prefix++<512)pass&=render(*a,*b,1);
  for(unsigned i=0;i<32;++i){lf_plugin::set(controls,lf_plugin::RightTime,float(64+i));put(*a,*b,controls);a->processBlock(zero,midi);b->processBlock(zero,midi);}
  const bool hadQueue=b->queuedPanelsForTest()>0;a->reset();b->reset();b->settleForTest();
  const bool resetExact=hadQueue&&state(*a,*b)&&b->queuedPanelsForTest()==0&&b->panelsQueuedForTest()==b->panelsDeliveredForTest();pass&=resetExact;
  pass&=render(*a,*b,4096);b->settleForTest();pass&=state(*a,*b)&&!a->failure()&&!b->failure();++cases;
  std::printf("{\"rate\":%.0f,\"pending_controls_reset_to_latest_snapshot_exact\":%s}\n",rate,resetExact?"true":"false");
 }
 std::printf("{\"passed\":%s,\"cases\":%u,\"queue_capacity\":256,\"scope\":\"bounded_overflow_zero_frame_and_zero_MOD_mode_sequence_preservation_plus_reset\",\"device_access\":false}\n",pass?"true":"false",cases);return pass?0:1;
}
