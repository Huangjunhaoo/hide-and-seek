#include "PluginProcessor.hpp"
#include "heap_thread.hpp"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>
using namespace lf_plugin;
extern "C" unsigned allocation_probe_C();extern "C" unsigned allocation_probe_CXX();
static unsigned long long checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line%d: %s\n",__LINE__,#x);return 1;}}while(0)
static void message(juce::MidiBuffer& b,int sample,unsigned cc,unsigned v,unsigned channel=3){std::uint8_t data[]={std::uint8_t(0xb0+channel-1),std::uint8_t(cc),std::uint8_t(v)};b.addEvent(data,3,sample);}
static Snapshot initial(){Snapshot s;s.panel.selectMode(1,9);s.panel.frame[2]=255;s.panel.frame[5]=125;s.panel.frame[12]=125;s.panel.extended[4]=0;return s;}
int main(){
 juce::ScopedJuceInitialiser_GUI gui;
 unsigned parsed=0;
 for(unsigned ch=1;ch<=16;++ch)for(unsigned cc=0;cc<128;++cc)for(unsigned v=0;v<128;++v){std::uint8_t d[]={std::uint8_t(0xb0+ch-1),std::uint8_t(cc),std::uint8_t(v)};MidiControl e;const bool ok=parseResearchMidi(d,3,e);CHECK(ok==(ch==3&&(cc==19||cc==20||cc==26||cc==52||(cc>=61&&cc<=68)||cc==76||cc==77)));if(ok){++parsed;CHECK(e.cc==cc&&e.value==v);}}
 CHECK(parsed==1792);MidiControl dummy;CHECK(!parseResearchMidi(nullptr,3,dummy));std::uint8_t malformed[]={0xb2,19,128};CHECK(!parseResearchMidi(malformed,3,dummy));CHECK(!parseResearchMidi(malformed,2,dummy));
 for(unsigned packed=0;packed<256;++packed)for(unsigned cc:{19u,26u}){
  auto p=std::make_unique<Processor>();auto expected=initial();expected.panel.extended[6]=std::uint8_t(packed);CHECK(p->restoreSnapshot(expected));juce::AudioBuffer<float>empty(2,0);juce::MidiBuffer midi;
  for(unsigned v:{112u,64u,0u,64u,127u,42u,41u,83u,82u}){
   message(midi,0,cc,v);p->processBlock(empty,midi);applyResearchMidi(expected,{std::uint8_t(cc),std::uint8_t(v)});const auto actual=p->snapshot();CHECK(std::memcmp(&actual,&expected,sizeof actual)==0);CHECK(midi.isEmpty());CHECK(actual.panel.extended[6]==packed);
   juce::MemoryBlock state;p->getStateInformation(state);CHECK(state.getSize()==80);Snapshot restored;int selected=0,active=-1;CHECK(readProgramState(state.getData(),state.getSize(),restored,selected,active));CHECK(std::memcmp(&restored,&expected,sizeof restored)==0);
  }
 }
 {
  auto p=std::make_unique<Processor>();CHECK(p->restoreSnapshot(initial()));juce::AudioBuffer<float>b(2,0);juce::MidiBuffer m;message(m,0,19,22,2);message(m,0,33,2);std::uint8_t pc[]={0xc2,7};m.addEvent(pc,2,0);const auto before=p->snapshot();p->processBlock(b,m);const auto after=p->snapshot();CHECK(std::memcmp(&before,&after,sizeof before)==0);CHECK(p->midiStats().ignored==2);CHECK(p->midiStats().accepted==1);CHECK(p->getCurrentProgram()==7);
  const auto acceptedBeforeFlood=p->midiStats().accepted;for(unsigned v=0;v<512;++v)message(m,0,26,v%128);p->processBlock(b,m);CHECK(p->midiStats().accepted-acceptedBeforeFlood==64);CHECK(p->midiStats().dropped==448);CHECK(p->snapshot().panel.extended[2]==126);
 }
 struct Event{unsigned at,cc,v;};
 const Event events[]={{0,19,112},{1,26,0},{31,19,64},{31,19,0},{32,19,64},{63,19,112},{64,26,42},{127,26,83},{511,19,104},{777,26,82},{1024,26,127}};
 unsigned long long compared=0;
 for(double rate:{44100.,48000.,96000.}){
  auto p=std::make_unique<Processor>(),ref=std::make_unique<Processor>();const auto s=initial();CHECK(p->restoreSnapshot(s)&&ref->restoreSnapshot(s));p->prepareToPlay(rate,2048);ref->prepareToPlay(rate,2048);CHECK(p->acceptsMidi()&&!p->producesMidi());
  for(unsigned block=0;block<20;++block){
   juce::AudioBuffer<float>a(2,2048),expected(2,2048);for(unsigned c=0;c<2;++c)for(unsigned i=0;i<2048;++i){const float x=.02f*std::sin(float((block*2048+i)*.027+c*.2));a.setSample(int(c),int(i),x);expected.setSample(int(c),int(i),x);}
   juce::MidiBuffer m;if(block==3)for(auto e:events)message(m,int(e.at),e.cc,e.v);p->processBlock(a,m);unsigned cursor=0;
   const auto render=[&](unsigned until){if(until==cursor)return;juce::AudioBuffer<float>part(2,int(until-cursor));for(int c=0;c<2;++c)part.copyFrom(c,0,expected,c,int(cursor),int(until-cursor));juce::MidiBuffer noMidi;ref->processBlock(part,noMidi);for(int c=0;c<2;++c)expected.copyFrom(c,int(cursor),part,c,0,int(until-cursor));cursor=until;};
   if(block==3)for(auto e:events){render(e.at);auto state=ref->snapshot();applyResearchMidi(state,{std::uint8_t(e.cc),std::uint8_t(e.v)});CHECK(ref->restoreSnapshot(state));juce::AudioBuffer<float>empty(2,0);juce::MidiBuffer noMidi;ref->processBlock(empty,noMidi);}render(2048);
   for(int c=0;c<2;++c){CHECK(std::memcmp(a.getReadPointer(c),expected.getReadPointer(c),2048*sizeof(float))==0);compared+=2048;}
   CHECK(p->failure()==0&&ref->failure()==0);
  }
  const auto x=p->snapshot(),y=ref->snapshot();CHECK(std::memcmp(&x,&y,sizeof x)==0);CHECK(p->midiStats().accepted==11);
 }
 {
  MidiInputQueue<>q;std::atomic<bool>ok{true};std::thread producer([&]{for(unsigned i=0;i<100000;++i){const MidiControl e{19,std::uint8_t(i%128)};while(!q.push(e))std::this_thread::yield();}});for(unsigned i=0;i<100000;++i){MidiControl e;while(!q.pop(e))std::this_thread::yield();if(e.cc!=19||e.value!=i%128)ok=false;}producer.join();CHECK(ok);
 }
#if !LF_ASAN_VALIDATION
 HostHeapCounts probe{},audioHeap{};
 host_heap_begin();const auto probeValue=allocation_probe_C()+allocation_probe_CXX();host_heap_end(&probe);CHECK(probeValue==46);CHECK(probe.v[0]&&probe.v[1]&&probe.v[2]&&probe.v[3]&&probe.v[4]&&probe.v[5]);
 {
  auto p=std::make_unique<Processor>();p->restoreSnapshot(initial());p->prepareToPlay(48000,512);juce::AudioBuffer<float>b(2,512);b.clear();juce::MidiBuffer m;m.ensureSize(16384);
  for(unsigned i=0;i<64;++i)message(m,int(i*8),i%2?19:26,i%128);
  host_heap_begin();p->processBlock(b,m);host_heap_end(&audioHeap);for(auto n:audioHeap.v)CHECK(n==0);CHECK(p->failure()==0);
 }
#endif
 {
  auto p=std::make_unique<Processor>();p->restoreSnapshot(initial());p->prepareToPlay(48000,256);std::thread writer([&]{for(unsigned i=0;i<10000;++i){p->getParameters()[LeftTime]->setValue(float(i%256)/255);p->getParameters()[LeftResonatorType]->setValue(float(i%3)/2);}p->getParameters()[LeftTime]->setValue(77.f/255);p->getParameters()[LeftResonatorType]->setValue(1);});
  juce::AudioBuffer<float>b(2,256);juce::MidiBuffer m;m.ensureSize(16384);for(unsigned block=0;block<500;++block){b.clear();message(m,0,19,96);message(m,31,26,42);message(m,63,19,104);message(m,127,26,83);p->processBlock(b,m);CHECK(p->failure()==0);}writer.join();for(unsigned n=0;n<16&&p->pendingMidiEventsForTest();++n){b.clear();p->processBlock(b,m);}CHECK(p->pendingMidiEventsForTest()==0);const auto s=p->snapshot();CHECK(s.panel.frame[1]==77);CHECK(lf_research::resonatorType(s.panel,0)==2);CHECK(std::abs(modifyUnit(s,1)-104.f/127.f)<.006f&&mode(s.panel,1)==9&&s.panel.extended[2]==166);CHECK(p->midiStats().accepted+p->midiStats().dropped==2000);
 }
#if LF_ASAN_VALIDATION
 constexpr const char*heapReport="\"MIDI_audio_callback_heap_calls\":null,\"heap_probe_calibrated\":false,\"ASAN_UBSAN_validation\":true,\"leak_detection\":false,";
#else
 constexpr const char*heapReport="\"MIDI_audio_callback_heap_calls\":0,\"heap_probe_calibrated\":true,\"ASAN_UBSAN_validation\":false,";
#endif
 std::printf("{\"passed\":true,\"checks\":%llu,\"parser_cases\":262144,\"legacy_packed_selector_states\":256,\"sample_timed_PCM_samples_compared\":%llu,\"MIDI_channel\":3,\"CC19_CC26\":true,\"state_bytes\":56,%s\"concurrent_UI_disjoint_edits_preserved\":true,\"SPSC_messages_compared\":100000,\"hardware_audio_or_MIDI_opened\":false}\n",checks,compared,heapReport);
}
