#include "PluginProcessor.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
using namespace lf_plugin;
static Snapshot sound(int n){Snapshot s;s.panel.selectMode(0,unsigned(n?3:0));s.panel.selectMode(1,unsigned(n?9:6));set(s,LeftTime,float(n?190:60));set(s,RightTime,float(n?180:70));set(s,InputDB,n?6.f:0.f);return s;}
static int bank(){
 ProgramBank writer;auto a=sound(0),b=sound(1);if(!writer.save(23,"same-name",a))return 4;ProgramBank reader;Snapshot got;if(!reader.read(23,got))return 5;
 const auto file=writer.file(23);auto stamp=file.getLastModificationTime();auto size=file.getSize();auto id=file.getFileIdentifier();
 if(!writer.save(23,"same-name",b)||!file.setLastModificationTime(stamp))return 6;
 const bool equalMetadata=file.getLastModificationTime()==stamp&&file.getSize()==size;
 const bool replaced=file.getFileIdentifier()!=id;reader.refresh();if(!reader.read(23,got))return 7;
 ProgramBank fresh;Snapshot disk;if(!fresh.read(23,disk))return 8;
 const bool pass=encode(got)==encode(b),diskOK=encode(disk)==encode(b);
 std::printf("{\"check\":\"atomic_preset_replacement\",\"passed\":%s,\"same_millisecond_and_size\":%s,\"file_identifier_changed\":%s,\"fresh_instance_reads_correct_file\":%s,\"cached_reader_updated\":%s}\n",pass?"true":"false",equalMetadata?"true":"false",replaced?"true":"false",diskOK?"true":"false",pass?"true":"false");return pass?0:1;
}
static int pending(const juce::String&kind){
 auto p=std::make_unique<Processor>();for(int n=0;n<2;++n){p->restoreSnapshot(sound(n));if(!p->saveProgram(n,"slot"+juce::String(n)))return 4;}p->setCurrentProgram(0);
 std::atomic<bool>stop{false};std::atomic<unsigned>ready{0};std::vector<std::thread>writers;
 for(unsigned t=0;t<8;++t)writers.emplace_back([&,t]{++ready;unsigned n=t;while(!stop.load(std::memory_order_relaxed)){p->parameter(LeftEQ).setValue(float(n++%256)/255);}});
 while(ready!=8)std::this_thread::yield();int queued=-1;unsigned attempts=0;
 for(;attempts<500000;++attempts){int want=1-p->getCurrentProgram();p->setCurrentProgram(want);if(p->getCurrentProgram()!=want){queued=want;break;}}
 stop=true;for(auto&t:writers)t.join();if(queued<0){std::printf("{\"check\":\"pending_request_setup\",\"inconclusive\":true,\"attempts\":%u}\n",attempts);return 3;}
 int latest=1-queued;auto expected=sound(latest);
 if(kind=="restore"){auto wire=programState(expected,latest,latest);p->setStateInformation(wire.data(),int(wire.size()));}
 else if(kind=="snapshot"){latest=p->getCurrentProgram();p->restoreSnapshot(expected);}
 else if(kind=="empty"){latest=127;expected=p->snapshot();p->setCurrentProgram(127);}
 else if(kind=="invalid-state"){auto wire=programState(expected,latest,latest);wire[25]^=1;p->setStateInformation(wire.data(),int(wire.size()));latest=queued;expected=sound(queued);}
 else if(kind=="invalid-PC"){p->setCurrentProgram(-1);p->setCurrentProgram(128);latest=queued;expected=sound(queued);}
 else p->setCurrentProgram(latest);
 const bool correctBefore=p->getCurrentProgram()==latest&&encode(p->snapshot())==encode(expected);
 juce::AudioBuffer<float>zero(2,0);juce::MidiBuffer m;p->processBlock(zero,m);
 const bool pass=p->getCurrentProgram()==latest&&encode(p->snapshot())==encode(expected);
 std::printf("{\"check\":\"%s\",\"passed\":%s,\"deferred_PC_reproduced\":true,\"attempts\":%u,\"deferred_program\":%d,\"latest_expected_program\":%d,\"correct_before_audio_callback\":%s,\"observed_program_after_callback\":%d}\n",kind.toRawUTF8(),pass?"true":"false",attempts,queued,latest,correctBefore?"true":"false",p->getCurrentProgram());return pass?0:1;
}
int main(int argc,char**argv){juce::ScopedJuceInitialiser_GUI gui;if(argc!=2)return 2;const juce::String mode(argv[1]);return mode=="bank"?bank():pending(mode);}
