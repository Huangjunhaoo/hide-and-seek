#pragma once
#include "readable_glue_stream.hpp"
#include "readable_glue_output.hpp"
#include <cstddef>
#include <cstdint>

// Fixed-image digital research processor. dry[] is already preconditioned;
// effect_bus[] is already combined by the upstream two-effect routing layer.
// No MIDI conversion, physical I/O, arbitrary-rate adapter or hidden repair.
struct GlueProcessorTargets {
    float normalized_glue=0.f;
    float dry_mix=0.f;
    float wet_mix=0.f;
    float master_wet=0.f;
    float effect_gate_selector=0.f;
};
struct GlueProcessorState {
    GlueStreamState stream{};
    GlueOutputControls output_controls{};
    GlueOutputLimiterState limiter[2]{};
};
struct GlueProcessorFrame {
    float glue_bus[2]{};
    GlueOutputResult output{};
};

void glue_processor_process(GlueProcessorState& state,const float dry[2],const float effect_bus[2],
                            const GlueProcessorTargets& targets,GlueProcessorFrame& result,
                            const GlueStreamMath& math={});
void glue_processor_process_block(GlueProcessorState& state,const float* interleaved_dry,
                                  const float* interleaved_effect_bus,
                                  const GlueProcessorTargets* per_frame_targets,
                                  const GlueProcessorTargets* constant_targets,
                                  float* interleaved_limited,int32_t* interleaved_pcm,
                                  uint32_t frames,const GlueStreamMath& math={});

extern "C" {
uint32_t readable_glue_processor_state_size();
uint32_t readable_glue_processor_targets_size();
uint32_t readable_glue_processor_frame_size();
uint32_t readable_glue_processor_stream_offset();
uint32_t readable_glue_processor_controls_offset();
uint32_t readable_glue_processor_limiters_offset();
void readable_glue_processor_reset(GlueProcessorState* state);
void readable_glue_processor_process(GlueProcessorState* state,const float* dry,const float* effect_bus,
                                    const GlueProcessorTargets* targets,GlueProcessorFrame* result,
                                    const GlueStreamMath* math);
void readable_glue_processor_process_block(GlueProcessorState* state,const float* interleaved_dry,
                                          const float* interleaved_effect_bus,
                                          const GlueProcessorTargets* per_frame_targets,
                                          const GlueProcessorTargets* constant_targets,
                                          float* interleaved_limited,int32_t* interleaved_pcm,
                                          uint32_t frames,const GlueStreamMath* math);
}
