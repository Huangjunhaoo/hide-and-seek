#pragma once
#include <cstdint>
// cold_transient_v2 finite TIME domain: 2^-12..128; zero/tiny unsupported.
// Caller owns clock and shared pow error latch; not physical timing acceptance.
constexpr uint32_t grain_ring_length=65536;
using GrainPow=float(*)(float,float,int*);
using GrainSqrt=float(*)(float);
struct GrainMath {GrainPow pow_fn=nullptr;GrainSqrt sqrt_fn=nullptr;};
struct GrainGlobals {uint32_t random_seed=1;int32_t math_error=0;};
struct GrainEnvelopeParameters {float threshold=.15000000596046448f,slope=.25f;};
struct GrainEnvelopeState {float energy=0.f,gain=1.f;};
struct GrainChannelState {float input_history[4]{};GrainEnvelopeState envelope{};};
struct GrainState {
    float capture_phase=0.f;uint32_t write_index=0;float cycle_phase=0.f;
    uint32_t previous_table_index=0,current_table_index=0;
    float head[4]{},random_table[8]{};
    GrainChannelState channel[2]{};
};
struct GrainBuffers {int16_t* channel[2];};
struct GrainParameters {
    float time_interval=.5f,capture_clock=1.f,feedback_amount=0.f,shape=0.f,freeze=0.f,shared_factor=0.f;
    float spread=0.f; // internal amount; int(2*spread) selects right head pair
    GrainEnvelopeParameters envelope[2]{};
};
struct GrainFrame {
    float output[2]{},feedback=0.f,blend=0.f;
    uint32_t capture_writes=0,cycle_wrapped=0;
    int32_t math_status=0;
    float effective_clock=1.f;
};
// State/buffers and global seed/error are caller-owned; no private RNG/index.
// Reset clears the local fixture/rings, never the caller's shared globals.
void grain_reset(GrainState&,const GrainBuffers&);
// Actual mode initializer preserves heads,tableindices,randomtable,rings and
// globals. Only capture/cycle traversal,inputhistory,envelopes/presets reset.
void grain_mode_initialize(GrainState&,GrainParameters&);
void grain_process(GrainState&,const GrainBuffers&,GrainGlobals&,const float input[2],
                   const GrainParameters&,GrainFrame&,const GrainMath& math={});
extern "C" {
uint32_t readable_grain_state_size();
uint32_t readable_grain_parameters_size();
uint32_t readable_grain_buffers_size();
uint32_t readable_grain_globals_size();
uint32_t readable_grain_frame_size();
uint32_t readable_grain_channel_offset();
uint32_t readable_grain_channel_size();
int readable_grain_reset(GrainState*,const GrainBuffers*);
int readable_grain_mode_initialize(GrainState*,GrainParameters*);
int readable_grain_process(GrainState*,const GrainBuffers*,GrainGlobals*,const float*,const GrainParameters*,GrainFrame*,const GrainMath*);
int readable_grain_process_block(GrainState*,const GrainBuffers*,GrainGlobals*,const float* input,
                                 const GrainParameters* per_frame_parameters,const GrainParameters* constant_parameters,
                                 float* output,uint32_t frames,const GrainMath*);
}
