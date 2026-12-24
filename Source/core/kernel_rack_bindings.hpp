#pragma once
#include "kernel_rack.hpp"
namespace lf_rack {
// Header-independent seam: no InitializerDispatcher header is included here.
// Caller adds its two LegacyAux pointers when building the initializer Bindings.
struct InitializerSlotObjects {
    ReverbState* reverb;ReverbParameters* reverb_parameters;
    SwellState* swell;PitchKernelState* pitch;EnsembleState* ensemble;
    PhaserState* phaser;PhaserParameters* phaser_parameters;
    lostfound_spectral::State* spectral;
    TapeState* tape;TapeParameters* tape_parameters;
    GrainState* grain;GrainParameters* grain_parameters;
    ImpulseState* impulse;ResonatorState* resonator;
    ResonatorTargets* resonator_targets;ResonatorParameters* resonator_parameters;
    lf_gen::State* gen;
};
struct InitializerObjects {
    InitializerSlotObjects slot[2];
    lostfound_audio_control::State* audio;
    ReverbTables* reverb_tables;
};
bool initializer_objects(Context&,InitializerObjects&) noexcept;
// No allocation, main/short view change, init algorithm or preset fabrication.
// Call after the caller's successful synchronous initializer callback. The
// initializer is responsible for its exact cross-domain writes and live inputs.
int after_initializer(Context&,uint32_t slot,uint32_t mode) noexcept;
}
extern "C" {
uint32_t lf_kernel_rack_initializer_objects_size();
int lf_kernel_rack_initializer_objects(lf_rack::Context*,lf_rack::InitializerObjects*);
int lf_kernel_rack_after_initializer(lf_rack::Context*,uint32_t slot,uint32_t mode);
}
