#include "PluginProcessor.hpp"
#include "FloatEnvironment.hpp"
#include "../baseline/PluginProcessor.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

struct NativeRecord {
 lf_engine::State state{};
 lf_engine::ForegroundFrame audio{},idle{};
 lf_engine::AudioMailboxBuffers audioIO{},idleIO{};
 bool hasAudio=false,complete=false;
};
struct Compare {
 std::unique_ptr<lf_baseline::Processor> old=std::make_unique<lf_baseline::Processor>();
 std::unique_ptr<lf_plugin::Processor> candidate=std::make_unique<lf_plugin::Processor>();
 std::vector<NativeRecord> records;
 lf_engine::ForegroundFrame startup{};lf_engine::AudioMailboxBuffers startupIO{};
 std::size_t written=0,read=0,baseAudio=0,candidateAudio=0,stateChecks=0,audioChecks=0,startupChecks=0;
 std::size_t firstBad=0,mismatches=0;bool passed=true,haveStartup=false,inject=false;
 unsigned initialLeft=0,initialRight=0;bool initialModesSeen=false;
 void bad(){passed=false;if(!mismatches)firstBad=read;++mismatches;}
 static void baseObserve(const lf_engine::State&state,const lf_engine::AudioMailboxBuffers&io,const lf_engine::ForegroundFrame&f,unsigned endpoint,void*opaque){
  auto&s=*static_cast<Compare*>(opaque);
  if(endpoint==1){s.startup=f;s.startupIO=io;s.haveStartup=true;return;}
  auto&r=s.records[s.written%s.records.size()];
  if(endpoint==2){
   if(s.written-s.read>=s.records.size()||r.hasAudio||r.complete){s.bad();return;}
   r.audio=f;r.audioIO=io;r.hasAudio=true;++s.baseAudio;
   if(s.inject&&s.baseAudio==384)const_cast<lf_engine::State&>(state).lifecycle.transition.slot[0].current_mode=13;
  }
  if(endpoint==3){
   if(!r.hasAudio){s.bad();return;}
   std::memcpy(&r.state,&state,sizeof(state));r.idle=f;r.idleIO=io;r.complete=true;++s.written;
  }
 }
 static void observe(const lf_engine::State&state,const lf_engine::AudioMailboxBuffers&io,const lf_engine::ForegroundFrame&f,unsigned endpoint,void*opaque){
  auto&s=*static_cast<Compare*>(opaque);
  if(endpoint==1){if(!s.haveStartup||std::memcmp(&f,&s.startup,sizeof(f))||std::memcmp(&io,&s.startupIO,sizeof(io)))s.bad();++s.startupChecks;return;}
  auto&r=s.records[s.read%s.records.size()];
  if(endpoint==2){
   if(!r.hasAudio||std::memcmp(&f,&r.audio,sizeof(f))||std::memcmp(&io,&r.audioIO,sizeof(io)))s.bad();
   ++s.candidateAudio;++s.audioChecks;
   const auto&t=state.lifecycle.transition;
   if(t.slot[0].current_mode==s.initialLeft&&t.slot[1].current_mode==s.initialRight&&!t.slot[0].clearing&&!t.slot[1].clearing)s.initialModesSeen=true;
   if(s.inject&&s.candidateAudio==384)const_cast<lf_engine::State&>(state).lifecycle.transition.slot[0].current_mode=13;
  }
  if(endpoint==3){
   if(!r.complete||std::memcmp(&state,&r.state,sizeof(state))||std::memcmp(&f,&r.idle,sizeof(f))||std::memcmp(&io,&r.idleIO,sizeof(io)))s.bad();
   r.hasAudio=r.complete=false;++s.read;++s.stateChecks;
  }
 }
 void restore(const lf_plugin::Snapshot&s){auto wire=lf_plugin::encode(s);old->setStateInformation(wire.data(),int(wire.size()));candidate->setStateInformation(wire.data(),int(wire.size()));}
};
int main(int argc,char**argv){
 if(argc!=7)return 2;juce::ScopedJuceInitialiser_GUI init;lf_plugin::FloatEnvironment environment;
 const unsigned left=unsigned(std::atoi(argv[1])),right=unsigned(std::atoi(argv[2]));const double rate=std::atof(argv[3]);
 const bool mixed=std::string(argv[4])=="mixed",inject=std::string(argv[5])=="fault";const std::string prefix=argv[6];
 if(left>11||right>11||rate<16000||rate>192000)return 3;
 const unsigned frames=unsigned(rate*2),maximum=mixed?2048:32;
 auto s=std::make_unique<Compare>();s->initialLeft=left;s->initialRight=right;s->inject=inject;
 s->records.resize(unsigned(std::ceil(maximum*31250./rate/32))+4);
 lf_plugin::Snapshot config;lf_plugin::set(config,lf_plugin::LeftMode,float(left));lf_plugin::set(config,lf_plugin::RightMode,float(right));lf_plugin::set(config,lf_plugin::OutputDB,-6);
 const auto initial=config;s->restore(config);s->old->prepareToPlay(rate,int(maximum));s->candidate->prepareToPlay(rate,int(maximum));
 auto&oldEngine=const_cast<lf_research::Engine&>(s->old->engineForTest());auto&newEngine=const_cast<lf_scheduled::Engine&>(s->candidate->engineForTest());
 oldEngine.setObserver(Compare::baseObserve,s.get());newEngine.setObserver(Compare::observe,s.get());
 juce::AudioBuffer<float>a(2,frames),b(2,frames);
 for(unsigned i=0;i<frames;++i){const double t=double(i)/rate;const float l=float(.16*std::sin(t*6.283185307179586*173.)+.045*std::sin(t*6.283185307179586*617.));const float r=float(.14*std::sin(t*6.283185307179586*239.+.3)+.055*std::sin(t*6.283185307179586*887.));a.setSample(0,int(i),l);a.setSample(1,int(i),r);b.setSample(0,int(i),l);b.setSample(1,int(i),r);}
 const double times[]={.25,.4,.55,.65,.75,.9,1.1,1.25,1.35,1.4,1.55,1.65};
 std::array<unsigned,12> events{};for(unsigned i=0;i<events.size();++i)events[i]=unsigned(times[i]*rate);
 unsigned event=0,chunk=0,at=0;bool hostBypass=false;juce::MidiBuffer midi;
 while(at<frames){
  if(event<events.size()&&at==events[event]){
   using namespace lf_plugin;
   switch(event){
    case 0:set(config,LeftTime,195);set(config,RightTime,85);set(config,LeftAlt,40);set(config,RightAlt,185);set(config,Glue,64);break;
    case 1:set(config,LeftModify,125);set(config,RightModify,125);break;
    case 2:set(config,LeftMode,8);set(config,RightMode,9);break;
    case 3:set(config,LeftHold,1);set(config,RightHold,1);set(config,Mix,180);set(config,Glue,0);break;
    case 4:set(config,LeftHold,0);set(config,RightHold,0);set(config,Route,2);set(config,Spread,2);break;
    case 5:set(config,LeftMode,float(right));set(config,RightMode,float(left));break;
    case 6:config=initial;break;
    case 7:hostBypass=true;break;
    case 8:hostBypass=false;break;
    case 9:set(config,Bypass,1);break;
    case 10:set(config,Bypass,0);break;
    case 11:set(config,InputDB,-9);set(config,OutputDB,-12);break;
   }
   s->restore(config);++event;
  }
  constexpr unsigned sizes[]={1,7,31,32,33,257,2048};unsigned n=mixed?sizes[chunk++%7]:32;
  n=std::min(n,frames-at);if(event<events.size())n=std::min(n,events[event]-at);
  float*pa[]={a.getWritePointer(0,int(at)),a.getWritePointer(1,int(at))};float*pb[]={b.getWritePointer(0,int(at)),b.getWritePointer(1,int(at))};
  juce::AudioBuffer<float>x(pa,2,int(n)),y(pb,2,int(n));
  if(hostBypass){s->old->processBlockBypassed(x,midi);s->candidate->processBlockBypassed(y,midi);}else{s->old->processBlock(x,midi);s->candidate->processBlock(y,midi);}
  at+=n;
 }
 s->candidate->settleForTest();
 const bool pcm=std::memcmp(a.getReadPointer(0),b.getReadPointer(0),frames*4)==0&&std::memcmp(a.getReadPointer(1),b.getReadPointer(1),frames*4)==0;
 const bool terminal=std::memcmp(&oldEngine.state(),&newEngine.state(),sizeof(lf_engine::State))==0;
 juce::MemoryBlock oldState,newState;s->old->getStateInformation(oldState);s->candidate->getStateInformation(newState);
 const bool wire=oldState==newState&&oldState.getSize()==56;
 const auto&tr=s->candidate->transportForTest();s->passed&=pcm&&terminal&&wire&&s->read==s->written&&s->initialModesSeen&&s->baseAudio==s->candidateAudio;
 s->passed&=s->candidate->getLatencySamples()==s->old->getLatencySamples()&&!tr.underflows()&&!tr.overflows()&&!tr.protocolErrors();
 s->passed&=inject?(s->candidate->failure()==-2&&s->old->failure()==-2):(s->candidate->failure()==0&&s->old->failure()==0&&newEngine.idleCalls()==tr.nativeBlocks()*255);
 for(unsigned which=0;which<2;++which){auto*f=std::fopen((prefix+(which?"_candidate":"_baseline")+".f32").c_str(),"wb");if(!f)return 4;auto&audio=which?b:a;for(unsigned c=0;c<2;++c)s->passed&=std::fwrite(audio.getReadPointer(c),sizeof(float),frames,f)==frames;std::fclose(f);}
 auto*f=std::fopen((prefix+"_state56.bin").c_str(),"wb");if(!f)return 5;s->passed&=std::fwrite(newState.getData(),1,newState.getSize(),f)==newState.getSize();std::fclose(f);
 std::printf("{\"passed\":%s,\"left\":%u,\"right\":%u,\"host_rate\":%.0f,\"host_frames\":%u,\"partition\":\"%s\",\"fault_injected_after_audio_block384\":%s,\"PCM_bitexact\":%s,\"terminal_State_bitexact\":%s,\"state56_bitexact\":%s,\"initial_modes_observed\":%s,\"native_audio_endpoint_checks\":%zu,\"whole_native_end_State_Frame_IO_checks\":%zu,\"native_end_records_saved\":%zu,\"mismatch_count\":%zu,\"first_mismatch_native\":%zu,\"candidate_fault\":%d,\"baseline_fault\":%d,\"native_blocks\":%llu,\"idle_foregrounds\":%llu,\"foreground_calls\":%llu,\"underflows\":%llu,\"overflows\":%llu,\"forced_drains\":%llu,\"protocol_errors\":%llu,\"latency_samples\":%d,\"device_access\":false}\n",s->passed?"true":"false",left,right,rate,frames,mixed?"mixed":"32",inject?"true":"false",pcm?"true":"false",terminal?"true":"false",wire?"true":"false",s->initialModesSeen?"true":"false",s->audioChecks,s->stateChecks,s->written,s->mismatches,s->firstBad,s->candidate->failure(),s->old->failure(),tr.nativeBlocks(),newEngine.idleCalls(),newEngine.foregroundCalls(),tr.underflows(),tr.overflows(),tr.forcedDrains(),tr.protocolErrors(),s->candidate->getLatencySamples());
 return s->passed?0:1;
}
