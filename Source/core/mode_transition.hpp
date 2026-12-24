#pragma once
#include <cstddef>
#include <cstdint>

namespace lf::mode_transition {
constexpr std::size_t main_words = 32768;
constexpr std::size_t short_words = 8192;
struct SlotState {
    std::uint32_t request;
    std::uint32_t clearing;
    std::uint32_t clear_index;
    std::uint32_t current_mode;
    std::uint32_t pending_mode;
    float spread_actual;
    float spread_target;
};
struct State {
    SlotState slot[2];
    std::uint32_t route_actual;
    std::uint32_t route_target;
    std::uint32_t common_flag_actual;
    std::uint32_t common_flag_target;
};
struct Inputs { float mode_fade[2]; };
// Caller-owned byte views. Each main range is 131072 bytes; each short
// range is 32768 bytes. All eight ranges must be disjoint and valid.
struct Buffers { std::uint8_t* main[2][2]; std::uint8_t* short_ring[2][2]; };
// Invoked synchronously after commit, before examining the following slot.
// The caller supplies initialization and any allocation policy. No exceptions
// may cross this callback or the C ABI. Callback effects on State/Inputs must
// follow the original initializer contract; buffers may be initialized there.
using Initializer = void (*)(std::uint32_t slot, std::uint32_t mode, void* context);
struct Frame {
    std::uint32_t started_mask;
    std::uint32_t completed_mask;
    std::uint32_t spread_committed_mask;
    std::uint32_t route_committed;
    std::uint32_t common_flag_committed;
    std::uint32_t words_cleared[2];
    std::uint32_t initializer_count;
    std::uint32_t initializer_slot[2];
    std::uint32_t initializer_mode[2];
};
// One original D208 worker invocation. This worker performs no allocation.
// Calling cadence, mode_fade progression and reasserting requests are external.
void process(State&, const Inputs&, const Buffers&, Initializer, void*, Frame&) noexcept;
static_assert(sizeof(SlotState) == 28);
static_assert(sizeof(State) == 72);
static_assert(sizeof(Inputs) == 8);
static_assert(sizeof(Frame) == 48);
}
extern "C" {
int lf_mode_transition_process(lf::mode_transition::State*, const lf::mode_transition::Inputs*,
    const lf::mode_transition::Buffers*, lf::mode_transition::Initializer, void*,
    lf::mode_transition::Frame*) noexcept;
std::size_t lf_mode_transition_state_size() noexcept;
std::size_t lf_mode_transition_inputs_size() noexcept;
std::size_t lf_mode_transition_buffers_size() noexcept;
std::size_t lf_mode_transition_frame_size() noexcept;
}
