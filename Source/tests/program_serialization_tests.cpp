#include "PluginProcessor.hpp"
#include <atomic>
#include <cstdio>
#include <thread>
using namespace lf_plugin;
static Snapshot tone(int n){Snapshot s;s.panel.selectMode(0,unsigned(n?3:0));s.panel.selectMode(1,unsigned(n?9:6));set(s,LeftTime,n?190:60);return s;}
int main(){juce::ScopedJuceInitialiser_GUI gui;auto p=std::make_unique<Processor>();for(int n=0;n<2;++n){p->restoreSnapshot(tone(n));if(!p->saveProgram(n,"slot"+juce::String(n)))return 2;}p->setCurrentProgram(0);
 std::atomic<bool>stop{false};std::atomic<unsigned>events{0};std::thread audio([&]{juce::AudioBuffer<float>b(2,0);juce::MidiBuffer m;m.ensureSize(128);unsigned n=0;while(!stop){m.addEvent(juce::MidiMessage::programChange(3,int(n++%2)),0);p->processBlock(b,m);++events;}});
 unsigned examined=0,mismatch=0;int badSelected=-1,badActive=-1,badMode=-1;
 for(;examined<200000&&!mismatch;++examined){juce::MemoryBlock bytes;p->getStateInformation(bytes);Snapshot s;int selected=-1,active=-1;if(!readProgramState(bytes.getData(),bytes.getSize(),s,selected,active))return 3;if(selected<0||selected>1||active!=selected||encode(s)!=encode(tone(selected))){++mismatch;badSelected=selected;badActive=active;badMode=int(mode(s.panel,1));}}
 stop=true;audio.join();const bool pass=mismatch==0;
 std::printf("{\"passed\":%s,\"state_snapshots_examined\":%u,\"concurrent_PC_events\":%u,\"mismatched_snapshot_count\":%u,\"saved_selected_program\":%d,\"saved_active_program\":%d,\"saved_right_mode\":%d,\"expected_right_modes_by_slot\":[6,9],\"audio_device_opened\":false}\n",pass?"true":"false",examined,events.load(),mismatch,badSelected,badActive,badMode);return pass?0:1;}
