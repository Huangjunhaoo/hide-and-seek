#include "PluginProcessor.hpp"
#include "FloatEnvironment.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include <cmath>
using lf_plugin::Processor;
int main(){juce::ScopedJuceInitialiser_GUI init;bool pass=true;unsigned cases=0;std::uint64_t compared=0;
 for(double rate:{31250.,44100.,48000.,96000.}){
  auto a=std::make_unique<Processor>();auto b=std::make_unique<Processor>();lf_plugin::Snapshot controls;
  lf_plugin::set(controls,lf_plugin::LeftMode,6);lf_plugin::set(controls,lf_plugin::RightMode,3);lf_plugin::set(controls,lf_plugin::OutputDB,-6);
  pass&=a->restoreSnapshot(controls)&&b->restoreSnapshot(controls);a->prepareToPlay(rate,2048);b->prepareToPlay(rate,7);
  constexpr unsigned count=8192;juce::AudioBuffer<float>input(2,count);for(unsigned i=0;i<count;++i){input.setSample(0,i,float(.21*std::sin(i*.077)));input.setSample(1,i,float(.13*std::cos(i*.033)));}
  juce::AudioBuffer<float>x(input),y(input);juce::MidiBuffer midi;a->processBlock(x,midi);
  unsigned at=0,k=0;while(at<count){constexpr unsigned sizes[]={1,7,31,32,33,257,2048};const auto n=std::min(sizes[k++%7],count-at);float*ptrs[]={y.getWritePointer(0,at),y.getWritePointer(1,at)};juce::AudioBuffer<float>part(ptrs,2,int(n));b->processBlock(part,midi);at+=n;}
  pass&=a->failure()==0&&b->failure()==0;for(unsigned ch=0;ch<2;++ch)pass&=std::memcmp(x.getReadPointer(ch),y.getReadPointer(ch),count*4)==0;
  pass&=std::memcmp(&a->engineForTest().state(),&b->engineForTest().state(),sizeof(lf_engine::State))==0&&a->transportForTest().underflows()==0;compared+=count*2;++cases;
  // A reset must equal a newly prepared instance with the same saved controls.
  b->reset();y.makeCopyOf(input);b->processBlock(y,midi);for(unsigned ch=0;ch<2;++ch)pass&=std::memcmp(x.getReadPointer(ch),y.getReadPointer(ch),count*4)==0;++cases;
  juce::MemoryBlock state;a->getStateInformation(state);auto c=std::make_unique<Processor>();c->setStateInformation(state.getData(),int(state.getSize()));const auto restored=c->snapshot();pass&=std::memcmp(&controls,&restored,sizeof controls)==0;
 }
 std::printf("{\"passed\":%s,\"cases\":%u,\"compared_float_samples\":%llu,\"scope\":\"actual_processor_class_not_format_factory\",\"device_access\":false}\n",pass?"true":"false",cases,(unsigned long long)compared);return pass?0:1;
}
