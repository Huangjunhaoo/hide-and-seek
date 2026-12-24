#pragma once
#include "ResearchEngine.hpp"
namespace lf_scheduled {
using Panel=lf_research::Panel;
// Isolated asynchronous host experiment. All DSP objects/functions are supplied
// by the sealed v15 core. A block is released to the host FIFO only when its
// exact 255 idle foreground events complete successfully (or with zero output
// on failure). Never use a preview output buffer as audible completed output.
class Engine {
public:
 using Observer=lf_research::Engine::Observer;
 bool reset() noexcept;
 void receive(const std::uint8_t frame[14]) noexcept;
 void apply(const Panel&) noexcept;
 int process32(const std::int32_t input[64],std::int32_t preview[64]) noexcept;
 int serviceIdle(unsigned budget) noexcept;
 // The host provides an already-resolved beat period. No effect state or
 // audio history is imported. Called at the existing native callback boundary.
 void setTrailsConfiguration(unsigned mutedWhenOff)noexcept{
  // This UI switch changes disengagement behavior, not the selected algorithms.
  // Commit its configuration bit without requesting a mode/ring reinitialization.
  state_.lifecycle.transition.common_flag_actual=mutedWhenOff;
  state_.lifecycle.transition.common_flag_target=mutedWhenOff;
 }
 void setSynchronizedPeriod(std::uint32_t frames)noexcept{
  state_.lifecycle.controller.clock.selected_period=frames;
  state_.lifecycle.controller.clock.pending=0;
 }
 unsigned pending()const noexcept{return remaining_;}
 void setObserver(Observer o,void* c) noexcept{observer=o;observerContext=c;}
 const lf_engine::State& state()const noexcept{return state_;}
 int failure()const noexcept{return failure_;}
 std::uint64_t blocks()const noexcept{return blocks_;}
 std::uint64_t idleCalls()const noexcept{return idleCalls_;}
 std::uint64_t foregroundCalls()const noexcept{return foregroundCalls_;}
private:
 int foreground(unsigned endpoint) noexcept;
 lf_engine::State state_{};
 lf_engine::StartupStorage startup_{};
 lf_foreground::State mailbox_{};
 lf_engine::AudioMailboxBuffers io_{};
 lf_engine::ForegroundFrame frame_{};
 Panel last_{};bool havePanel=false,started=false;int failure_=0;std::uint64_t blocks_=0;
 Observer observer=nullptr;void* observerContext=nullptr;
 unsigned remaining_=0;std::uint64_t idleCalls_=0,foregroundCalls_=0;
};
}
