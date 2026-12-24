#pragma once
#include <cstdint>
namespace lf_gen {
// One 56-byte oscillator. Unused word is preserved, never interpreted.
struct Motion {
    float frequency, preserved;
    float current_rate, target_rate, rate_step;
    float amplitude, amplitude_target, amplitude_smoothing;
    float phase, segment_frames;
    std::int32_t frame_index, minimum_segment_frames;
    float output;
    std::int32_t previous_sign;
};
using Cosine = float(*)(float);
// Both share a caller-owned uint32 RNG. Left/right rounding differs in ROM.
void motion_step(Motion& left, Motion& right, std::uint32_t& seed,
                 float frequency, float unscaled_rate, Cosine cosine=nullptr) noexcept;
}
extern "C" {
unsigned lf_gen_motion_bytes();
void lf_gen_motion_step(lf_gen::Motion*,lf_gen::Motion*,std::uint32_t*,float,float,lf_gen::Cosine);
}
