#pragma once
#include <cstdint>
// cold_time_v3 finite API interval: 0..128 for original smallTIMEbranch; prepared bounded states.
// ThisAPI range is a validated research profile, not allphysicalclockreachability.

constexpr uint32_t reverb_ring_length=32768,reverb_stage_count=12;
using ReverbSqrt=float(*)(float);
struct ReverbMath {ReverbSqrt sqrt_fn=nullptr;};
struct ReverbEnvelopeParameters {float threshold=.15000000596046448f,slope=.25f;};
struct ReverbEnvelopeState {float energy=0.f,gain=1.f;};
struct ReverbChannelParameters {ReverbEnvelopeParameters feedback,output;};
struct ReverbChannelState {
    float input_history[4]{},output_history[4]{};
    float pending_output=0.f,feedback_carry=0.f;
    ReverbEnvelopeState feedback_envelope{},output_envelope{};
};
struct ReverbState {
    float previous_delay_scale=0.f,scale_transition_fade=0.f,modulation_fade=0.f,spread_morph=0.f,write_phase=0.f;
    uint32_t write_index=0;
    float oscillator[12]{};
    ReverbChannelState channel[2]{};
};
struct ReverbTables {float length_left[12],length_right[12],reciprocal_left[12];};
struct ReverbBuffers {float* channel[2];};
struct ReverbParameters {
    float time_interval=.5f,decay=0.f,diffusion=0.f,freeze=0.f,shared_factor=0.f;
    uint32_t spread=0,variant=0; // variant0 final serial stage; variant1 stage-tap sum
    ReverbChannelParameters channel[2]{};
};
struct ReverbFrame {
    float output[2]{},feedback=0.f,write_step=0.f,delay_scale=0.f;
    uint32_t ring_writes=0;
    float output_gain[2]{};
};
// Explicit numeric fixed-image tables, independent of image loading.
void reverb_default_tables(ReverbTables&);
// Clears the caller's rings/state. This is a research fixture, not coldboot.
void reverb_reset(ReverbState&,const ReverbBuffers&);
// Image initializer subset: preserve scale transaction/modulation fades and
// oscillator phases/rings, reset channel/history/traversal/spread morph, and
// restore envelope presets plus shared immutable stage tables.
void reverb_mode_initialize(ReverbState&,ReverbParameters&,ReverbTables&);
void reverb_process(ReverbState&,const ReverbBuffers&,const ReverbTables&,const float input[2],
                    const ReverbParameters&,ReverbFrame&,const ReverbMath& math={});
extern "C" {
uint32_t readable_reverb_state_size();
uint32_t readable_reverb_tables_size();
uint32_t readable_reverb_parameters_size();
uint32_t readable_reverb_buffers_size();
uint32_t readable_reverb_frame_size();
uint32_t readable_reverb_channel_offset();
uint32_t readable_reverb_channel_size();
int readable_reverb_default_tables(ReverbTables*);
int readable_reverb_reset(ReverbState*,const ReverbBuffers*);
int readable_reverb_mode_initialize(ReverbState*,ReverbParameters*,ReverbTables*);
int readable_reverb_process(ReverbState*,const ReverbBuffers*,const ReverbTables*,const float*,const ReverbParameters*,ReverbFrame*,const ReverbMath*);
int readable_reverb_process_block(ReverbState*,const ReverbBuffers*,const ReverbTables*,const float* input,
                                  const ReverbParameters* per_frame_parameters,const ReverbParameters* constant_parameters,
                                  float* output,uint32_t frames,const ReverbMath*);
}
