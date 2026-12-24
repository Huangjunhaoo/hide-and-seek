#pragma once
#include <cstddef>
#include <cstdint>

namespace lostfound_audio_control {

// Owned consumer values only. Targets, leaf DSP, routing, mode initialization,
// input/amount/Hold fades, write index, and clock acquisition belong to callers.
struct SlotState {
    float time;
    float modify;
    float alt;
    float time_stage[4];
    float time_interval;
    float phase;
    float direction;
    float applied_subdivision;
    float applied_hold_factor;
    float phase_step;
    float phase_class;
    float mode_rate_factor;
    float hold_rate_factor;
};

struct State {
    SlotState slot[2];
    float previous_phase_difference;
    std::uint32_t frontend_ready; // byte-valued shared caller mirror, cleared by phase step
};

struct NormalizedTargets { float time, modify, alt; };
struct PhaseTargets {
    float base_rate[2];
    float subdivision[2];
    std::uint32_t free_clock;
};
struct ModeEffects {
    float selected_slew;
    std::uint32_t selected_slew_written;
};

// Convenience zeroing, not a claim about firmware boot or mode-init values.
void zero(State& state) noexcept;
void step_normalized(State& state, const NormalizedTargets targets[2]) noexcept;
float step_dispatch_time(SlotState& slot, float target_interval) noexcept;
void step_phase(State& state, const PhaseTargets& targets) noexcept;

// Called after the selected leaf. selected_slew is the value left by the leaf.
// raw_hold is the original byte, rather than the smoothed Hold consumer.
// active_voices is needed only for mode 10; this API accepts its measured 2..10
// voice domain. This API check does not claim the original rejects other words.
bool finish_mode_metadata(SlotState& slot, std::uint32_t mode,
                          std::uint8_t raw_hold, std::uint32_t active_voices,
                          float selected_slew, ModeEffects& effects) noexcept;
}

extern "C" {
std::size_t lf_audio_control_state_size();
std::size_t lf_audio_control_slot_size();
std::size_t lf_audio_control_phase_targets_size();
std::size_t lf_audio_control_slot_offset(std::uint32_t slot);
int lf_audio_control_zero(lostfound_audio_control::State*);
int lf_audio_control_set_frontend_ready(lostfound_audio_control::State*, std::uint32_t ready_byte);
int lf_audio_control_step_normalized(lostfound_audio_control::State*, const lostfound_audio_control::NormalizedTargets*);
int lf_audio_control_step_dispatch_time(lostfound_audio_control::State*, std::uint32_t slot, float target_interval, float* result);
int lf_audio_control_step_phase(lostfound_audio_control::State*, const lostfound_audio_control::PhaseTargets*);
int lf_audio_control_finish_mode(lostfound_audio_control::State*, std::uint32_t slot, std::uint32_t mode, std::uint32_t raw_hold, std::uint32_t active_voices, float selected_slew, lostfound_audio_control::ModeEffects*);
}
