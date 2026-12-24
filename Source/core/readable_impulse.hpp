#pragma once
#include <cstdint>
constexpr uint32_t impulse_delay_length=32768,impulse_rms_length=2048,impulse_diffusion_length=1024;
struct ImpulseRms {float sum=0.f,rms=0.f;uint32_t index=0,length=2048;float inverse_length=1.f/2048.f,average=0.f,falling=0.f;};
struct ImpulseLimiter {float threshold=.95f,unused=1.f,gain=1.f,slope=1.f,energy=0.f;};
struct ImpulseGlide {float current=0.f,target=0.f,step=0.f,previous_target=0.f;};
struct ImpulseVoice {
 float excitation_ramp[2]{},input_fade=0.f;
 ImpulseGlide delay;
 float observed_target=0.f,observed_delay=0.f,feedback_sample[2]{};
 float mode_filter[2][2]{},nonlinear_history[2][3]{};
 ImpulseLimiter limiter[2];
};
struct ImpulseState {ImpulseRms detector[2];ImpulseVoice voice[4];float diffusion_motion[2]{},output_dc[2][2]{},selected_ar=0.f;};
// Q31 samples are split into lower and upper 16-bit planes in each delay buffer.
struct ImpulseBuffers {int16_t* delay[2];float* rms[2];float* diffusion[2];};
// Produced by the separate shared analysis worker. Holdconsumer==0 clears activity.
struct ImpulseAnalysis {float activity[4]{},target_delay[4]{};};
struct ImpulseParameters {
 float texture=0.f,attack_release_amount=0.f,portamento_amount=0.f;
 float inverse_attack_release=0.f,inverse_portamento=0.f,common_slew=0.f;
 float freeze_mix=0.f,analysis_enable=0.f,input_level=0.f;
 uint32_t spread=0;
};
struct ImpulseFrame {float output[2]{},rms[2]{},selected_ar=0.f,portamento_factor=0.f;uint32_t activity_cleared=0,reserved=0;};
using ImpulseSqrt=float(*)(float);
struct ImpulseMath {ImpulseSqrt sqrt_fn=nullptr;};
// Explicit shared frontend. It writes analysis input history, not pitch/activity targets.
struct ImpulseFrontendState {
 float lowpass=0.f,resample_phase=0.f,input_history[4]{};
 float observed_stage[32]{},memory1[32]{},memory2[32]{};
 uint32_t write_index=0,ready=0;
};
struct ImpulseFrontendFilter {uint32_t stages=0;float gain[32]{},feedback1[32]{},feedback2[32]{};};
void impulse_reset(ImpulseState&,const ImpulseBuffers&);
void impulse_mode8_initialize_owned(ImpulseState&,const ImpulseBuffers&);
void impulse_process(ImpulseState&,const ImpulseBuffers&,ImpulseAnalysis&,uint32_t write_index,const float input[2],const ImpulseParameters&,ImpulseFrame&,const ImpulseMath& math={});
uint32_t impulse_frontend_process(ImpulseFrontendState&,const ImpulseFrontendFilter&,float* analysis_ring,float input_left);
extern "C" {
uint32_t readable_impulse_state_size();uint32_t readable_impulse_voice_size();uint32_t readable_impulse_parameters_size();uint32_t readable_impulse_buffers_size();uint32_t readable_impulse_frame_size();uint32_t readable_impulse_analysis_size();uint32_t readable_impulse_frontend_state_size();uint32_t readable_impulse_frontend_filter_size();
int readable_impulse_reset(ImpulseState*,const ImpulseBuffers*);
int readable_impulse_mode8_initialize_owned(ImpulseState*,const ImpulseBuffers*);
int readable_impulse_process(ImpulseState*,const ImpulseBuffers*,ImpulseAnalysis*,uint32_t,const float*,const ImpulseParameters*,ImpulseFrame*,const ImpulseMath*);
int readable_impulse_process_block(ImpulseState*,const ImpulseBuffers*,ImpulseAnalysis*,uint32_t,const float*,const ImpulseParameters*,const ImpulseParameters*,float*,uint32_t,const ImpulseMath*);
int readable_impulse_frontend_process(ImpulseFrontendState*,const ImpulseFrontendFilter*,float*,float,uint32_t*);
}
