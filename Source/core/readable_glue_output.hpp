#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

// Image-domain, post-routing and post-Glue values. All controls here are the
// already-smoothed audio-rate quantities; they are not external MIDI CCs.
struct GlueOutputControls { float dry_mix, effect_gate, wet_mix, master_wet; };
struct GlueOutputTargets { float dry_mix, effect_gate_selector, wet_mix, master_wet; };
struct GlueOutputLimiterParameters { float threshold=.25f, slope=.02500000037252903f; };
struct GlueOutputLimiterState { float mean_square=0.f, gain=1.f; };
struct GlueOutputResult { float mixed[2], limited[2]; int32_t pcm[2]; };

inline float output_clamp_unit(float x) {
    return x<=0.f ? 0.f : x>=1.f ? 1.f : x;
}

// Samples in the contract are finite. NaN behavior of the actual fixed-point
// instruction needs a separate FPU contract; returning0 here is deterministic.
inline int32_t output_s32_fixed31(float x) {
    if (std::isnan(x)) return 0;
    if (x>=1.f) return std::numeric_limits<int32_t>::max();
    if (x<=-1.f) return std::numeric_limits<int32_t>::min();
    return int32_t(double(x)*2147483648.0); // finite, in-range truncation toward0
}

inline float output_input_precondition(int32_t pcm) {
    const float x=float(pcm)*0x1p-31f;
    const float square=x*x;
    const float denominator=std::fma(square,9.f,27.f);
    return ((square+27.f)*x)/denominator;
}

inline void output_smooth_controls(GlueOutputControls& s,const GlueOutputTargets& target) {
    s.dry_mix=std::fma(target.dry_mix-s.dry_mix,.003000000026077032f,s.dry_mix);
    s.wet_mix=std::fma(target.wet_mix-s.wet_mix,.003000000026077032f,s.wet_mix);
    s.master_wet=std::fma(target.master_wet-s.master_wet,.003000000026077032f,s.master_wet);
    // Selector equality is exact in ROM. The source of this selector belongs
    // to the upstream route/engage/control layer and is intentionally explicit.
    const float increment=target.effect_gate_selector==1.f ? .0005000000237487257f : -.0010000000474974513f;
    s.effect_gate=output_clamp_unit(s.effect_gate+increment);
}

inline float output_limit(float x,const GlueOutputLimiterParameters& p,GlueOutputLimiterState& s) {
    // Two distinct FMAs, not fma(x*x-E,.001,E) with a rounded x*x.
    const float energy_delta=std::fma(x,x,-s.mean_square);
    s.mean_square=std::fma(energy_delta,.0010000000474974513f,s.mean_square);
    const float rms=std::sqrt(s.mean_square);
    const float target=rms>p.threshold ? std::fma(rms-p.threshold,p.slope,p.threshold)/rms : 1.f;
    const float alpha=s.gain>target ? .004999999888241291f : .0010000000474974513f;
    s.gain=std::fma(target-s.gain,alpha,s.gain);
    return x*s.gain;
}

inline GlueOutputResult output_process_pair(const float dry[2],const float glue_bus[2],
                                           const GlueOutputControls& control,
                                           const GlueOutputLimiterParameters parameters[2],
                                           GlueOutputLimiterState state[2]) {
    const float dry_gain=control.dry_mix*control.effect_gate;
    const float wet_gain=control.wet_mix*control.master_wet;
    GlueOutputResult result{};
    for(int channel=0;channel<2;++channel) {
        const float dry_part=dry[channel]*dry_gain;
        result.mixed[channel]=std::fma(wet_gain,glue_bus[channel],dry_part)*1.2000000476837158f;
        result.limited[channel]=output_limit(result.mixed[channel],parameters[channel],state[channel]);
        result.pcm[channel]=output_s32_fixed31(result.limited[channel]);
    }
    return result;
}
