#pragma once
#include "readable_gen.hpp"
#include <cmath>
namespace lf_gen::control_rates_v2 {
// Finite caller profile, not all physical clocks/states. Keep actual sign/zero
// independent from the positive tape-stop product. Motion diagnostics may be
// Inf in original continuations; this parameter helper does not scan State.
inline constexpr float base_min=0x1p-31f,base_max=.01f;
inline constexpr float actual_abs_max=.32f,mode_max=4.f,shared_max=8.f;
inline constexpr float stop_min=1e-12f,stop_max=.32f;
inline float stop_step(const Params& p) noexcept {
    return (p.base_phase_rate*p.mode_rate_factor)*p.shared_rate_factor;
}
inline bool parameters_valid(const Params& p) noexcept {
    const float step=stop_step(p);
    return p.modify>=0.f&&p.modify<=1.f&&p.alt>=0.f&&p.alt<=1.f
        &&p.spread>=0.f&&p.spread<=1.f&&p.hold<=1
        &&std::isfinite(p.actual_phase_rate)&&std::fabs(p.actual_phase_rate)<=actual_abs_max
        &&p.base_phase_rate>=base_min&&p.base_phase_rate<=base_max
        &&p.mode_rate_factor>0.f&&p.mode_rate_factor<=mode_max
        &&p.shared_rate_factor>0.f&&p.shared_rate_factor<=shared_max
        &&std::isfinite(step)&&step>=stop_min&&step<=stop_max;
}
inline bool accepts(const Params& p,float left,float right) noexcept {
    // Inputs are caller-scaled audio, not normalized control amounts. The
    // original leaf writes finite input to its ring without an abs<=1 test.
    // Serial upstream effects can legitimately exceed unity. Parameter/rate
    // limits are unchanged; arbitrary huge/poison histories are not promised.
    return parameters_valid(p)&&std::isfinite(left)&&std::isfinite(right);
}
}
