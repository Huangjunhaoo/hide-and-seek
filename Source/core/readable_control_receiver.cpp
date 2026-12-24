#include "readable_control_receiver.hpp"
#include <cstring>
#include <cstddef>
#include <limits>

namespace lf_receiver {
bool valid(const State& state) noexcept {
    return state.synchronized <= 1 &&
        (state.synchronized == 0 || (state.header_offset >= 0 && state.header_offset < 14));
}
Result process(State& state, const std::uint8_t chunk[chunk_bytes]) noexcept {
    Result result;
    auto* frame = state.raw_bank + frame_offset;
    if (state.synchronized == 0) {
        for (std::uint32_t index = 0; index < chunk_bytes; ++index) {
            if (chunk[index] == 0xc4) {
                state.header_offset = static_cast<std::int32_t>(index);
                state.synchronized = 1;
                result.synchronized_now = 1;
                break;
            }
        }
        // The original scan call does not copy this DMA chunk into the frame.
    } else {
        const auto offset = static_cast<std::uint32_t>(state.header_offset);
        for (std::uint32_t index = 0; index < chunk_bytes; ++index)
            frame[(index + chunk_bytes - offset) % chunk_bytes] = chunk[index];
        state.last_copy_index = 13 - state.header_offset;
        result.copied_bytes = chunk_bytes;
    }
    // Capture both source bytes before the raw u32 store. Its destination may
    // overlap the frame itself; writing only a nine-entry mirror would differ.
    result.mirror_index = frame[7];
    result.mirror_value = frame[8];
    const auto address = 4 * result.mirror_index;
    state.raw_bank[address] = static_cast<std::uint8_t>(result.mirror_value);
    state.raw_bank[address + 1] = state.raw_bank[address + 2] = state.raw_bank[address + 3] = 0;
    result.final_frame_header = frame[0];
    return result;
}
void snapshot(const State& state, Snapshot& out) noexcept {
    std::memcpy(out.frame, state.raw_bank + frame_offset, chunk_bytes);
    for (unsigned index = 0; index < 9; ++index) {
        const auto* p = state.raw_bank + index * 4;
        out.extended[index] = static_cast<std::uint32_t>(p[0]) |
            (static_cast<std::uint32_t>(p[1]) << 8) |
            (static_cast<std::uint32_t>(p[2]) << 16) |
            (static_cast<std::uint32_t>(p[3]) << 24);
    }
}
}
namespace {
bool overlaps(const void* a, std::size_t n, const void* b, std::size_t m) noexcept {
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    if (x > std::numeric_limits<std::uintptr_t>::max() - n || y > std::numeric_limits<std::uintptr_t>::max() - m) return true;
    return x < y + m && y < x + n;
}
}
extern "C" {
unsigned lf_control_receiver_state_bytes() { return sizeof(lf_receiver::State); }
unsigned lf_control_receiver_result_bytes() { return sizeof(lf_receiver::Result); }
unsigned lf_control_receiver_snapshot_bytes() { return sizeof(lf_receiver::Snapshot); }
int lf_control_receiver_process(lf_receiver::State* state, const std::uint8_t* chunk, lf_receiver::Result* out) {
    if (!state || !chunk || !out || !lf_receiver::valid(*state)) return -1;
    if (overlaps(state,sizeof *state,chunk,14) || overlaps(state,sizeof *state,out,sizeof *out) || overlaps(chunk,14,out,sizeof *out)) return -2;
    *out = lf_receiver::process(*state,chunk);
    return 0;
}
int lf_control_receiver_snapshot(const lf_receiver::State* state, lf_receiver::Snapshot* out) {
    if (!state || !out || !lf_receiver::valid(*state)) return -1;
    if (overlaps(state,sizeof *state,out,sizeof *out)) return -2;
    lf_receiver::snapshot(*state,*out);
    return 0;
}
}
