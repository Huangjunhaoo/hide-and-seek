#include "PluginProcessor.hpp"
#include "FloatEnvironment.hpp"
#include "heap_thread.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <cmath>
extern "C" unsigned allocation_probe_C();extern "C" unsigned allocation_probe_CXX();
using namespace lf_plugin;
bool zero(const HostHeapCounts&c){for(auto n:c.v)if(n)return false;return true;}
void fill(juce::AudioBuffer<float>&b){for(int i=0;i<b.getNumSamples();++i){b.setSample(0,i,float(.17*std::sin(i*.13)));b.setSample(1,i,float(.2*std::cos(i*.047)));}}
int main(){juce::ScopedJuceInitialiser_GUI init;FloatEnvironment environment;bool pass=true;unsigned checks=0;juce::MidiBuffer midi;
 // Whole state is rejected before it changes controls or running history.
 auto p=std::make_unique<Processor>();p->prepareToPlay(48000,2048);juce::AudioBuffer<float>block(2,2048);fill(block);p->processBlock(block,midi);auto s=p->snapshot();const auto before=encode(s);auto stateHash=std::make_unique<lf_engine::State>(p->engineForTest().state());
 for(unsigned i=0;i<56;++i){auto corrupt=before;corrupt[i]^=1;p->setStateInformation(corrupt.data(),56);const auto after=p->snapshot();pass&=std::memcmp(&s,&after,sizeof s)==0;}
 pass&=p->rejectedStates()==56&&std::memcmp(stateHash.get(),&p->engineForTest().state(),sizeof(lf_engine::State))==0;++checks;
 // Plugin bypass is unity delayed by the reported integer latency; the DSP
 // keeps processing, so toggling bypass does not erase its audio history.
 for(double rate:{31250.,44100.,48000.,96000.,192000.}){auto bypass=std::make_unique<Processor>();Snapshot config;set(config,Bypass,1);pass&=bypass->restoreSnapshot(config);bypass->prepareToPlay(rate,2048);
  juce::AudioBuffer<float>b(2,4096);fill(b);juce::AudioBuffer<float>original(b);bypass->processBlock(b,midi);const int delay=bypass->getLatencySamples();bool unity=true;
  for(unsigned ch=0;ch<2;++ch)for(int i=0;i<b.getNumSamples();++i)unity&=b.getSample(ch,i)==(i<delay?0.f:original.getSample(ch,i-delay));
  pass&=unity&&bypass->failure()==0&&bypass->engineForTest().blocks()>0;++checks;
 }
 auto hostBypass=std::make_unique<Processor>();hostBypass->prepareToPlay(48000,2048);juce::AudioBuffer<float>hb(2,4096);fill(hb);juce::AudioBuffer<float>dry(hb);hostBypass->processBlockBypassed(hb,midi);const auto latency=hostBypass->getLatencySamples();
 for(unsigned ch=0;ch<2;++ch)for(int i=latency+600;i<4096;++i)pass&=hb.getSample(ch,i)==dry.getSample(ch,i-latency);++checks;
 // The caller's FPCR/FPSR survive prepare and render. The same input under
 // altered host rounding/FZ produces exactly the ordinary prepared result.
 auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();a->prepareToPlay(48000,2048);juce::AudioBuffer<float>x(2,8192),y(2,8192);fill(x);y.makeCopyOf(x);a->processBlock(x,midi);
 std::uint64_t fpcr=0,fpsr=0;asm volatile("mrs %0, fpcr\n\tmrs %1, fpsr":"=r"(fpcr),"=r"(fpsr));
 const auto altered=(fpcr&~(std::uint64_t(3)<<22))|(std::uint64_t(1)<<22)|(std::uint64_t(1)<<24)|(std::uint64_t(1)<<25);const std::uint64_t sticky=1;
 asm volatile("msr fpcr, %0\n\tmsr fpsr, %1\n\tisb"::"r"(altered),"r"(sticky):"memory");b->prepareToPlay(48000,2048);b->processBlock(y,midi);
 std::uint64_t afterControl=0,afterStatus=0;asm volatile("mrs %0, fpcr\n\tmrs %1, fpsr":"=r"(afterControl),"=r"(afterStatus));asm volatile("msr fpcr, %0\n\tmsr fpsr, %1\n\tisb"::"r"(fpcr),"r"(fpsr):"memory");
 pass&=afterControl==altered&&afterStatus==sticky;for(unsigned ch=0;ch<2;++ch)pass&=std::memcmp(x.getReadPointer(ch),y.getReadPointer(ch),8192*4)==0;++checks;
 // Invalid audio is sanitized before entering the integer engine.
 auto invalid=std::make_unique<Processor>();invalid->prepareToPlay(48000,2048);juce::AudioBuffer<float>bad(2,2048);fill(bad);bad.setSample(0,7,std::numeric_limits<float>::quiet_NaN());bad.setSample(1,31,std::numeric_limits<float>::infinity());invalid->processBlock(bad,midi);
 pass&=invalid->transportForTest().invalidInputs()==2&&invalid->failure()==0;for(unsigned ch=0;ch<2;++ch)for(int i=0;i<2048;++i)pass&=std::isfinite(bad.getSample(ch,i));++checks;
 // Verify interposition observes real C and C++ allocations before relying
 // on a zero count for the caller's prepared processing thread.
 HostHeapCounts positive{},cpp{};host_heap_begin();const auto pv=allocation_probe_C();host_heap_end(&positive);host_heap_begin();const auto cv=allocation_probe_CXX();host_heap_end(&cpp);
 const bool positiveOK=pv==17&&cv==29&&positive.v[0]&&positive.v[1]&&positive.v[2]&&positive.v[3]&&positive.v[4]&&positive.v[5]&&cpp.v[0]&&cpp.v[3];pass&=positiveOK;
 HostHeapCounts audio{},reset{};host_heap_begin();for(unsigned i=0;i<96;++i){auto&params=p->getParameters();params[LeftTime]->setValue(float(i%256)/255);params[RightModify]->setValue(float((i*7)%256)/255);fill(block);p->processBlock(block,midi);}host_heap_end(&audio);
 host_heap_begin();p->reset();host_heap_end(&reset);pass&=zero(audio)&&zero(reset)&&p->failure()==0;++checks;
 // Invalid lifecycle requests produce silence; stereo is the declared scope.
 p->releaseResources();fill(block);p->processBlock(block,midi);pass&=block.getMagnitude(0,2048)==0;p->prepareToPlay(1000,2048);fill(block);p->processBlock(block,midi);pass&=p->failure()==-2002&&block.getMagnitude(0,2048)==0;
 auto layout=p->getBusesLayout();layout.inputBuses.set(0,juce::AudioChannelSet::mono());pass&=!p->isBusesLayoutSupported(layout);++checks;
 std::printf("{\"passed\":%s,\"checks\":%u,\"invalid_states_rejected\":56,\"unity_bypass_rates\":5,\"positive_allocation_controls_passed\":%s,\"prepared_audio_allocation_calls\":[%llu,%llu,%llu,%llu,%llu,%llu],\"reset_allocation_calls\":[%llu,%llu,%llu,%llu,%llu,%llu],\"FPCR_FPSR_preserved_and_audio_exact\":%s,\"scope\":\"processor_class_prepared_current_thread_not_AU_VST3_host_lifecycle\",\"device_access\":false}\n",pass?"true":"false",checks,positiveOK?"true":"false",audio.v[0],audio.v[1],audio.v[2],audio.v[3],audio.v[4],audio.v[5],reset.v[0],reset.v[1],reset.v[2],reset.v[3],reset.v[4],reset.v[5],afterControl==altered&&afterStatus==sticky?"true":"false");return pass?0:1;
}
