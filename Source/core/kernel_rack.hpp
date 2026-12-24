#pragma once
#include "readable_audio_frame_orchestrator.hpp"
#include "readable_internal_control.hpp"
#include "shared_buffer_bank.hpp"
#include "readable_reverb.hpp"
#include "readable_swell.hpp"
#include "readable_pitch.hpp"
#include "readable_phaser.hpp"
#include "readable_spectral.hpp"
#include "readable_tape.hpp"
#include "readable_grain.hpp"
#include "readable_impulse.hpp"
#include "readable_resonator.hpp"
#include "readable_ensemble.hpp"
#include "readable_gen.hpp"
#include "readable_shared_analysis.hpp"

namespace lf_rack {
// Persistent objects are the same objects lent to the initializer dispatcher.
// Reverb modes0/1 share one state. No reset or original coldboot is inferred.
struct Slot {
    ReverbState reverb;SwellState swell;PitchKernelState pitch;
    PhaserState phaser;lostfound_spectral::State spectral;
    TapeState tape;GrainState grain;ImpulseState impulse;
    ResonatorState resonator;EnsembleState ensemble;lf_gen::State gen;
    ReverbParameters reverb_parameters;SwellParameters swell_parameters;
    PitchInternalParameters pitch_parameters;PhaserParameters phaser_parameters;
    TapeParameters tape_parameters;GrainParameters grain_parameters;
    ImpulseParameters impulse_parameters;ResonatorParameters resonator_parameters;
    EnsembleParameters ensemble_parameters;lf_gen::Params gen_parameters;
    lostfound_spectral::Parameters spectral_parameters;
    ImpulseAnalysis impulse_targets;ResonatorTargets resonator_targets;
};
struct State {
    Slot slot[2];
    lf_gen::Globals globals; // one seed,error latch,last tape-stop step
    ImpulseFrontendState capture; // exactly one persistent shared416-byte capture
    ImpulseFrontendFilter capture_filter;
    ReverbTables reverb_tables; // one shared original table bank
};
struct Storage {
    float* swell_rms[2][2]; // each256float
    float* impulse_rms[2][2]; // each2048float
    float* phaser[2][2]; // each64float
    float* capture_ring; // one4096float, shared by8/9 and analysis worker
    lostfound_spectral::Workspace* spectral_workspace; // one original shared3072-byte worker workspace
    const lostfound_spectral::Tables* spectral_tables;
};
using Unary=float(*)(float);
struct Math {Unary sqrt=nullptr,exp=nullptr,cosine=nullptr;lf_gen::Power power=nullptr;};
struct Context {
    State* state;
    lf_buffers::Bank* bank;
    const lf_control::Targets* control;
    lf_audio_frame::State* audio_frame;
    const float* committed_spread; // exactly2, live committed values, not targets
    Storage storage;
    Math math;
    int last_kernel_code;
    uint32_t last_mode,last_slot;
};
// Tape/Grain56B and I/R/SpectralDC16B aliases are reconciled by named fields.
// Tape and ImpulseDC are the authoritative entry views. InitializerDispatcher
// already propagates its writes between these same persistent views.
void synchronize_shared(State&,uint32_t slot,uint32_t source_mode) noexcept;
int leaf(const lf_audio_frame::Request*,lf_audio_frame::Result*,void* context);
void synchronize_common(Context&) noexcept;
int process(Context&,const int32_t input[2],const lf_audio_frame::Targets&,
            lf_audio_frame::Frame&,const lf_shared::Math& math={});
int spectral_worker(Context&,uint32_t slot,lostfound_spectral::Backend);
int analysis_worker(Context&,lf_analysis::State&,lf_analysis::Workspace&,
                    const float* window512,const lf_analysis::Controls&,
                    const lf_analysis::Tables&,lf_analysis::Fft512,void* fft_context,
                    lf_analysis::Unary log_fn=nullptr,lf_analysis::Unary exp_fn=nullptr,void* math_context=nullptr);
}
extern "C" {
uint32_t lf_kernel_rack_state_size();uint32_t lf_kernel_rack_slot_size();uint32_t lf_kernel_rack_context_size();uint32_t lf_kernel_rack_storage_size();
void* lf_kernel_rack_component(lf_rack::State*,uint32_t slot,uint32_t mode);
void* lf_kernel_rack_parameters(lf_rack::State*,uint32_t slot,uint32_t mode);
void* lf_kernel_rack_shared(lf_rack::State*,uint32_t object); // globals0,capture1,filter2,reverbTables3
int lf_kernel_rack_leaf(const lf_audio_frame::Request*,lf_audio_frame::Result*,void*);
int lf_kernel_rack_process(lf_rack::Context*,const int32_t*,const lf_audio_frame::Targets*,lf_audio_frame::Frame*,const lf_shared::Math*);
int lf_kernel_rack_spectral_worker(lf_rack::Context*,uint32_t slot,lostfound_spectral::Backend);
void lf_kernel_rack_synchronize_common(lf_rack::Context*);
}
