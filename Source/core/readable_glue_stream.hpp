#pragma once
#include "readable_glue_saturation.hpp"
#include <cstdint>

// Fixed-image research core. Inputs are the already-combined effect bus;
// target_glue is the normalized daughter target, not external MIDI CC.
struct GlueDetectorState {
    float ring[256]{};
    float sum=0.f, rms=0.f, level=0.f, gain=0.f;
    uint32_t index=0;
};
struct GlueStreamState {
    float target_glue=0.f, glue=0.f;
    float saturation_amount=0.f, compression_strength=0.f, compression_A=1.f;
    float a=0.f, c=0.f, N=0.f;
    GlueMagneticParameters magnetic_parameters{};
    GlueMagneticState magnetic[2]{};
    float saturation_fade=0.f, compression_fade=0.f;
    GlueDetectorState detector[2]{};
};
using GlueExp = float (*)(float);
struct GlueStreamMath { GlueTanh tanh_fn=nullptr; GlueExp exp_fn=nullptr; };

void glue_stream_control_step(GlueStreamState& s, float normalized_target);
void glue_stream_bus_step(GlueStreamState& s, const float bus[2], float output[2],
                          const GlueStreamMath& math={});
void glue_stream_process(GlueStreamState& s, const float bus[2], float target, float output[2],
                         const GlueStreamMath& math={});

extern "C" {
void readable_glue_stream_reset(GlueStreamState* state);
void readable_glue_stream_control(GlueStreamState* state, float normalized_target);
void readable_glue_stream_bus(GlueStreamState* state, const float* bus, float* output,
                              const GlueStreamMath* math);
void readable_glue_stream_process(GlueStreamState* state, const float* bus, float normalized_target,
                                  float* output, const GlueStreamMath* math);
void readable_glue_stream_process_block(GlueStreamState* state, const float* interleaved_bus,
                                        const float* per_frame_targets, float constant_target,
                                        float* interleaved_output, uint32_t frames,
                                        const GlueStreamMath* math);
}
