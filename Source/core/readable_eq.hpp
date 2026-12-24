#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace lostfound_eq {

// One stereo processing slot. Pair order corresponds to original output
// E6D8+slot4 / E6D0+slot4. External physical routing is outside this API.
struct State { float left_fast=0, left_low=0, right_fast=0, right_low=0; };
struct Coefficients { float feedback, input_scale, lowpass_scale, ratio, normalization; };
struct Weights { float wet, dry; };
struct Pair { float left, right; };
enum class Order : std::uint32_t { Shared=0, Inline=1 };
using ExpFunction = float (*)(float argument, void* context);

// Coefficient position is an already smoothed internal consumer. Finite-domain
// contract [0,1.01]; no interpretation as MIDI CC or measured physical rate.
// A null callback selects host expf, which is not claimed ARM-bit-identical.
Coefficients coefficients(float position, Order order,
                          ExpFunction exp_function=nullptr, void* context=nullptr);

inline float smooth_position(float current, float target) {
    const float updated=std::fma(target-current,.003000000026077032f,current);
    return std::fmin(updated,1.f); // actual consumer caps the upper endpoint
}

// Exact selector equality from ROM, not a bool conversion or nonzero test.
inline float advance_gate(float current, float selector) {
    const float step=selector==1.f ? .0005000000237487257f : -.0010000000474974513f;
    const float value=current+step;
    return value<=0.f ? 0.f : value>=1.f ? 1.f : value;
}

// amount_mix and wet_fade are explicit original audio-rate consumers. Their
// engage/mode/clearing control sources are not inferred by this component.
inline Weights weights(float amount_mix, float wet_fade, float gate) {
    const float complement=1.f-amount_mix;
    return {wet_fade,complement*gate};
}

Pair process_pair(State& state, const Coefficients& c, Pair wet, Pair dry,
                  Weights mix, Order order);

// Inputs may be the same interleaved buffer as outputs. Coefficients and
// weights may change each frame. All storage belongs to the caller.
void process_block(State& state, const Coefficients* c, const Weights* mix,
                   const float* wet, const float* dry, float* output,
                   std::size_t frames, Order order);

} // namespace lostfound_eq
