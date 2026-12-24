#include "startup_numerics.hpp"
#include "readable_gen_motion.hpp"
#include <cmath>
#include <climits>
#include <cstddef>
#include <limits>
namespace lf_gen {
static_assert(sizeof(Motion)==56);
static_assert(offsetof(Motion,frame_index)==40&&offsetof(Motion,previous_sign)==52);
static std::int32_t trunc_i32(float value) noexcept {
    if(std::isnan(value))return 0;
    if(value>=2147483648.f)return INT32_MAX;
    if(value< -2147483648.f)return INT32_MIN;
    return static_cast<std::int32_t>(value);
}
static void step(Motion& state,std::uint32_t& seed,float frequency,float rate,
                 bool left,Cosine cosine) noexcept {
    if(frequency!=state.frequency){
        state.frequency=frequency;
        state.minimum_segment_frames=trunc_i32(.2f/rate);
    }
    if(state.frame_index==0||state.frame_index>=trunc_i32(state.segment_frames)){
        const std::uint32_t duration_random=(seed*16807u)&0x7fffffffu;
        seed*=0x10d63af1u;
        const std::uint32_t target_random=seed&0x7fffffffu;
        state.current_rate=state.target_rate;
        // Original left converts fixed-point before multiplying; right
        // first folds 2^-31 into the 31250 constant. Keep both roundings.
        float duration_scale=left?31250.f/state.frequency:0x1.e848p-17f/state.frequency;
        float duration_value=static_cast<float>(duration_random);
        if(left)duration_value=static_cast<float>(static_cast<double>(duration_random)/2147483648.0);
        state.frame_index=0;
        state.segment_frames=std::fmax(static_cast<float>(state.minimum_segment_frames),
                                     std::floor(duration_value*duration_scale));
        const float next=std::fma(static_cast<float>(target_random),0x1.ccccccp-32f,.1f);
        state.target_rate=next;
        state.rate_step=(next-state.current_rate)/state.segment_frames;
    }
    const float phase=state.phase;
    const float output=(cosine?cosine(phase):lf_startup::default_audio_cosine(phase))*state.amplitude;
    state.amplitude=std::fma(state.amplitude_target-state.amplitude,state.amplitude_smoothing,state.amplitude);
    const float previous_rate=state.current_rate;
    state.current_rate=previous_rate+state.rate_step;
    float next_phase=std::fma(previous_rate*state.frequency,0x1.a5a84ep-13f,phase);
    if(next_phase>=0x1.921fb6p+2f)next_phase-=0x1.921fb6p+2f;
    state.phase=next_phase;
    if(output>0.f||output<0.f){
        const std::int32_t sign=output>0.f?1:-1;
        if(state.previous_sign!=sign){
            seed*=16807u;state.previous_sign=sign;
            state.amplitude_target=std::fma(static_cast<float>(seed&0x7fffffffu),0x1.8p-32f,.25f);
        }
    }
    state.output=output;
    state.frame_index=static_cast<std::int32_t>(static_cast<std::uint32_t>(state.frame_index)+1u);
}
void motion_step(Motion& left,Motion& right,std::uint32_t& seed,float frequency,float rate,Cosine cosine) noexcept {
    step(left,seed,frequency,rate,true,cosine);
    step(right,seed,frequency,rate,false,cosine);
}
}
extern "C" unsigned lf_gen_motion_bytes(){return sizeof(lf_gen::Motion);}
extern "C" void lf_gen_motion_step(lf_gen::Motion* l,lf_gen::Motion* r,std::uint32_t* seed,float f,float rate,lf_gen::Cosine cos){
    if(l&&r&&seed)lf_gen::motion_step(*l,*r,*seed,f,rate,cos);
}
