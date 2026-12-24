#include "readable_ensemble.hpp"
#include <algorithm>
#include <cmath>
namespace {
float fractional(float value){return value-std::trunc(value);}
void advance_controls(EnsembleState& state,const EnsembleParameters& p) {
    const float squared=p.depth_amount*p.depth_amount;
    const float delta=std::fma(squared,.8999999761581421f,-state.depth);
    state.depth=std::fma(delta,.0003000000142492354f,state.depth);
    state.random_motion_mix=state.random_motion_mix+(p.hold_flag?.00009999999747378752f:-.00009999999747378752f);
    state.random_motion_mix=std::fmin(1.f,std::fmax(0.f,state.random_motion_mix));
    const uint32_t requested=uint32_t(int32_t(std::fma(p.voice_amount,8.f,2.f)));
    state.random_phase=float(std::fma(double(std::fabs(p.phase_step)),4.,double(state.random_phase)));
    state.random_phase=fractional(state.random_phase);
    if(state.active_voices!=requested) {
        if(state.transition_fade>.003000000026077032f)state.transition_fade=state.transition_fade-.003000000026077032f;
        else {state.active_voices=requested;state.transition_fade=0.f;}
    }else if(state.transition_fade<1.f)state.transition_fade=state.transition_fade+.003000000026077032f;
}
float periodic_curve(float phase) {
    const float triangle=std::fma(phase,2.f,-1.f);
    const float shape=std::fma(-std::fabs(triangle),2.f,3.f);
    float square=triangle*triangle;square=square*shape;return square;
}
float random_motion(EnsembleState& state,uint32_t& seed,uint32_t voice,float phase,float offset,float periodic,EnsembleFrame& frame) {
    float current=state.target[voice],previous=state.previous_target[voice];
    if(state.previous_phase[voice]>phase) {
        state.previous_target[voice]=current;previous=current;
        if(voice==0) {seed=16807u*seed;state.target[0]=float(int32_t(seed&0x7fffffffu))*0x1p-31f;++frame.seed_advances;}
        else state.target[voice]=fractional(offset+state.target[0]);
        current=state.target[voice];
    }
    state.previous_phase[voice]=phase;
    const float shape=std::fma(-phase,2.f,3.f),square=phase*phase;
    const float transition=square*shape;
    float difference=previous-periodic;
    difference=std::fma(current-previous,transition,difference);
    return std::fma(difference,state.random_motion_mix,periodic);
}
float cubic_read(const float* ring,uint32_t position,float fraction) {
    const float p0=ring[(position-1)&(ensemble_ring_length-1)],p1=ring[position];
    const float p2=ring[(position+1)&(ensemble_ring_length-1)],p3=ring[(position+2)&(ensemble_ring_length-1)];
    float cubic=(p3-p0)*.5f;cubic=std::fma(p1-p2,1.5f,cubic);
    float quadratic=std::fma(-p1,2.5f,p0);quadratic=std::fma(p2,2.f,quadratic);quadratic=std::fma(-p3,.5f,quadratic);
    float linear=(p2-p0)*.5f;quadratic=std::fma(cubic,fraction,quadratic);linear=std::fma(quadratic,fraction,linear);
    return std::fma(linear,fraction,p1);
}
bool buffers_valid(const EnsembleBuffers& b){return b.channel[0]&&b.channel[1]&&b.channel[0]!=b.channel[1];}
bool parameters_valid(const EnsembleParameters& p) {
    return p.depth_amount>=0.f&&p.depth_amount<=1.f&&p.voice_amount>=0.f&&p.voice_amount<=1.f&&p.periodic_phase>=0.f&&p.periodic_phase<=1.f&&std::isfinite(p.phase_step)&&p.spread<=1&&p.hold_flag<=1;
}
bool state_valid(const EnsembleState& s) {
    if(s.active_voices>10||s.active_voices==1||(s.active_voices==0&&s.transition_fade>.003000000026077032f))return false;
    for(float value:{s.random_motion_mix,s.depth,s.random_phase,s.transition_fade})if(!std::isfinite(value))return false;
    for(uint32_t voice=0;voice<16;++voice)for(float value:{s.target[voice],s.previous_target[voice],s.previous_phase[voice]})if(!std::isfinite(value))return false;
    return true;
}
}
void ensemble_reset(EnsembleState& state,const EnsembleBuffers& buffers) {
    state=EnsembleState{};for(uint32_t channel=0;channel<2;++channel)std::fill_n(buffers.channel[channel],ensemble_ring_length,0.f);
}
void ensemble_mode4_initialize_owned(EnsembleState& state,float freeze) {
    state.random_motion_mix=freeze;state.depth=0.f;state.random_phase=0.f;state.transition_fade=0.f;state.active_voices=2;
    std::fill_n(state.target,16,0.f);std::fill_n(state.previous_target,16,0.f);
}
void ensemble_mode10_initialize_owned(EnsembleState& state){(void)state;}
void ensemble_process(EnsembleState& state,const EnsembleBuffers& buffers,uint32_t& seed,uint32_t write_index,const float input[2],const EnsembleParameters& p,EnsembleFrame& frame,const EnsembleMath& math) {
    advance_controls(state,p);const float reciprocal=1.f/float(state.active_voices),depth=state.depth*1014.f;
    float sum[2]={0.f,0.f},count[2]={0.f,0.f};uint32_t index=write_index&(ensemble_ring_length-1);frame.seed_advances=0;
    for(uint32_t voice=0;voice<ensemble_history_voices;++voice) {
        const float offset=float(voice)*reciprocal;
        const float periodic=periodic_curve(fractional(p.periodic_phase+offset));
        const float random_phase=fractional(state.random_phase+offset);
        const float motion=random_motion(state,seed,voice,random_phase,offset,periodic,frame);
        // All16 write sites and their random state update, including inactive
        // voices. Delays remainwithin each1024-entry partition in tested域.
        buffers.channel[0][index]=input[0];buffers.channel[1][index]=input[1];
        const float delay=motion*depth,rounded=delay+1.f;
        const uint32_t position=(index-uint32_t(int32_t(rounded)))&(ensemble_ring_length-1);
        index=(index-1024)&(ensemble_ring_length-1);
        if(voice<state.active_voices) {
            const float fraction=std::trunc(rounded)-delay;
            const float read[2]={cubic_read(buffers.channel[0],position,fraction),cubic_read(buffers.channel[1],position,fraction)};
            const uint32_t mono=p.spread==0?1:0;
            const float mask[2]={float(mono|((voice&1)^1)),float(mono|(voice&1))};
            for(uint32_t channel=0;channel<2;++channel) {sum[channel]=std::fma(mask[channel],read[channel],sum[channel]);count[channel]=count[channel]+mask[channel];}
        }
    }
    for(uint32_t channel=0;channel<2;++channel) {
        const float denominator=math.sqrt_fn?math.sqrt_fn(count[channel]):std::sqrt(count[channel]);
        frame.output[channel]=(state.transition_fade/denominator)*sum[channel];frame.voice_count[channel]=count[channel];
    }
    frame.depth_samples=depth;frame.active_voices=state.active_voices;frame.reciprocal_voices=reciprocal;
}
extern "C" uint32_t readable_ensemble_state_size(){return sizeof(EnsembleState);}
extern "C" uint32_t readable_ensemble_parameters_size(){return sizeof(EnsembleParameters);}
extern "C" uint32_t readable_ensemble_buffers_size(){return sizeof(EnsembleBuffers);}
extern "C" uint32_t readable_ensemble_frame_size(){return sizeof(EnsembleFrame);}
extern "C" int readable_ensemble_reset(EnsembleState* s,const EnsembleBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;ensemble_reset(*s,*b);return 0;}
extern "C" int readable_ensemble_mode4_initialize_owned(EnsembleState* s,float freeze){if(!s||!(freeze>=0.f&&freeze<=1.f))return -1;ensemble_mode4_initialize_owned(*s,freeze);return 0;}
extern "C" int readable_ensemble_mode10_initialize_owned(EnsembleState* s){if(!s)return -1;ensemble_mode10_initialize_owned(*s);return 0;}
extern "C" int readable_ensemble_process(EnsembleState* s,const EnsembleBuffers* b,uint32_t* seed,uint32_t index,const float* input,const EnsembleParameters* p,EnsembleFrame* out,const EnsembleMath* math) {
    if(!s||!b||!seed||!input||!p||!out||!buffers_valid(*b)||!parameters_valid(*p)||!state_valid(*s)||!std::isfinite(input[0])||!std::isfinite(input[1]))return -1;
    const float sample[2]={input[0],input[1]};ensemble_process(*s,*b,*seed,index,sample,*p,*out,math?*math:EnsembleMath{});return 0;
}
extern "C" int readable_ensemble_process_block(EnsembleState* s,const EnsembleBuffers* b,uint32_t* seed,uint32_t first_index,const float* input,const EnsembleParameters* varying,const EnsembleParameters* constant,float* output,uint32_t frames,const EnsembleMath* math) {
    for(uint32_t frame=0;frame<frames;++frame) {if(!input||!output||(!varying&&!constant))return -1;EnsembleFrame result{};const int status=readable_ensemble_process(s,b,seed,first_index+frame,input+2*frame,varying?varying+frame:constant,&result,math);if(status)return status;output[2*frame]=result.output[0];output[2*frame+1]=result.output[1];}return 0;
}
