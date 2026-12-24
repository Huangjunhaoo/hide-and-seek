#pragma once
#include <cstdint>
// cold_transient_v4 finite API interval: 0x1p-12f..128; strictzero/tinycoldTIME excluded.
// ThisAPI range is a validated research profile, not allphysicalclockreachability.


constexpr uint32_t tape_main_length=32768,tape_warp_length=256;
using TapeExp=float(*)(float);
struct TapeMath { TapeExp exp_fn=nullptr; };
struct TapeEnvelopeParameters { float threshold=.15000000596046448f,slope=.25f; };
struct TapeEnvelopeState { float energy=0.f,gain=1.f; };
struct TapeChannelState {
    float input_lowpass[8]{};
    float input_history[4]{}; // newest first
    float read_lowpass[2]{};
    float read_history[4]{}; // oldest first
    float resonant_memory=0.f,resonant_integrator=0.f;
    float output_previous=0.f,dc_memory=0.f;
    TapeEnvelopeState envelope{};
};
struct TapeState {
    float smoothed_instability=0.f,loop_phase=0.f;
    uint32_t write_index=0;
    float random_speed=0.f,random_phase=0.f;
    float random_target[2]{},random_previous[2]{};
    TapeChannelState channel[2]{};
};
struct TapeBuffers { float* main[2];float* warp[2]; };
struct TapeParameters {
    float time_interval=.5f,feedback_amount=0.f,instability=0.f,freeze=0.f,shared_factor=0.f;
    uint32_t spread=0;
    TapeEnvelopeParameters envelope[2]{};
};
struct TapeFrame {
    float output[2]{},envelope_gain[2]{};
    uint32_t ring_writes=0;
    float time_interval=0.f;
};

// Cleared research fixture, not a hardware reset/mode-transition emulation.
// The RNG seed and upstream short-ring index belong to the caller. In
// particular, two slots must receive the same shared RNG in their call order.
// Image mode initializer preserves modulation/random state and all buffers.
// It resets local loop/channel state and restores envelope preset parameters.
void tape_mode_initialize(TapeState&,TapeParameters&);
void tape_reset(TapeState&,const TapeBuffers&);
void tape_process(TapeState&,const TapeBuffers&,uint32_t& shared_seed,uint32_t short_index,
                  const float input[2],const TapeParameters&,TapeFrame&,const TapeMath& math={});
extern "C" {
uint32_t readable_tape_state_size();
uint32_t readable_tape_parameters_size();
uint32_t readable_tape_buffers_size();
uint32_t readable_tape_frame_size();
uint32_t readable_tape_channel_offset();
uint32_t readable_tape_channel_size();
int readable_tape_reset(TapeState*,const TapeBuffers*);
int readable_tape_mode_initialize(TapeState*,TapeParameters*);
int readable_tape_process(TapeState*,const TapeBuffers*,uint32_t* shared_seed,uint32_t short_index,
                          const float* input,const TapeParameters*,TapeFrame*,const TapeMath*);
int readable_tape_process_block(TapeState*,const TapeBuffers*,uint32_t* shared_seed,uint32_t first_short_index,
                                const float* interleaved_input,const TapeParameters* per_frame_parameters,
                                const TapeParameters* constant_parameters,float* interleaved_output,
                                uint32_t frames,const TapeMath*);
}
