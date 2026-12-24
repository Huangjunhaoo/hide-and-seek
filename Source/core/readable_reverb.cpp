#include "readable_reverb.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace {
constexpr float phase_rate=3.199999820679977e-9f;
struct Weights {float newest,previous,older,oldest;};
Weights capture_weights(float p) {
    const float a=p-2.f,b=p+1.f,c=1.f-p,negative_product=-(b*p);
    return {(c*.1666666716337204f)*negative_product,(a*.5f)*negative_product,
            ((a*b)*.5f)*(p-1.f),((p*.1666666716337204f)*c)*a};
}
float history_read(const float history[4],const Weights& w) {
    float value=history[1]*w.previous;value=std::fma(history[2],w.older,value);
    value=std::fma(history[3],w.oldest,value);return std::fma(history[0],w.newest,value);
}
void push_input(float history[4],float value) {history[3]=history[2];history[2]=history[1];history[1]=history[0];history[0]=value;}
void push_output(float history[4],float value) {history[0]=history[1];history[1]=history[2];history[2]=history[3];history[3]=value;}
float envelope_gain(ReverbEnvelopeState& s,const ReverbEnvelopeParameters& p,float input,const ReverbMath& math) {
    s.energy=std::fma(std::fma(input,input,-s.energy),.0010000000474974513f,s.energy);
    const float rms=math.sqrt_fn?math.sqrt_fn(s.energy):std::sqrt(s.energy);
    const float target=rms>p.threshold?std::fma(rms-p.threshold,p.slope,p.threshold)/rms:1.f;
    s.gain=std::fma(target-s.gain,s.gain>target?.004999999888241291f:.0010000000474974513f,s.gain);
    return s.gain;
}
struct Configuration {
    float feedback,unheld,allpass,target_spread,normalization;
    float write_step,inverse,delay_scale,oscillator_increment,depth,interpolation_mix;
};
Configuration configure(ReverbState& s,const ReverbParameters& p) {
    Configuration c{};
    const float squared=p.decay*p.decay;c.unheld=1.f-p.freeze;
    c.feedback=std::fmin(std::fma(std::fmin(squared,.5f)-squared,p.shared_factor,p.freeze+squared),1.f);
    c.allpass=p.diffusion*.6660000085830688f;
    c.target_spread=std::trunc(float(p.spread));c.normalization=(c.target_spread+1.f)*.21650636196136475f;
    c.write_step=p.time_interval+p.time_interval;c.inverse=.5f/p.time_interval;c.delay_scale=1.f;
    c.oscillator_increment=c.write_step*phase_rate;
    if(p.time_interval<.5f) {c.write_step=1.f;c.inverse=1.f;c.delay_scale=p.time_interval+p.time_interval;c.oscillator_increment=phase_rate;}
    if(s.previous_delay_scale==c.delay_scale)s.scale_transition_fade=std::fmax(s.scale_transition_fade-.0010000000474974513f,0.f);
    else {
        s.scale_transition_fade=std::fmin(s.scale_transition_fade+.0010000000474974513f,1.f);
        if(s.scale_transition_fade==1.f)s.previous_delay_scale=c.delay_scale;
    }
    s.modulation_fade=std::fmin(1.f,std::fmax(0.f,s.modulation_fade+(c.allpass>0.f?.00009999999747378752f:-.00009999999747378752f)));
    c.depth=s.modulation_fade*100.f;c.interpolation_mix=std::fmin(c.unheld+s.scale_transition_fade,1.f);
    return c;
}
float delayed_read(const float* ring,uint32_t write,float delay,float interpolation_mix) {
    const uint32_t first=(write-uint32_t(int32_t(delay)))&(reverb_ring_length-1);
    const float next=ring[(first+1)&(reverb_ring_length-1)];
    return std::fma(ring[first]-next,(delay-std::trunc(delay))*interpolation_mix,next);
}
struct StageDelays {float left,right;};
StageDelays stage_delays(ReverbState& s,const ReverbTables& tables,uint32_t stage,const Configuration& c) {
    const float length=tables.length_left[stage],base=std::trunc(length);
    const double rate=std::fma(double(int32_t(length)),-8.84817e-05,.7966623902320862);
    float phase=s.oscillator[stage]+float(rate*double(c.oscillator_increment));
    phase=phase-std::trunc(phase);s.oscillator[stage]=phase;
    const float right_length=std::fma(s.spread_morph,tables.length_right[stage]-base,base);
    float shifted=phase+s.spread_morph*.5f;shifted=shifted-std::trunc(shifted);
    const float left_bipolar=std::fma(phase,2.f,-1.f),right_bipolar=std::fma(shifted,2.f,-1.f);
    const float left_curve=std::fma(-std::fabs(left_bipolar),2.f,3.f),right_curve=std::fma(-std::fabs(right_bipolar),2.f,3.f);
    const float left_shape=(left_bipolar*left_bipolar)*c.depth,right_shape=(right_bipolar*right_bipolar)*c.depth;
    const float left_warp=std::fma(-left_curve,left_shape,base),right_warp=std::fma(-right_curve,right_shape,right_length);
    return {left_warp*(tables.reciprocal_left[stage]*(base*c.delay_scale)),right_warp*(base*(c.delay_scale/right_length))};
}
uint32_t advance_network(ReverbState& s,const ReverbBuffers& buffers,const ReverbTables& tables,const ReverbParameters& p,const Configuration& c,const ReverbMath& math) {
    uint32_t writes=0;
    while(s.write_phase<1.f) {
        s.write_index=(s.write_index+1)&(reverb_ring_length-1);
        const Weights weights=capture_weights(s.write_phase);
        float signal[2]={std::fma(c.unheld,history_read(s.channel[0].input_history,weights),c.feedback*s.channel[0].feedback_carry),
                         std::fma(c.unheld,history_read(s.channel[1].input_history,weights),c.feedback*s.channel[1].feedback_carry)};
        s.spread_morph=std::fma(c.target_spread-s.spread_morph,.0003000000142492354f,s.spread_morph);
        float sum[2]={0.f,0.f};uint32_t at=s.write_index;
        for(uint32_t stage=0;stage<reverb_stage_count;++stage) {
            const StageDelays delay=stage_delays(s,tables,stage,c);
            const float delayed[2]={delayed_read(buffers.channel[0],at,delay.left,c.interpolation_mix),delayed_read(buffers.channel[1],at,delay.right,c.interpolation_mix)};
            for(uint32_t channel=0;channel<2;++channel) {
                const float feed=std::fma(delayed[channel],-c.allpass,signal[channel]);
                signal[channel]=std::fma(c.allpass,feed,delayed[channel]);buffers.channel[channel][at]=feed;
            }
            const bool both=p.spread==0;
            sum[0]=std::fma(float(((stage&1)^1)|uint32_t(both)),signal[0],sum[0]);
            sum[1]=std::fma(float((stage&1)|uint32_t(both)),signal[1],sum[1]);
            at=(at-uint32_t(int32_t(tables.length_left[stage])))&(reverb_ring_length-1);
        }
        for(uint32_t channel=0;channel<2;++channel) {
            auto& state=s.channel[channel];const float scaled=signal[channel]*50.f;
            const float gain=envelope_gain(state.feedback_envelope,p.channel[channel].feedback,scaled,math);
            state.feedback_carry=(scaled*.019999999552965164f)*gain;
            const float output=std::fma(std::fma(c.normalization,sum[channel],-state.feedback_carry),float(p.variant),state.feedback_carry);
            push_output(state.output_history,state.pending_output);state.pending_output=output;
        }
        s.write_phase=s.write_phase+c.write_step;++writes;
    }
    return writes;
}
bool buffers_valid(const ReverbBuffers& b){return b.channel[0]&&b.channel[1]&&b.channel[0]!=b.channel[1];}
bool parameters_valid(const ReverbParameters& p) {
    if(!(p.time_interval>=0.f&&p.time_interval<=128.f)||p.spread>1||p.variant>1)return false;
    for(float value:{p.decay,p.diffusion,p.freeze,p.shared_factor})if(!(value>=0.f&&value<=1.f))return false;
    for(const auto& c:p.channel)for(const auto& e:{c.feedback,c.output})if(!(std::isfinite(e.threshold)&&std::isfinite(e.slope)&&e.threshold>=0.f&&e.slope>=0.f))return false;
    return true;
}
bool tables_valid(const ReverbTables& t) {
    for(uint32_t stage=0;stage<12;++stage)if(!(t.length_left[stage]>100.f&&t.length_left[stage]<32768.f&&t.length_right[stage]>100.f&&t.length_right[stage]<32768.f&&t.reciprocal_left[stage]>0.f&&std::isfinite(t.reciprocal_left[stage])))return false;
    return true;
}
bool state_valid(const ReverbState& s) {
    if(s.write_index>=32768||!(s.write_phase>=0.f&&s.write_phase<256.f))return false;
    for(float value:{s.previous_delay_scale,s.scale_transition_fade,s.modulation_fade,s.spread_morph})if(!std::isfinite(value))return false;
    for(float value:s.oscillator)if(!std::isfinite(value))return false;
    for(const auto& c:s.channel) {
        for(float value:c.input_history)if(!std::isfinite(value))return false;
        for(float value:c.output_history)if(!std::isfinite(value))return false;
        for(float value:{c.pending_output,c.feedback_carry,c.feedback_envelope.energy,c.feedback_envelope.gain,c.output_envelope.energy,c.output_envelope.gain})if(!std::isfinite(value))return false;
    }
    return true;
}
}
void reverb_default_tables(ReverbTables& tables) {
    const float left[12]={1048,1583,1986,2308,2578,2809,3011,3191,3353,3501,3636,3761};
    const float right[12]={782,852,961,1111,1302,1532,1803,2114,2465,2857,3289,3761};
    for(uint32_t stage=0;stage<12;++stage) {tables.length_left[stage]=left[stage];tables.length_right[stage]=right[stage];tables.reciprocal_left[stage]=1.f/left[stage];}
}
void reverb_reset(ReverbState& state,const ReverbBuffers& buffers) {
    state=ReverbState{};for(uint32_t channel=0;channel<2;++channel)std::fill_n(buffers.channel[channel],reverb_ring_length,0.f);
}
void reverb_mode_initialize(ReverbState& state,ReverbParameters& parameters,ReverbTables& tables) {
    state.spread_morph=0.f;state.write_phase=0.f;state.write_index=0;
    for(uint32_t channel=0;channel<2;++channel) {state.channel[channel]=ReverbChannelState{};parameters.channel[channel]=ReverbChannelParameters{};}
    reverb_default_tables(tables);
}
void reverb_process(ReverbState& s,const ReverbBuffers& b,const ReverbTables& tables,const float input[2],const ReverbParameters& p,ReverbFrame& out,const ReverbMath& math) {
    const Configuration c=configure(s,p);out.ring_writes=advance_network(s,b,tables,p,c,math);
    s.write_phase=s.write_phase-1.f;const Weights w=capture_weights(s.write_phase*c.inverse);
    const float read[2]={history_read(s.channel[0].output_history,w)*50.f,history_read(s.channel[1].output_history,w)*50.f};
    for(uint32_t channel=0;channel<2;++channel)push_input(s.channel[channel].input_history,input[channel]*.019999999552965164f);
    for(uint32_t channel=0;channel<2;++channel) {
        out.output_gain[channel]=envelope_gain(s.channel[channel].output_envelope,p.channel[channel].output,read[channel],math);
        out.output[channel]=read[channel]*out.output_gain[channel];
    }
    out.feedback=c.feedback;out.write_step=c.write_step;out.delay_scale=c.delay_scale;
}
extern "C" uint32_t readable_reverb_state_size(){return sizeof(ReverbState);}
extern "C" uint32_t readable_reverb_tables_size(){return sizeof(ReverbTables);}
extern "C" uint32_t readable_reverb_parameters_size(){return sizeof(ReverbParameters);}
extern "C" uint32_t readable_reverb_buffers_size(){return sizeof(ReverbBuffers);}
extern "C" uint32_t readable_reverb_frame_size(){return sizeof(ReverbFrame);}
extern "C" uint32_t readable_reverb_channel_offset(){return offsetof(ReverbState,channel);}
extern "C" uint32_t readable_reverb_channel_size(){return sizeof(ReverbChannelState);}
extern "C" int readable_reverb_default_tables(ReverbTables* tables){if(!tables)return -1;reverb_default_tables(*tables);return 0;}
extern "C" int readable_reverb_reset(ReverbState* s,const ReverbBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;reverb_reset(*s,*b);return 0;}
extern "C" int readable_reverb_mode_initialize(ReverbState* s,ReverbParameters* p,ReverbTables* t){if(!s||!p||!t)return -1;reverb_mode_initialize(*s,*p,*t);return 0;}
extern "C" int readable_reverb_process(ReverbState* s,const ReverbBuffers* b,const ReverbTables* t,const float* input,const ReverbParameters* p,ReverbFrame* out,const ReverbMath* math) {
    if(!s||!b||!t||!input||!p||!out||!buffers_valid(*b)||!parameters_valid(*p)||!tables_valid(*t)||!state_valid(*s)||!std::isfinite(input[0])||!std::isfinite(input[1]))return -1;
    const float sample[2]={input[0],input[1]};reverb_process(*s,*b,*t,sample,*p,*out,math?*math:ReverbMath{});return 0;
}
extern "C" int readable_reverb_process_block(ReverbState* s,const ReverbBuffers* b,const ReverbTables* t,const float* input,const ReverbParameters* varying,const ReverbParameters* constant,float* output,uint32_t frames,const ReverbMath* math) {
    for(uint32_t frame=0;frame<frames;++frame) {
        if(!input||!output||(!varying&&!constant))return -1;ReverbFrame result{};
        const int status=readable_reverb_process(s,b,t,input+2*frame,varying?varying+frame:constant,&result,math);
        if(status!=0)return status;output[frame*2]=result.output[0];output[frame*2+1]=result.output[1];
    }
    return 0;
}
