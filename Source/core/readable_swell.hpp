#pragma once
#include <cstdint>
constexpr uint32_t swell_main_length=32768,swell_pitch_length=8192,swell_rms_length=256;
struct SwellRmsState {float sum=0.f,rms=0.f;uint32_t index=0;};
struct SwellChannelState {
 SwellRmsState detector{};
 float envelope=0.f,reported_envelope=0.f;
 uint32_t armed=0;
 float first_carry=0.f,second_carry=0.f,dc_previous_input=0.f,dc_output=0.f,pitch_feedback=0.f;
};
struct SwellState {
 float oscillator[2]{0.f,1.f},pitch_phase=0.f,pitch_path_fade=0.f,held_pitch_selection=0.f;
 SwellChannelState channel[2]{};
};
struct SwellBuffers {float* main[2];float* pitch[2];float* rms[2];};
struct SwellParameters {
 float feedback=0.f,attack_control=0.f,pitch_amount=0.f,freeze=0.f,clock_rate=.0001f,feedback_transition=0.f;
 uint32_t spread=0,hold=0,write_index=0;
};
struct SwellFrame {float output[2]{},feedback=0.f,clock_report=0.f;};
// ABI calls accept normalized finite input[-1,1], amounts0..1, rate0..1,
// spread/hold0..1 and bounded initialized state. Buffer storage must be finite,
// separately allocated and non-overlapping; it is not rescanned per sample.
// Independent research state/buffers. The wrapper supplies an advancing shared
// write_index and already mapped/smoothed controls; these are not MIDI/seconds.
// Mode initialize resets detector histories/state, envelopes, chorus oscillator,
// pitch phase and carries/DC; it retains armed flags, path fade and held pitch
// selection, and does not clear main/pitch rings. reset clears everything.
void swell_reset(SwellState&,const SwellBuffers&);
void swell_mode_initialize(SwellState&,const SwellBuffers&);
void swell_process(SwellState&,const SwellBuffers&,const float input[2],const SwellParameters&,SwellFrame&);
extern "C" {
uint32_t readable_swell_state_size();uint32_t readable_swell_channel_size();uint32_t readable_swell_parameters_size();uint32_t readable_swell_buffers_size();uint32_t readable_swell_frame_size();
int readable_swell_reset(SwellState*,const SwellBuffers*);
int readable_swell_mode_initialize(SwellState*,const SwellBuffers*);
int readable_swell_process(SwellState*,const SwellBuffers*,const float*,const SwellParameters*,SwellFrame*);
int readable_swell_process_block(SwellState*,const SwellBuffers*,const float*,const SwellParameters* varying,const SwellParameters* constant,float*,uint32_t);
}
