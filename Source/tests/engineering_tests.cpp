#include "PluginProcessor.hpp"
#include "heap_thread.hpp"
#include <cstdio>
#include <cmath>
#include <cstring>
using namespace lf_plugin;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line%d: %s\n",__LINE__,#x);return 1;}}while(0)
static Snapshot sound(unsigned mode){Snapshot s;s.panel.selectMode(0,0);s.panel.selectMode(1,mode);s.panel.setModify(1,mode&1?208:64);s.panel.frame[11]=1;s.panel.frame[2]=254;s.panel.frame[5]=254;s.panel.frame[3]=96;s.panel.frame[9]=uint8_t((s.panel.frame[9]&~12u)|8u);s.panel.frame[12]=128;s.panel.extended[2]=96;s.panel.extended[4]=0;s.panel.setSpread(2);s.outputDB=-20.2f;return s;}
static bool same(const Snapshot&a,const Snapshot&b){return std::memcmp(&a,&b,sizeof a)==0;}
static void pc(juce::MidiBuffer&m,int sample,int n,int channel=3){const uint8_t bytes[]={uint8_t(0xc0+channel-1),uint8_t(n)};m.addEvent(bytes,2,sample);}
static void input(juce::AudioBuffer<float>&b,unsigned at){for(int i=0;i<b.getNumSamples();++i){const double t=double(at+unsigned(i))/48000.;b.setSample(0,i,float(.07*std::sin(6.283185307179586*220*t)+.011*std::sin(6.283185307179586*331*t)));b.setSample(1,i,float(.05*std::sin(6.283185307179586*220*t)+.009*std::cos(6.283185307179586*413*t)));}}
int main(){
 juce::ScopedJuceInitialiser_GUI gui;auto seed=std::make_unique<Processor>();CHECK(seed->getNumPrograms()==128);for(int n=0;n<128;++n)CHECK(!seed->hasProgram(n));
 for(int channel=1;channel<=16;++channel)for(int n=0;n<128;++n){const uint8_t bytes[]={uint8_t(0xc0+channel-1),uint8_t(n)};MidiControl e;CHECK(parseResearchMidi(bytes,2,e)==(channel==3));if(channel==3)CHECK(e.cc==128&&e.value==n);}
 for(unsigned mode=0;mode<12;++mode){const auto s=sound(mode);CHECK(seed->restoreSnapshot(s));CHECK(seed->saveProgram(int(mode),juce::String::fromUTF8("测试音色 ")+juce::String(mode)));CHECK(seed->getProgramName(int(mode))==juce::String::fromUTF8("测试音色 ")+juce::String(mode));}
 auto fresh=std::make_unique<Processor>();for(int n=0;n<12;++n){fresh->setCurrentProgram(n);CHECK(same(fresh->snapshot(),sound(unsigned(n))));}
 fresh->setCurrentProgram(11);juce::MemoryBlock state;fresh->getStateInformation(state);CHECK(state.getSize()==80);Snapshot decoded;int selected=-1,active=-1;CHECK(readProgramState(state.getData(),state.getSize(),decoded,selected,active));CHECK(selected==11&&active==11&&same(decoded,sound(11)));
 auto restored=std::make_unique<Processor>();restored->setStateInformation(state.getData(),int(state.getSize()));CHECK(same(restored->snapshot(),sound(11)));CHECK(restored->getCurrentProgram()==11);
 auto legacy=encode(sound(7));restored->setStateInformation(legacy.data(),int(legacy.size()));CHECK(same(restored->snapshot(),sound(7)));auto corrupt=state;static_cast<uint8_t*>(corrupt.getData())[25]^=1;restored->setStateInformation(corrupt.getData(),int(corrupt.getSize()));CHECK(same(restored->snapshot(),sound(7)));CHECK(restored->rejectedStates()==1);
 auto modified=sound(3);modified.inputDB=6;modified.panel.extended[5]=177;CHECK(seed->restoreSnapshot(modified));CHECK(seed->saveProgram(3,juce::String::fromUTF8("重存 β")));CHECK(seed->getProgramName(3)==juce::String::fromUTF8("重存 β"));CHECK(seed->programDirectory().getChildFile("Backups").findChildFiles(juce::File::findFiles,false,"*.lfpreset").size()==1);CHECK(seed->restoreSnapshot(sound(3)));CHECK(seed->saveProgram(3,juce::String::fromUTF8("测试音色 3")));
 uint64_t compared=0,heapCalls=0;double maximum=0;
 for(unsigned mode=0;mode<12;++mode){
  auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();const auto initial=sound(6),target=sound(mode);CHECK(a->restoreSnapshot(initial)&&b->restoreSnapshot(initial));a->prepareToPlay(48000,512);b->prepareToPlay(48000,512);
  constexpr unsigned total=48000*3,eventAt=48000+37;bool voiced=false;
  for(unsigned at=0;at<total;){const unsigned n=std::min(512u,total-at);juce::AudioBuffer<float>x(2,int(n)),y(2,int(n));input(x,at);y.makeCopyOf(x);juce::MidiBuffer midi,no;const bool event=eventAt>=at&&eventAt<at+n;if(event)pc(midi,int(eventAt-at),int(mode));
   host_heap_begin();a->processBlock(x,midi);HostHeapCounts counts;host_heap_end(&counts);for(auto v:counts.v){heapCalls+=v;CHECK(v==0);}
   const auto part=[&](unsigned first,unsigned size){if(!size)return;float*ptr[]={y.getWritePointer(0,int(first)),y.getWritePointer(1,int(first))};juce::AudioBuffer<float>section(ptr,2,int(size));b->processBlock(section,no);};
   if(event){const unsigned offset=eventAt-at;part(0,offset);CHECK(b->restoreSnapshot(target));part(offset,n-offset);}else part(0,n);
   for(int c=0;c<2;++c){CHECK(std::memcmp(x.getReadPointer(c),y.getReadPointer(c),n*sizeof(float))==0);for(unsigned i=0;i<n;++i){const double value=x.getSample(c,int(i));CHECK(std::isfinite(value));maximum=std::max(maximum,std::abs(value));if(at+i>eventAt+24000&&value!=0)voiced=true;}compared+=n;}
   at+=n;
  }CHECK(a->failure()==0&&b->failure()==0);CHECK(voiced);CHECK(a->getCurrentProgram()==int(mode));CHECK(same(a->snapshot(),target));std::printf("mode%u PC/manual PCM exact\n",mode);std::fflush(stdout);
 }
 {
  auto a=std::make_unique<Processor>(),b=std::make_unique<Processor>();CHECK(a->restoreSnapshot(sound(9))&&b->restoreSnapshot(sound(9)));a->prepareToPlay(48000,512);b->prepareToPlay(48000,512);
  for(unsigned at=0;at<48000;++at){if(at%512)continue;juce::AudioBuffer<float>x(2,512),y(2,512);input(x,at);y.makeCopyOf(x);juce::MidiBuffer m,no;pc(m,37,127);pc(m,79,0,2);a->processBlock(x,m);b->processBlock(y,no);for(int c=0;c<2;++c)CHECK(std::memcmp(x.getReadPointer(c),y.getReadPointer(c),512*sizeof(float))==0);}CHECK(same(a->snapshot(),sound(9)));CHECK(a->getCurrentProgram()==127);
 }
 CHECK(seed->restoreSnapshot(sound(1)));CHECK(seed->saveProgram(127,"Last slot"));auto last=std::make_unique<Processor>();last->setCurrentProgram(127);CHECK(same(last->snapshot(),sound(1)));last->setCurrentProgram(0);CHECK(same(last->snapshot(),sound(0)));
 auto layout=last->getBusesLayout();layout.inputBuses.getReference(0)=juce::AudioChannelSet::mono();layout.outputBuses.getReference(0)=juce::AudioChannelSet::stereo();CHECK(last->isBusesLayoutSupported(layout));
 std::printf("{\"passed\":true,\"checks\":%u,\"PCM_samples_compared\":%llu,\"audio_heap_calls\":%llu,\"max_peak\":%.9g,\"programs_initially_empty\":true,\"PC_min_max_and_wrong_channel_verified\":true,\"legacy56_and_session80_verified\":true}\n",checks,(unsigned long long)compared,(unsigned long long)heapCalls,maximum);return 0;
}
