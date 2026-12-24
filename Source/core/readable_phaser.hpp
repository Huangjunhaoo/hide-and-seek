#pragma once
#include <cstdint>
constexpr uint32_t phaser_stage_capacity=64;
using PhaserSqrt=float(*)(float);
struct PhaserMath {PhaserSqrt sqrt_fn=nullptr;};
struct PhaserLimiterParameters {float threshold=.15000000596046448f,ratio=4.f,slope=.25f;};
struct PhaserChannelState {float feedback_carry=0.f,mean_square=0.f,limiter_gain=1.f;};
struct PhaserState {uint32_t active_stages=1;float stage_fade=0.f;PhaserChannelState channel[2]{};};
struct PhaserBuffers {float* channel[2];}; // two disjoint 64-float all-pass memories
struct PhaserParameters {
    float pole_amount=0.f,resonance=0.f,phase_cycles=0.f;
    uint32_t spread=0; // actual committed internal0/1, not external CC72
    PhaserLimiterParameters limiter[2]{};
};
struct PhaserFrame {
    float output[2]{},coefficient[2]{},feedback=0.f,output_scale=0.f;
    uint32_t processed_stages=0,requested_stages=0;
    float limiter_gain[2]{};
};
// Deliberate portable clean reset, distinct from actual image case4 dispatch.
void phaser_reset(PhaserState&,const PhaserBuffers&);
// Original C3FC state-related initializer: clears both64-float memories,
// feedback, limiter state and stage_fade; sets active_stages1.
// BIN CB2C dispatches this for mode10, not mode4; do not equate to3A recall.
void phaser_state_related_initialize(PhaserState&,const PhaserBuffers&,PhaserParameters&);
// Image case4 does not touch any of this kernel's owned state/buffers.
void phaser_mode4_preserve(PhaserState&,const PhaserBuffers&);
// Phase/control smoothing, HOLD PAUSE phase gate and outer route/EQ/Glue
// remain caller responsibilities. Inputs/outputs are internal audio units.
void phaser_process(PhaserState&,const PhaserBuffers&,const float input[2],
                    const PhaserParameters&,PhaserFrame&,const PhaserMath& math={});
extern "C" {
uint32_t readable_phaser_state_size();
uint32_t readable_phaser_parameters_size();
uint32_t readable_phaser_frame_size();
uint32_t readable_phaser_buffers_size();
int readable_phaser_reset(PhaserState*,const PhaserBuffers*);
int readable_phaser_state_related_initialize(PhaserState*,const PhaserBuffers*,PhaserParameters*);
int readable_phaser_mode4_preserve(PhaserState*,const PhaserBuffers*);
int readable_phaser_process(PhaserState*,const PhaserBuffers*,const float*,const PhaserParameters*,PhaserFrame*,const PhaserMath*);
int readable_phaser_process_block(PhaserState*,const PhaserBuffers*,const float* interleaved_input,
                                  const PhaserParameters* per_frame_parameters,const PhaserParameters* constant_parameters,
                                  float* interleaved_output,uint32_t frames,const PhaserMath*);
}
