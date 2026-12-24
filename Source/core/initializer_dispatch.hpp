#pragma once
#include "initializer_effects.hpp"
#include "readable_reverb.hpp"
#include "readable_swell.hpp"
#include "readable_pitch.hpp"
#include "readable_ensemble.hpp"
#include "readable_phaser.hpp"
#include "readable_spectral.hpp"
#include "readable_tape.hpp"
#include "readable_grain.hpp"
#include "readable_impulse.hpp"
#include "readable_resonator.hpp"

namespace lf_initializer {
// Explicit caller storage for original initializer writes outside current leaf
// owned subsets. These bytes are retained until their consumers are resolved.
struct LegacyAux {
    float resonator_delay[12];
    float resonator_filter_padding[2][12][28];
    float old_gen_first[2],old_gen_second[2];
    std::uint32_t old_gen_word;
    float reverb_envelope_ratio[2][2]; // channel,feedback/output; original+4
    float tape_grain_envelope_ratio[2]; // channel; original+4, implicit4 inleaf
};
struct SlotBindings {
    ReverbState* reverb;ReverbParameters* reverb_parameters;
    SwellState* swell;PitchKernelState* pitch;EnsembleState* ensemble;
    PhaserState* phaser;PhaserParameters* phaser_parameters;
    lostfound_spectral::State* spectral;
    TapeState* tape;TapeParameters* tape_parameters;
    GrainState* grain;GrainParameters* grain_parameters;
    ImpulseState* impulse;ResonatorState* resonator;
    ResonatorTargets* resonator_targets;ResonatorParameters* resonator_parameters;
    lf_gen::State* gen;LegacyAux* legacy;
};
// No state/buffer allocation or private audio state. All typed objects must be
// persistent caller objects. Shared original words are separate typed views;
// this component propagates exactly the initializer writes between those views.
// A complete runtime rack must also propagate audio writes outside initialization.
struct Bindings {
    SlotBindings slot[2];
    lostfound_audio_control::State* audio;
    ReverbTables* reverb_tables; // one original shared immutable-table bank
};
struct FixedStorage {
    float* swell_rms[2][2];   // each256floats; total4096bytes
    float* impulse_rms[2][2]; // each2048floats; total32768bytes
    float* phaser[2][2];      // each64floats; total1024bytes
};
struct Inputs {float subdivision[2];float hold_consumer[2];float actual_spread[2];};
// ModeTransitionClear supplies the synchronous call order. These helpers do not
// commit mode requests, advance fades, clear main/short rings or execute audio.
// Mode12 is the original default no-op. FixedRMS replaces free/calloc semantic
// storage only, not pointers/heap/allocator RAM. Original heap profile excluded.
bool initialize(const Bindings&,const FixedStorage&,const Inputs&,
                std::uint32_t slot,std::uint32_t mode) noexcept;
bool valid_bindings(const Bindings&,const FixedStorage&,const Inputs&) noexcept;
}
extern "C" {
unsigned lf_initializer_bindings_bytes();unsigned lf_initializer_slot_bindings_bytes();
unsigned lf_initializer_fixed_storage_bytes();unsigned lf_initializer_legacy_bytes();
int lf_initializer_dispatch(const lf_initializer::Bindings*,const lf_initializer::FixedStorage*,
    const lf_initializer::Inputs*,std::uint32_t slot,std::uint32_t mode);
}
