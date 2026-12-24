#pragma once
#include "readable_gen_motion.hpp"
namespace lf_gen {
struct State {
    Motion motion[2];
    float depth,lag_alpha,lag_target,old_shape[2],shape[2];
    float next_random,old_random,osc_x,osc_y,old_value[2],value[2];
    float lag[4],noise[2],readout[2][2];
    float uniform_phase;
    std::uint32_t rearm;
    float rolloff_envelope,restart_fade,crossfade_right,crossfade_left;
    std::uint32_t previous_hold;
    float stop_offset;
    double tape_stop;
};
struct Globals {std::uint32_t seed;std::int32_t math_error;double last_tape_stop_step;};
struct Params {
    float modify,alt,actual_phase_rate,base_phase_rate,mode_rate_factor,shared_rate_factor,spread;
    std::uint32_t hold,write_index;
};
using Power=float(*)(float,float,int*);
struct Frame {float left,right;};
Frame process(State&,Globals&,float* left_ring,float* right_ring,const Params&,
              float left,float right,Cosine cosine=nullptr,Power power=nullptr) noexcept;
}
extern "C" {
unsigned lf_gen_state_bytes();
void lf_gen_process(lf_gen::State*,lf_gen::Globals*,float*,float*,const lf_gen::Params*,float,float,lf_gen::Frame*,lf_gen::Cosine,lf_gen::Power);
}
