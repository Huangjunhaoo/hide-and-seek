#include "readable_common_math.hpp"
#include "readable_tape.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {
constexpr double negative_pi=-3.141592653589793;
constexpr float random_unit=4.656612873077393e-10f;
float exp_value(float x,const TapeMath& math) {return math.exp_fn?math.exp_fn(x):lostfound_common_math::default_audio_exp(x);}
struct CubicWeights {float newest,previous,older,oldest;};
CubicWeights cubic_weights(float phase) {
    const float far=phase-2.f,positive=phase+1.f,near=1.f-phase;
    const float negative_product=-(positive*phase);
    return {(near*.1666666716337204f)*negative_product,(far*.5f)*negative_product,
            ((far*positive)*.5f)*(phase-1.f),((phase*.1666666716337204f)*near)*far};
}
float cubic_read(const float history[4],const CubicWeights& weights) {
    float value=history[1]*weights.previous;
    value=std::fma(history[2],weights.older,value);
    value=std::fma(history[3],weights.oldest,value);
    return std::fma(history[0],weights.newest,value);
}
void push_input(float history[4],float sample) {
    history[3]=history[2];history[2]=history[1];history[1]=history[0];history[0]=sample;
}
void push_read(float history[4],float sample) {
    history[0]=history[1];history[1]=history[2];history[2]=history[3];history[3]=sample;
}
float update_envelope(TapeEnvelopeState& state,const TapeEnvelopeParameters& p,float input) {
    const float difference=std::fma(input,input,-state.energy);
    state.energy=std::fma(difference,.009999999776482582f,state.energy);
    const float rms=std::sqrt(state.energy);
    const float target=rms>p.threshold?std::fma(rms-p.threshold,p.slope,p.threshold)/rms:1.f;
    const float rate=state.gain>target?.009999999776482582f:.0010000000474974513f;
    state.gain=std::fma(target-state.gain,rate,state.gain);
    return state.gain;
}
float input_filter(TapeChannelState& state,float input,float coefficient,float recording) {
    float& first=state.input_lowpass[0];
    first=std::fma(coefficient,std::fma(recording,input,-first),first);
    float value=first;
    for(uint32_t stage=1;stage<8;++stage) {
        float& previous=state.input_lowpass[stage];
        previous=std::fma(coefficient,value-previous,previous);value=previous;
    }
    return value;
}
struct LoopCoefficients {
    float interval,inverse,recording,resonant_rate,damping,integrator_step,resonance_feedback;
    float feedback_gain,read_lowpass;
    uint32_t delayed_right_tap;
};
LoopCoefficients coefficients(const TapeParameters& p,float feedback,const TapeMath& math) {
    LoopCoefficients c{};
    c.interval=p.time_interval+p.time_interval;c.inverse=.5f/p.time_interval;
    c.recording=1.f-p.freeze;
    c.resonant_rate=std::fmin(p.instability*c.interval,1.f);
    c.damping=std::fma(-c.resonant_rate,.5f,1.f);c.integrator_step=c.resonant_rate*.125f;
    c.resonance_feedback=std::fma(feedback-1.f,p.instability*.019999999552965164f,1.f);
    c.feedback_gain=std::fma(std::fmin(feedback,.5f)-feedback,p.shared_factor,feedback);
    c.read_lowpass=1.f-exp_value(float(double(c.interval)*negative_pi),math);
    c.delayed_right_tap=p.spread==1?16384:32767;
    return c;
}
uint32_t advance_main_loop(TapeState& state,const TapeBuffers& buffers,const LoopCoefficients& c,const float gain[2]) {
    uint32_t writes=0;
    while(state.loop_phase<1.f) {
        const uint32_t at=state.write_index++&(tape_main_length-1);
        float old[2]={buffers.main[0][at],buffers.main[1][at]};
        float delta[2]{};
        for(uint32_t channel=0;channel<2;++channel) {
            auto& s=state.channel[channel];
            s.resonant_integrator=std::fma(c.integrator_step,s.resonant_memory,s.resonant_integrator);
        }
        const CubicWeights weights=cubic_weights(state.loop_phase);
        state.loop_phase=state.loop_phase+c.interval;
        for(uint32_t channel=0;channel<2;++channel) {
            auto& s=state.channel[channel];
            const float resonant_delta=std::fma(-c.resonance_feedback,s.resonant_memory,old[channel])-s.resonant_integrator;
            s.resonant_memory=std::fma(resonant_delta,c.damping,s.resonant_memory);
            delta[channel]=std::fma(c.feedback_gain*gain[channel],s.resonant_memory,cubic_read(s.input_history,weights)-old[channel]);
        }
        buffers.main[0][at]=std::fma(delta[0],c.recording,old[0]);
        // Read the remote right tap before overwriting this right ring entry.
        const float delayed_right=buffers.main[1][(at-c.delayed_right_tap)&(tape_main_length-1)];
        auto& left=state.channel[0];auto& right=state.channel[1];
        left.read_lowpass[0]=std::fma(c.read_lowpass,old[0]-left.read_lowpass[0],left.read_lowpass[0]);
        buffers.main[1][at]=std::fma(delta[1],c.recording,old[1]);
        right.read_lowpass[0]=std::fma(c.read_lowpass,delayed_right-right.read_lowpass[0],right.read_lowpass[0]);
        right.read_lowpass[1]=std::fma(c.read_lowpass,right.read_lowpass[0]-right.read_lowpass[1],right.read_lowpass[1]);
        left.read_lowpass[1]=std::fma(c.read_lowpass,left.read_lowpass[0]-left.read_lowpass[1],left.read_lowpass[1]);
        // Each completed ring tick contributes one oldest-first read history.
        push_read(left.read_history,left.read_lowpass[1]);push_read(right.read_history,right.read_lowpass[1]);
        ++writes;
    }
    return writes;
}
void advance_random(TapeState& state,uint32_t& shared_seed,float instability) {
    float phase=std::fma(state.random_speed,.0008999999845400453f,state.random_phase+.00004999999873689376f);
    if(phase>=1.f) {
        phase=phase-1.f;
        const uint32_t previous_seed=shared_seed;
        uint32_t seed=previous_seed*16807u;
        const float probability=float(seed&0x7fffffffu)*random_unit;
        if(probability<instability) {
            seed=previous_seed*0xb87e16e1u;
            const float value=float(seed&0x7fffffffu);
            // 0x11000000 interpreted asfloat32 = 2^-93, written as a value.
            state.random_speed=((value*value)*0x1p-93f)*value;
        }
        const uint32_t next=seed*16807u,last=seed*0x10d63af1u;
        shared_seed=last;
        for(uint32_t channel=0;channel<2;++channel)state.random_previous[channel]=state.random_target[channel];
        state.random_target[0]=float(next&0x7fffffffu)*random_unit;
        state.random_target[1]=float(last&0x7fffffffu)*random_unit;
    }
    state.random_phase=phase;
}
void warp_output(TapeState& state,const TapeBuffers& buffers,uint32_t short_index,float instability,uint32_t spread,const float read[2],float output[2]) {
    const float phase=state.random_phase;
    const float ease=(phase*phase)*std::fma(-phase,2.f,3.f);
    const float depth=state.smoothed_instability*254.f;
    const uint32_t endpoint[2]={0,spread};
    const uint32_t at=short_index&(tape_warp_length-1);
    for(uint32_t channel=0;channel<2;++channel) {
        const uint32_t e=endpoint[channel];
        const float goal=std::fma(state.random_target[e]-state.random_previous[e],ease,state.random_previous[e]);
        const float position=std::fma(goal,depth,2.f);
        const float fraction=position-std::trunc(position);
        const uint32_t first=(at-uint32_t(int32_t(position)))&(tape_warp_length-1);
        auto& s=state.channel[channel];
        s.dc_memory=std::fma(instability*.125f,s.output_previous,s.dc_memory);
        const float integrated=std::fma(1.f-instability*.019999999552965164f,s.output_previous,s.dc_memory);
        float* ring=buffers.warp[channel];
        const float before=ring[first],after=ring[(first+1)&(tape_warp_length-1)];
        ring[at]=read[channel];
        const float delta=std::fma(before-after,fraction,after-integrated);
        output[channel]=std::fma(delta,std::fma(-instability,.5f,1.f),s.output_previous);
        s.output_previous=output[channel];
    }
}
bool buffers_valid(const TapeBuffers& b) {
    for(const float* p:{b.main[0],b.main[1],b.warp[0],b.warp[1]})if(!p)return false;
    return b.main[0]!=b.main[1]&&b.warp[0]!=b.warp[1]&&b.main[0]!=b.warp[0]&&b.main[0]!=b.warp[1]&&b.main[1]!=b.warp[0]&&b.main[1]!=b.warp[1];
}
bool parameters_valid(const TapeParameters& p) {
    if(!(p.time_interval>=0x1p-12f&&p.time_interval<=128.f)||p.spread>1)return false;
    for(float value:{p.feedback_amount,p.instability,p.freeze,p.shared_factor})if(!(value>=0.f&&value<=1.f))return false;
    for(const auto& e:p.envelope)if(!(std::isfinite(e.threshold)&&std::isfinite(e.slope)&&e.threshold>=0.f&&e.slope>=0.f))return false;
    return true;
}
bool state_valid(const TapeState& s) {
    if(!(s.smoothed_instability>=0.f&&s.smoothed_instability<=1.f)||!(s.loop_phase>=0.f&&s.loop_phase<256.f))return false;
    for(float value:{s.random_speed,s.random_phase,s.random_target[0],s.random_target[1],s.random_previous[0],s.random_previous[1]})if(!std::isfinite(value))return false;
    for(const auto& c:s.channel) {
        for(float value:c.input_lowpass)if(!std::isfinite(value))return false;
        for(float value:c.input_history)if(!std::isfinite(value))return false;
        for(float value:c.read_lowpass)if(!std::isfinite(value))return false;
        for(float value:c.read_history)if(!std::isfinite(value))return false;
        for(float value:{c.resonant_memory,c.resonant_integrator,c.output_previous,c.dc_memory,c.envelope.energy,c.envelope.gain})if(!std::isfinite(value))return false;
    }
    return true;
}
}
void tape_mode_initialize(TapeState& state,TapeParameters& parameters) {
    state.loop_phase=0.f;state.write_index=0;
    for(uint32_t channel=0;channel<2;++channel) {state.channel[channel]=TapeChannelState{};parameters.envelope[channel]=TapeEnvelopeParameters{};}
}
void tape_reset(TapeState& state,const TapeBuffers& buffers) {
    state=TapeState{};
    for(uint32_t channel=0;channel<2;++channel) {
        std::fill_n(buffers.main[channel],tape_main_length,0.f);std::fill_n(buffers.warp[channel],tape_warp_length,0.f);
    }
}
void tape_process(TapeState& state,const TapeBuffers& buffers,uint32_t& shared_seed,uint32_t short_index,const float input[2],const TapeParameters& p,TapeFrame& frame,const TapeMath& math) {
    const float feedback=std::fmax(std::fma(p.feedback_amount,1.2000000476837158f,-.20000000298023224f),0.f);
    state.smoothed_instability=std::fma(p.instability-state.smoothed_instability,.0003000000142492354f,state.smoothed_instability);
    float gain[2]{};
    for(uint32_t channel=0;channel<2;++channel)gain[channel]=update_envelope(state.channel[channel].envelope,p.envelope[channel],state.channel[channel].resonant_memory);
    const LoopCoefficients c=coefficients(p,feedback,math);
    frame.ring_writes=advance_main_loop(state,buffers,c,gain);
    state.loop_phase=state.loop_phase-1.f;
    const float input_coefficient=1.f-exp_value(float(double(c.inverse)*negative_pi),math);
    for(uint32_t channel=0;channel<2;++channel)push_input(state.channel[channel].input_history,input_filter(state.channel[channel],input[channel],input_coefficient,c.recording));
    const CubicWeights read_weights=cubic_weights(state.loop_phase*c.inverse);
    const float read[2]={cubic_read(state.channel[0].read_history,read_weights),cubic_read(state.channel[1].read_history,read_weights)};
    advance_random(state,shared_seed,p.instability);
    warp_output(state,buffers,short_index,p.instability,p.spread,read,frame.output);
    frame.envelope_gain[0]=gain[0];frame.envelope_gain[1]=gain[1];frame.time_interval=p.time_interval;
}
extern "C" uint32_t readable_tape_state_size(){return sizeof(TapeState);}
extern "C" uint32_t readable_tape_parameters_size(){return sizeof(TapeParameters);}
extern "C" uint32_t readable_tape_buffers_size(){return sizeof(TapeBuffers);}
extern "C" uint32_t readable_tape_frame_size(){return sizeof(TapeFrame);}
extern "C" uint32_t readable_tape_channel_offset(){return offsetof(TapeState,channel);}
extern "C" uint32_t readable_tape_channel_size(){return sizeof(TapeChannelState);}
extern "C" int readable_tape_mode_initialize(TapeState* state,TapeParameters* parameters) {
    if(!state||!parameters)return -1;tape_mode_initialize(*state,*parameters);return 0;
}
extern "C" int readable_tape_reset(TapeState* state,const TapeBuffers* buffers) {
    if(!state||!buffers||!buffers_valid(*buffers))return -1;tape_reset(*state,*buffers);return 0;
}
extern "C" int readable_tape_process(TapeState* state,const TapeBuffers* buffers,uint32_t* seed,uint32_t short_index,const float* input,const TapeParameters* p,TapeFrame* out,const TapeMath* math) {
    if(!state||!buffers||!seed||!input||!p||!out||!buffers_valid(*buffers)||!parameters_valid(*p)||!state_valid(*state)||!std::isfinite(input[0])||!std::isfinite(input[1]))return -1;
    const float sample[2]={input[0],input[1]};tape_process(*state,*buffers,*seed,short_index,sample,*p,*out,math?*math:TapeMath{});return 0;
}
extern "C" int readable_tape_process_block(TapeState* state,const TapeBuffers* buffers,uint32_t* seed,uint32_t first_short_index,const float* input,const TapeParameters* varying,const TapeParameters* constant,float* output,uint32_t frames,const TapeMath* math) {
    for(uint32_t frame=0;frame<frames;++frame) {
        if(!input||!output||(!varying&&!constant))return -1;
        TapeFrame result{};
        const int status=readable_tape_process(state,buffers,seed,first_short_index+frame,input+2*frame,varying?varying+frame:constant,&result,math);
        if(status!=0)return status;output[2*frame]=result.output[0];output[2*frame+1]=result.output[1];
    }
    return 0;
}
