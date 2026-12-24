#pragma once
#include "pure_engine_startup.hpp"
#include <array>
#include <cstdint>
namespace lf_research {
struct Panel {
 std::array<std::uint8_t,14> frame{{196,125,125,125,103,125,103,0,0,21,80,5,125,0}};
 std::array<std::uint8_t,9> extended{{125,0,125,125,0,125,25,0,0}};
 std::uint8_t hemisphere=0; // UI-owned hysteresis history, not a DSP RAM import.
 void selectMode(unsigned slot,unsigned mode) noexcept;
 void setModify(unsigned slot,std::uint8_t value) noexcept;
 void setSpread(unsigned selection) noexcept; //0off,1left,2both,3right
};
class Engine {
public:
 using Observer=void(*)(const lf_engine::State&,const lf_engine::AudioMailboxBuffers&,const lf_engine::ForegroundFrame&,unsigned endpoint,void*);
 bool reset() noexcept;
 void receive(const std::uint8_t frame[14]) noexcept;
 void apply(const Panel&) noexcept;
 int process32(const std::int32_t input[64],std::int32_t output[64]) noexcept;
 void setObserver(Observer o,void* c) noexcept{observer=o;observerContext=c;}
 const lf_engine::State& state()const noexcept{return state_;}
 int failure()const noexcept{return failure_;}
 std::uint64_t blocks()const noexcept{return blocks_;}
private:
 int foreground(unsigned endpoint) noexcept;
 lf_engine::State state_{};
 lf_engine::StartupStorage startup_{};
 lf_foreground::State mailbox_{};
 lf_engine::AudioMailboxBuffers io_{};
 lf_engine::ForegroundFrame frame_{};
 Panel last_{};bool havePanel=false,started=false;int failure_=0;std::uint64_t blocks_=0;
 Observer observer=nullptr;void* observerContext=nullptr;
};
}
