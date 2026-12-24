#pragma once
#include <cmath>
#include "readable_finite_tanh.hpp"

// Image-specific research state. These are DSP reference units, not volts.
struct GlueMagneticParameters {
    float Ms, pinning_k, feedback_q, inverse_a, one_minus_c, cN, q_cN;
    float dt, reference_rate, saturation_amount;
};
struct GlueMagneticState {
    float previous_H, previous_Hdot, magnetization;
};
using GlueTanh = double (*)(double);

inline float glue_rational(float x) {
    const float square = x*x;
    const float denominator = std::fma(square, 9.0f, 27.0f);
    return ((square+27.0f)*x)/denominator;
}

// A finite-input interpretation of the observed Langevin helper. The supplied
// tanh callback lets an instruction oracle use the same elementary function.
inline void glue_langevin(double x, double& L, double& derivative, GlueTanh tanh_fn) {
    if (std::fabs(x) <= 0.0001) {
        L = x*(1.0/3.0);
        derivative = 1.0/3.0;
    } else {
        const double inverse_x = 1.0/x;
        const double coth = 1.0/(tanh_fn ? tanh_fn(x) : lf_finite_tanh::default_value(x));
        L = coth-inverse_x;
        derivative = std::fma(-coth, coth, std::fma(inverse_x, inverse_x, 1.0));
    }
}

inline float glue_magnetic_slope_effective(float M, float effective_H, float Hdot,
                                           const GlueMagneticParameters& p, GlueTanh tanh_fn) {
    const double x = double(effective_H)*double(p.inverse_a);
    double L, Lprime;
    glue_langevin(x, L, Lprime, tanh_fn);
    const double Delta = std::fma(double(p.Ms), L, -double(M));
    // Original finite comparison assigns +1 at both positive and zero Hdot.
    const float delta = Hdot < 0.0f ? -1.0f : 1.0f;
    const int sign_Delta = (Delta > 0.0)-(Delta < 0.0);
    const double irreversible = sign_Delta == int(delta) ? double(p.one_minus_c)*Delta : 0.0;
    const float signed_pinning = (p.one_minus_c*p.pinning_k)*delta;
    const double pinning_denominator = std::fma(-Delta, double(p.feedback_q), double(signed_pinning));
    const double partial_slope = std::fma(double(p.cN), Lprime, irreversible/pinning_denominator);
    const double feedback_denominator = std::fma(-double(p.q_cN), Lprime, 1.0);
    // These two f64 -> f32 conversions precede the f32 multiply/divide in ROM.
    const float numerator = float(partial_slope)*Hdot;
    return numerator/float(feedback_denominator);
}

inline float glue_magnetic_slope(float M, float H, float Hdot,
                                 const GlueMagneticParameters& p, GlueTanh tanh_fn) {
    return glue_magnetic_slope_effective(M, std::fma(M,p.feedback_q,H), Hdot, p, tanh_fn);
}

inline float glue_magnetic_step(float effect_bus, GlueMagneticState& state,
                                const GlueMagneticParameters& p, GlueTanh tanh_fn=nullptr) {
    const float drive = std::fma(p.saturation_amount, 3.0f, 1.0f);
    const float current_H = effect_bus*drive;
    const float old_M = glue_rational(state.magnetization);
    const float current_Hdot = std::fma(current_H-state.previous_H,
                                      p.reference_rate*1.25f,
                                      -(state.previous_Hdot*0.25f));
    const float k1 = glue_magnetic_slope(old_M, state.previous_H, state.previous_Hdot, p, tanh_fn);
    const float midpoint_M = std::fma(k1, p.dt*0.5f, old_M);
    const float midpoint_Hdot = (state.previous_Hdot+current_Hdot)*0.5f;
    // ROM first rounds Mmid*q then fuses .5*(Hcur+Hprev) into that product.
    // Algebraically equivalent fma(Mmid,q,Hmid) can round differently.
    const float midpoint_effective_H = std::fma(current_H+state.previous_H,0.5f,midpoint_M*p.feedback_q);
    const float k2 = glue_magnetic_slope_effective(midpoint_M, midpoint_effective_H, midpoint_Hdot, p, tanh_fn);
    const float current_M = std::fma(k2, p.dt, old_M);
    state = {current_H, current_Hdot, current_M};
    return current_M;
}
