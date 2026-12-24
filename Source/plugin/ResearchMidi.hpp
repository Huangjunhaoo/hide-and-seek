#pragma once
#include "Controls.hpp"
#include "ModifyControl.hpp"
#include <array>
#include <atomic>
#include <cstdint>
namespace lf_plugin {
struct MidiControl {std::uint8_t cc=0,value=0;};
inline bool parseResearchMidi(const std::uint8_t* data,int bytes,MidiControl& out)noexcept{
 if(data&&bytes==1&&data[0]==0xf8){out={129,0};return true;}
 if(data&&bytes==2&&data[0]==0xc2&&data[1]<128){out={128,data[1]};return true;}
 if(!data||bytes!=3||data[0]!=0xb2||data[1]>=128||data[2]>=128||(data[1]!=19&&data[1]!=26&&data[1]!=20&&data[1]!=52&&(data[1]<61||data[1]>68)&&data[1]!=76&&data[1]!=77))return false;
 out={data[1],data[2]};return true;
}
inline void applyResearchMidi(Snapshot& s,MidiControl e)noexcept{
 // MODIFY traverses only the currently selected algorithm's native domain.
 const auto raw=std::uint8_t(unsigned(e.value)*2u);
 if(e.cc==19)setModifyUnit(s,1,float(e.value)/127.f);
 else if(e.cc==26)s.panel.extended[2]=raw;
 else if(e.cc==76)set(s,Sync,e.value?0.f:1.f);
 else if(e.cc==77)set(s,Trails,e.value?1.f:0.f);
 else if(e.cc==20)set(s,RampSpeed,float(e.value));
 else if(e.cc==52)set(s,RampEnabled,e.value?1.f:0.f);
 else if(e.cc>=61&&e.cc<=65)set(s,Parameter(RampLeftTime+unsigned(e.cc-61)),e.value?1.f:0.f);
 else if(e.cc==66)set(s,RampBounce,e.value?1.f:0.f);
 else if(e.cc==67)set(s,RampSweep,e.value?1.f:0.f);
 else if(e.cc==68)set(s,RampPolarity,e.value?0.f:1.f);
}
// One selected JUCE MidiInput producer, one audio/message consumer. Consumer
// handoff is only allowed after AudioDeviceManager has stopped its callback.
template<unsigned Capacity=512>class MidiInputQueue {
 static_assert((Capacity&(Capacity-1))==0);
 std::array<MidiControl,Capacity> data{};
 std::atomic<unsigned> write{0},read{0};
public:
 bool push(MidiControl value)noexcept{const auto w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);if(w-r==Capacity)return false;data[w&(Capacity-1)]=value;write.store(w+1,std::memory_order_release);return true;}
 bool pop(MidiControl& value)noexcept{const auto r=read.load(std::memory_order_relaxed),w=write.load(std::memory_order_acquire);if(r==w)return false;value=data[r&(Capacity-1)];read.store(r+1,std::memory_order_release);return true;}
 void clearStopped()noexcept{read.store(write.load(std::memory_order_acquire),std::memory_order_release);}
};
}
