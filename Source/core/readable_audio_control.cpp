#include "readable_audio_control.hpp"
#include <cmath>
#include <cstring>
#include <limits>

namespace lostfound_audio_control {
namespace {
float normalized_step(float current, float target) noexcept {
    const float difference = target - current;
    return std::fmin(std::fma(difference, 0.003000000026077032f, current), 1.0f);
}
float wrap_once(float phase, float step) noexcept {
    float result = phase + step;
    if (result < 0.0f) result = result + 1.0f;
    if (result >= 1.0f) result = result - 1.0f;
    return result;
}
}

void zero(State& state) noexcept { std::memset(&state, 0, sizeof state); }

void step_normalized(State& state, const NormalizedTargets targets[2]) noexcept {
    for (unsigned i=0; i<2; ++i) {
        state.slot[i].time = normalized_step(state.slot[i].time, targets[i].time);
        state.slot[i].modify = normalized_step(state.slot[i].modify, targets[i].modify);
        state.slot[i].alt = normalized_step(state.slot[i].alt, targets[i].alt);
    }
}

float step_dispatch_time(SlotState& slot, float target_interval) noexcept {
    float stage_input = target_interval;
    for (float& stage : slot.time_stage) {
        const float difference = stage_input - stage;
        stage = std::fma(difference, 0.0010000000474974513f, stage);
        stage_input = stage;
    }
    slot.time_interval = stage_input;
    return stage_input;
}

void step_phase(State& state, const PhaseTargets& targets) noexcept {
    float rate[2];
    for (unsigned i=0; i<2; ++i) {
        const SlotState& s = state.slot[i];
        // Direction is sampled before any synchronization in this frame.
        const float directed = s.direction * targets.base_rate[i];
        const float mode_scaled = directed * s.mode_rate_factor;
        rate[i] = mode_scaled * s.hold_rate_factor;
    }
    if (targets.free_clock != 0) {
        for (unsigned i=0; i<2; ++i) {
            state.slot[i].direction = 1.0f;
            state.slot[i].applied_subdivision = 4.0f;
            state.slot[i].phase_step = rate[i] * 4.0f;
        }
    } else if (state.slot[0].phase_class != 2.0f || state.slot[1].phase_class != 2.0f) {
        for (unsigned i=0; i<2; ++i) {
            state.slot[i].direction = 1.0f;
            state.slot[i].applied_subdivision = targets.subdivision[i];
            state.slot[i].phase_step = rate[i] * targets.subdivision[i];
        }
    } else {
        SlotState& a = state.slot[0];
        SlotState& b = state.slot[1];
        const float difference = a.phase - b.phase;
        const bool unchanged = a.applied_subdivision == targets.subdivision[0]
            && a.applied_hold_factor == a.hold_rate_factor
            && b.applied_hold_factor == b.hold_rate_factor
            && b.applied_subdivision == targets.subdivision[1];
        if (unchanged) {
            a.phase_step = rate[0] * a.applied_subdivision;
            b.phase_step = rate[1] * b.applied_subdivision;
        } else {
            a.direction = difference < 0.0f ? 1.0f : -1.0f;
            b.direction = difference < 0.0f ? -1.0f : 1.0f;
            const bool crossed = (difference > 0.0f && state.previous_phase_difference < 0.0f)
                || (difference < 0.0f && state.previous_phase_difference > 0.0f);
            if (difference == 0.0f || crossed) {
                a.direction = b.direction = 1.0f;
                a.phase = b.phase;
                a.applied_subdivision = targets.subdivision[0];
                b.applied_subdivision = targets.subdivision[1];
                a.applied_hold_factor = a.hold_rate_factor;
                b.applied_hold_factor = b.hold_rate_factor;
            }
            a.phase_step = rate[0] * targets.subdivision[0];
            b.phase_step = rate[1] * targets.subdivision[1];
        }
        state.previous_phase_difference = difference;
    }
    state.slot[0].phase = wrap_once(state.slot[0].phase, state.slot[0].phase_step);
    state.frontend_ready = 0;
    state.slot[1].phase = wrap_once(state.slot[1].phase, state.slot[1].phase_step);
}

bool finish_mode_metadata(SlotState& slot, std::uint32_t mode,
                          std::uint8_t raw_hold, std::uint32_t active_voices,
                          float selected_slew, ModeEffects& effects) noexcept {
    if (mode > 12 || (mode == 10 && (active_voices < 2 || active_voices > 10))) return false;
    effects = {selected_slew, 0};
    slot.mode_rate_factor = 1.0f;
    slot.hold_rate_factor = 1.0f;
    switch (mode) {
    case 0: case 1: case 3: case 6: case 7:
        slot.phase_class = 1.0f;
        effects = {0.004999999888241291f, 1};
        break;
    case 2: case 8: case 9:
        slot.phase_class = 3.0f;
        break;
    case 4:
        slot.phase_class = 2.0f;
        slot.mode_rate_factor = 0.125f;
        slot.hold_rate_factor = 1.0f - static_cast<float>(raw_hold);
        break;
    case 5:
        slot.phase_class = 2.0f;
        slot.mode_rate_factor = 0.25f;
        slot.hold_rate_factor = 1.0f - static_cast<float>(raw_hold);
        break;
    case 10:
        slot.phase_class = 2.0f;
        slot.mode_rate_factor = 1.0f / static_cast<float>(active_voices);
        break;
    case 11:
        slot.phase_class = 2.0f;
        break;
    case 12:
        slot.phase_class = 0.0f;
        break;
    }
    return true;
}
static_assert(sizeof(SlotState)==64 && sizeof(State)==136);
static_assert(sizeof(NormalizedTargets)==12 && sizeof(PhaseTargets)==20 && sizeof(ModeEffects)==8);
}

using namespace lostfound_audio_control;
extern "C" {
std::size_t lf_audio_control_state_size(){ return sizeof(State); }
std::size_t lf_audio_control_slot_size(){ return sizeof(SlotState); }
std::size_t lf_audio_control_phase_targets_size(){ return sizeof(PhaseTargets); }
std::size_t lf_audio_control_slot_offset(std::uint32_t slot){ return slot<2 ? slot*sizeof(SlotState) : std::numeric_limits<std::size_t>::max(); }
int lf_audio_control_zero(State* s){ if(!s)return -1;zero(*s);return 0; }
int lf_audio_control_set_frontend_ready(State* s,std::uint32_t ready){ if(!s||ready>255)return -1;s->frontend_ready=ready;return 0; }
int lf_audio_control_step_normalized(State* s,const NormalizedTargets* t){ if(!s||!t)return -1;step_normalized(*s,t);return 0; }
int lf_audio_control_step_dispatch_time(State* s,std::uint32_t i,float t,float* out){ if(!s||i>1||!out)return -1;*out=step_dispatch_time(s->slot[i],t);return 0; }
int lf_audio_control_step_phase(State* s,const PhaseTargets* t){ if(!s||!t)return -1;step_phase(*s,*t);return 0; }
int lf_audio_control_finish_mode(State* s,std::uint32_t i,std::uint32_t m,std::uint32_t h,std::uint32_t n,float slew,ModeEffects* out){ if(!s||i>1||!out||h>255)return -1;return finish_mode_metadata(s->slot[i],m,static_cast<std::uint8_t>(h),n,slew,*out)?0:-2; }
}
