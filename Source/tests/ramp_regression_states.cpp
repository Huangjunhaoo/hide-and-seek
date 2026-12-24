#include "Controls.hpp"
#include "RampControl.hpp"
#include <filesystem>
#include <fstream>
using namespace lf_plugin;
int main(int argc,char**argv){if(argc!=2)return 2;std::filesystem::create_directories(argv[1]);for(unsigned m=0;m<12;++m){Snapshot s;s.panel.selectMode(0,m);s.panel.selectMode(1,(m+5)%12);s.panel.frame[11]=5;setKnobUnit(s,LeftModify,.55f);setKnobUnit(s,RightModify,.65f);set(s,LeftTime,101);set(s,RightTime,133);set(s,Blend,139);set(s,Mix,180);set(s,MasterWet,120);set(s,Route,float(m%3));set(s,Sync,float(m%2));set(s,Trails,float(m%2));const auto bytes=encode(s);std::ofstream out(std::filesystem::path(argv[1])/(std::to_string(m)+".state"),std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}return 0;}
