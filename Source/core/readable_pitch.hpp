#pragma once
#include <cstdint>
// cold_transient_v4 finite API interval: 0x1p-12f..128; strictzero/tinycoldTIME excluded.
// ThisAPI range is a validated research profile, not allphysicalclockreachability.


// Fixed daughter-image research domain. These are algorithm inputs, not MIDI,
// clock transport, seconds or a host sample-rate adapter. No wrapper EQ/mix.
constexpr uint32_t pitch_ring_length=65536;
struct PitchKernelState {
    float capture_phase=0.f;
    uint32_t write_index=0, tap_count=0;
    float pitch_offset=.5f, transition_fade=0.f, rotation_phase=0.f, suboctave_gain=0.f;
    float history[2][4]{}; // newest first, signed fixed31 units stored as float32
};
struct PitchTimeState { float stage[4]{}; };
struct PitchProcessorState { PitchTimeState time; PitchKernelState kernel; };
struct PitchInternalParameters {
    float time_interval=.5f; // direct consumer for kernel; target for processor
    float pitch_amount=.25f, repeat_amount=0.f, freeze=0.f;
    uint32_t spread=0; // exactly0/1; selected before entering this kernel
};
struct PitchFrame { float output[2]{}; float time_interval=0.f; uint32_t ring_writes=0; };

// Explicit cleared research fixture. This does not model motherboard startup,
// incremental mode clearing, wrapper rearm/mute, bypass/trails or slot routing.
// The image mode initializer clears capture/history/head configuration, while
// retaining suboctave_gain and leaving rings and shared TIME stages untouched.
void pitch_mode_initialize(PitchKernelState&);
void pitch_reset(PitchProcessorState&,int16_t* left,int16_t* right,float initial_time_interval);
float pitch_time_step(PitchTimeState&,float target_interval);
uint32_t pitch_selected_taps(float internal_repeat_amount);
float pitch_selected_offset(float internal_pitch_amount);
void pitch_kernel_process(PitchKernelState&,int16_t* left,int16_t* right,
                          const float input[2],const PitchInternalParameters&,PitchFrame&);
void pitch_processor_process(PitchProcessorState&,int16_t* left,int16_t* right,
                             const float input[2],const PitchInternalParameters&,PitchFrame&);

extern "C" {
uint32_t readable_pitch_kernel_state_size();
uint32_t readable_pitch_processor_state_size();
uint32_t readable_pitch_parameters_size();
uint32_t readable_pitch_frame_size();
uint32_t readable_pitch_kernel_offset();
uint32_t readable_pitch_ring_size();
// Return0 on success, -1 on invalid pointers/domain. Invalid calls are rejected
// before a frame mutates. Block calls retain any preceding successful frames.
// Amounts/freeze remain0..1. TIME scope is declared above.
int readable_pitch_reset(PitchProcessorState*,int16_t*,int16_t*,float initial_time_interval);
int readable_pitch_mode_initialize(PitchKernelState*);
int readable_pitch_kernel(PitchKernelState*,int16_t*,int16_t*,const float*,const PitchInternalParameters*,PitchFrame*);
int readable_pitch_process(PitchProcessorState*,int16_t*,int16_t*,const float*,const PitchInternalParameters*,PitchFrame*);
int readable_pitch_process_block(PitchProcessorState*,int16_t*,int16_t*,const float* interleaved_input,
                                 const PitchInternalParameters* per_frame_parameters,
                                 const PitchInternalParameters* constant_parameters,
                                 float* interleaved_output,uint32_t frames);
}
