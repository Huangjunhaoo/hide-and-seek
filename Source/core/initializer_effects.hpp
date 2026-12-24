#pragma once
#include <cstddef>
#include <cstdint>
#include "readable_gen.hpp"
#include "readable_audio_control.hpp"

namespace lf_initializer {
// Stage A effect helpers only. This is not the complete initializer dispatcher.
// Every leaf state must persist while inactive; mode5 recall mutates Gen state.
void mode5_gen_effects(lf_gen::State& gen, float current_modify) noexcept;
// Original modes4/5/10/11 copy the OTHER slot's CURRENT phase, then snapshot
// the selected slot's caller target subdivision. Left/right callback ordering
// is supplied by ModeTransitionClear; do not snapshot both phases beforehand.
void phase_recall(lostfound_audio_control::State& audio, std::uint32_t slot,
                  float target_subdivision) noexcept;
void mode5_effects(lf_gen::State& gen, lostfound_audio_control::State& audio,
                   std::uint32_t slot, float target_subdivision) noexcept;
}
extern "C" {
unsigned lf_initializer_gen_state_bytes();
unsigned lf_initializer_audio_state_bytes();
// Return0 success,-1 invalid/overlapping objects/slot. Only raw data moves and
// exact reset constants: no wider finite-DSP-state or audio-acceptance claim.
int lf_initializer_mode5_effects(lf_gen::State*,lostfound_audio_control::State*,
                                std::uint32_t slot,float target_subdivision);
}
