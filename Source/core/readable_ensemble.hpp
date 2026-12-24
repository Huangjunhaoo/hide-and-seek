#pragma once
#include <cstdint>
constexpr uint32_t ensemble_ring_length=32768,ensemble_history_voices=16;
using EnsembleSqrt=float(*)(float);
struct EnsembleMath {EnsembleSqrt sqrt_fn=nullptr;};
struct EnsembleState {
    float random_motion_mix=0.f,depth=0.f,random_phase=0.f,transition_fade=0.f;
    uint32_t active_voices=0;
    float target[16]{},previous_target[16]{},previous_phase[16]{};
};
struct EnsembleBuffers {float* channel[2];};
struct EnsembleParameters {
    float depth_amount=0.f,voice_amount=0.f,periodic_phase=0.f,phase_step=0.f;
    uint32_t spread=0,hold_flag=0;
};
struct EnsembleFrame {
    float output[2]{},depth_samples=0.f,voice_count[2]{};
    uint32_t active_voices=0,seed_advances=0;
    float reciprocal_voices=0.f;
};
// Callerowns global advancingwriteindex, externalphase/rate and shared RNG.
void ensemble_reset(EnsembleState&,const EnsembleBuffers&);
// Originalmode4 clears thiskernel's related state despite being named3A.
// Previous_phase/rings/seed survive; caller supplies common freezeconsumer.
void ensemble_mode4_initialize_owned(EnsembleState&,float common_freeze);
// Originalmode10 (6A) callsC3FC andresets Phaser-domain state, not Ensemble.
// This owned-state function intentionally preserves every Ensemble field.
void ensemble_mode10_initialize_owned(EnsembleState&);
void ensemble_process(EnsembleState&,const EnsembleBuffers&,uint32_t& shared_seed,uint32_t write_index,
                      const float input[2],const EnsembleParameters&,EnsembleFrame&,const EnsembleMath& math={});
extern "C" {
uint32_t readable_ensemble_state_size();
uint32_t readable_ensemble_parameters_size();
uint32_t readable_ensemble_buffers_size();
uint32_t readable_ensemble_frame_size();
int readable_ensemble_reset(EnsembleState*,const EnsembleBuffers*);
int readable_ensemble_mode4_initialize_owned(EnsembleState*,float common_freeze);
int readable_ensemble_mode10_initialize_owned(EnsembleState*);
int readable_ensemble_process(EnsembleState*,const EnsembleBuffers*,uint32_t* shared_seed,uint32_t write_index,
                              const float*,const EnsembleParameters*,EnsembleFrame*,const EnsembleMath*);
int readable_ensemble_process_block(EnsembleState*,const EnsembleBuffers*,uint32_t* shared_seed,uint32_t first_write_index,
                                    const float* input,const EnsembleParameters* per_frame_parameters,
                                    const EnsembleParameters* constant_parameters,float* output,uint32_t frames,const EnsembleMath*);
}
