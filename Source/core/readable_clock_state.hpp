#pragma once
#include <cstdint>

namespace lf_clock {
// Raw tick counts and history words are deliberately unsigned. Signed ARM
// comparisons and wrapping differences are implemented explicitly in the cpp.
struct State {
    std::uint32_t elapsed = 0;
    std::uint32_t selected_period = 0;
    std::uint32_t latest_period = 0;
    std::uint32_t filtered_period = 0;
    std::uint32_t outlier_count = 0;
    std::uint32_t history_count = 0;
    std::uint32_t write_head = 0;
    std::uint32_t pending = 0;
    std::uint32_t reset_on_source1 = 0;
    std::uint32_t history[128]{};
};
struct Frame {
    std::uint32_t source = 0;
    std::uint32_t free_gate = 1;
    float raw_period = 16384.f;
    float consumer_period = 16384.f;
};
// Called for elapsed audio frames, not a wall clock or a physical sample rate.
void advance_audio_frames(State&, std::uint32_t frames = 1) noexcept;
// D17C callback after caller has acknowledged its EXTI pending bit.
void capture_edge(State&) noexcept;
// source0/free-flag, source1 mode vote/reset, source>=2 deadband filter.
// Input frame flag is the already received frame[10], not an external MIDI CC.
Frame select_source(State&, std::uint8_t source_byte, std::uint8_t flags10) noexcept;
bool valid(const State&) noexcept;
}

extern "C" {
std::uint32_t lf_clock_state_bytes();
std::uint32_t lf_clock_frame_bytes();
int lf_clock_advance(lf_clock::State*, std::uint32_t frames);
int lf_clock_capture(lf_clock::State*);
int lf_clock_select(lf_clock::State*, std::uint8_t source, std::uint8_t flags10, lf_clock::Frame*);
}
