#pragma once
#include <cstdint>

namespace lf_receiver {
constexpr std::uint32_t chunk_bytes = 14;
constexpr std::uint32_t mirror_words = 256;
constexpr std::uint32_t raw_bank_bytes = mirror_words * 4;
constexpr std::uint32_t frame_offset = 64;
struct State {
    std::uint32_t synchronized = 0;
    std::int32_t header_offset = 0;
    std::int32_t last_copy_index = 0;
    std::uint8_t raw_bank[raw_bank_bytes]{};
};
struct Result {
    std::uint32_t synchronized_now = 0;
    std::uint32_t copied_bytes = 0;
    std::uint32_t mirror_index = 0;
    std::uint32_t mirror_value = 0;
    std::uint32_t final_frame_header = 0;
};
// Same layout as an already-received InternalControl input. Two padding bytes
// separate the raw14 frame from nine byte-valued u32 mirrors.
struct Snapshot {
    std::uint8_t frame[14]{};
    std::uint32_t extended[9]{};
};
bool valid(const State&) noexcept;
Result process(State&, const std::uint8_t chunk14[chunk_bytes]) noexcept;
void snapshot(const State&, Snapshot&) noexcept;
// Raw span preserves the original unchecked index store, including overlap of
// frame64..77 with mirror16..19. This is NOT a mainboard MIDI/knob decoder.
// Whole-engine interpretation of writes outside mirror0..8 is caller-owned.
}
extern "C" {
unsigned lf_control_receiver_state_bytes();
unsigned lf_control_receiver_result_bytes();
unsigned lf_control_receiver_snapshot_bytes();
int lf_control_receiver_process(lf_receiver::State*, const std::uint8_t* chunk14, lf_receiver::Result*);
int lf_control_receiver_snapshot(const lf_receiver::State*, lf_receiver::Snapshot*);
}
