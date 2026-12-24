#include "readable_clock_state.hpp"
#include <algorithm>
#include <cstring>

namespace lf_clock {
namespace {
std::int32_t signed_word(std::uint32_t bits) noexcept {
    std::int32_t result;
    std::memcpy(&result, &bits, sizeof result);
    return result;
}
// The original wraps subtraction/negation at 32 bits. In particular INT_MIN
// remains negative after negate; this is not an unbounded mathematical abs.
std::int32_t absolute_difference(std::uint32_t a, std::uint32_t b) noexcept {
    std::uint32_t bits = a - b;
    if (bits & 0x80000000u) bits = 0u - bits;
    return signed_word(bits);
}
std::uint32_t history_word(const State& state, std::uint32_t index) noexcept {
    // Original count can grow from 128 to 129. Its 129th raw word aliases the
    // write_head scalar at F90. Keep this explicit, without out-of-bounds C++.
    return index == 128 ? state.write_head : state.history[index];
}
void vote(State& state) noexcept {
    if (state.history_count <= 128) ++state.history_count;
    state.pending = 0;
    std::uint32_t best_count = 0;
    std::uint32_t selected = 0;
    for (std::uint32_t candidate = 0; candidate < state.history_count; ++candidate) {
        const auto value = history_word(state, candidate);
        std::uint32_t count = 0;
        for (std::uint32_t other = 0; other < state.history_count; ++other)
            count += value == history_word(state, other);
        // Original retains the first candidate when multiplicities tie.
        if (count > best_count) {
            best_count = count;
            selected = value;
        }
    }
    state.selected_period = selected;
}
}

bool valid(const State& state) noexcept {
    return state.history_count <= 129 && state.write_head < 128 &&
           state.outlier_count <= 2 && state.pending <= 1 &&
           state.reset_on_source1 <= 1;
}

void advance_audio_frames(State& state, std::uint32_t frames) noexcept {
    state.elapsed += frames;
}

void capture_edge(State& state) noexcept {
    const auto period = state.elapsed;
    state.latest_period = period;
    std::uint32_t write_index;
    if (absolute_difference(state.selected_period, period) > 1000) {
        ++state.outlier_count;
        if (state.outlier_count > 2) {
            state.outlier_count = 0;
            state.history_count = 0;
            state.write_head = 1;
            write_index = 0;
        } else {
            write_index = state.write_head;
            state.write_head = (state.write_head + 1) & 127u;
        }
    } else {
        state.outlier_count = 0;
        write_index = state.write_head;
        state.write_head = (state.write_head + 1) & 127u;
    }
    state.pending = 1;
    state.elapsed = 0;
    state.history[write_index] = period;
}

Frame select_source(State& state, std::uint8_t source_byte, std::uint8_t flags10) noexcept {
    Frame out;
    if (source_byte == 0) {
        state.reset_on_source1 = 1;
        out.free_gate = ((flags10 >> 2) ^ 1u) & 1u;
    } else if (source_byte == 1) {
        if (state.pending == 1) vote(state);
        out.source = 1;
        out.free_gate = 0;
        // The snapshot is captured before resetting the history.
        out.raw_period = static_cast<float>(signed_word(state.selected_period));
        if (state.reset_on_source1 != 0) {
            state.write_head = 0;
            state.history_count = 0;
            state.outlier_count = 0;
            // Original memset length is 508, so history[127] survives.
            std::fill_n(state.history, 127, 0u);
            state.reset_on_source1 = 0;
        }
    } else {
        if (absolute_difference(state.latest_period, state.filtered_period) > 128)
            state.filtered_period = state.latest_period;
        state.reset_on_source1 = 1;
        out.source = 2;
        out.free_gate = 0;
        // Signed fixed-point divide by 2 followed by truncation toward zero,
        // then integer-to-f32, in the original source2 branch.
        out.raw_period = static_cast<float>(signed_word(state.filtered_period) / 2);
    }
    out.consumer_period = std::max(out.raw_period, 100.f);
    return out;
}
}

extern "C" {
std::uint32_t lf_clock_state_bytes() { return sizeof(lf_clock::State); }
std::uint32_t lf_clock_frame_bytes() { return sizeof(lf_clock::Frame); }
int lf_clock_advance(lf_clock::State* state, std::uint32_t frames) {
    if (!state || !lf_clock::valid(*state)) return -1;
    lf_clock::advance_audio_frames(*state, frames);
    return 0;
}
int lf_clock_capture(lf_clock::State* state) {
    if (!state || !lf_clock::valid(*state)) return -1;
    lf_clock::capture_edge(*state);
    return 0;
}
int lf_clock_select(lf_clock::State* state, std::uint8_t source, std::uint8_t flags10, lf_clock::Frame* frame) {
    if (!state || !frame || !lf_clock::valid(*state)) return -1;
    *frame = lf_clock::select_source(*state, source, flags10);
    return 0;
}
}
