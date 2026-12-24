#include "readable_common_math.hpp"
#include "readable_eq.hpp"

namespace lostfound_eq {

Coefficients coefficients(float position, Order order, ExpFunction exp_function, void* context) {
    const float twice=position+position;
    const bool lower=position<=.5f;
    const float argument=lower ? twice*(-5.051457405090332f)
                               : (1.f-twice)*5.051457405090332f;
    const float exponential=exp_function ? exp_function(argument,context) : lostfound_common_math::default_audio_exp(argument);
    const float variable=exponential*49.73591613769531f;
    Coefficients c;
    float correction;
    if(lower) {
        c.feedback=variable;
        c.input_scale=1.f/(variable+1.f);
        c.lowpass_scale=.019709903746843338f;
        c.ratio=49.73591613769531f;
        correction=.21680894494056702f;
    } else {
        c.feedback=.31830987334251404f;
        c.input_scale=.7585470080375671f;
        c.lowpass_scale=1.f/(variable+1.f);
        c.ratio=variable;
        correction=c.lowpass_scale*11.f;
    }
    if(order==Order::Shared) {
        const float base=std::fma(c.feedback,.05f,1.f);
        c.normalization=base+correction;
    } else {
        const float feedback_correction=c.feedback*.05f;
        const float base=feedback_correction+correction;
        c.normalization=base+1.f;
    }
    return c;
}

Pair process_pair(State& s, const Coefficients& c, Pair wet, Pair dry,
                  Weights mix, Order order) {
    Pair fast;
    if(order==Order::Shared) {
        fast.left=c.feedback*s.left_fast;
        fast.right=c.feedback*s.right_fast;
        fast.left=std::fma(mix.wet,wet.left,fast.left);
        fast.right=std::fma(mix.wet,wet.right,fast.right);
        fast.left=std::fma(dry.left,mix.dry,fast.left);
        fast.right=std::fma(dry.right,mix.dry,fast.right);
    } else {
        fast.left=dry.left*mix.dry;
        fast.right=dry.right*mix.dry;
        fast.left=std::fma(mix.wet,wet.left,fast.left);
        fast.right=std::fma(mix.wet,wet.right,fast.right);
        fast.left=std::fma(s.left_fast,c.feedback,fast.left);
        fast.right=std::fma(s.right_fast,c.feedback,fast.right);
    }
    fast.left=fast.left*c.input_scale;
    fast.right=fast.right*c.input_scale;
    float low_left=std::fma(c.ratio,s.left_low,fast.left);
    float low_right=std::fma(s.right_low,c.ratio,fast.right);
    low_left=low_left*c.lowpass_scale;
    low_right=low_right*c.lowpass_scale;
    s={fast.left,low_left,fast.right,low_right};
    return {(fast.left-low_left)*c.normalization,(fast.right-low_right)*c.normalization};
}

void process_block(State& state, const Coefficients* c, const Weights* mix,
                   const float* wet, const float* dry, float* output,
                   std::size_t frames, Order order) {
    for(std::size_t i=0;i<frames;++i) {
        const Pair in_wet{wet[2*i],wet[2*i+1]};
        const Pair in_dry{dry[2*i],dry[2*i+1]};
        const Pair result=process_pair(state,c[i],in_wet,in_dry,mix[i],order);
        output[2*i]=result.left;output[2*i+1]=result.right;
    }
}

} // namespace lostfound_eq
