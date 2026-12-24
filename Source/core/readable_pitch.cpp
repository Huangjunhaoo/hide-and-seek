#include "readable_pitch.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>

namespace {
constexpr float ring_span=65536.f;
constexpr float inverse_ring_span=0x1p-16f;
constexpr float fixed31_scale=0x1p31f;
constexpr float output_scale=5.820766091346741e-10f;
constexpr float change_step=.003000000026077032f;
constexpr float pitch_offsets[5]={.5f,0.f,-.33483999967575073f,-.4983069896697998f,-1.f};

// A shared transaction changes tap count/pitch and rearms the rotating head.
// Nonzero pitch changes affect rotation immediately while the old tap count
// fades out. A zero offset participates only when the transaction commits.
void update_configuration(PitchKernelState& state,uint32_t target_taps,float target_offset) {
    if(state.tap_count==target_taps && state.pitch_offset==target_offset) {
        if(state.transition_fade<1.f) state.transition_fade=state.transition_fade+change_step;
        return;
    }
    if(target_offset!=0.f && state.pitch_offset!=0.f) state.pitch_offset=target_offset;
    if(state.transition_fade>change_step) state.transition_fade=state.transition_fade-change_step;
    else {
        state.tap_count=target_taps;state.pitch_offset=target_offset;
        state.rotation_phase=65535.f;state.transition_fade=0.f;
    }
}

// Four-point Lagrange capture interpolation, evaluated in the image's f32
// order. Coefficients select history[2] at phase0 and history[1] at phase1.
struct CaptureWeights { float newest,previous,older,oldest; };
CaptureWeights capture_weights(float phase) {
    const float distance_to_two=phase-2.f;
    const float distance_from_minus_one=phase+1.f;
    const float distance_to_one=1.f-phase;
    const float negative_product=-(distance_from_minus_one*phase);
    CaptureWeights w{};
    w.previous=(distance_to_two*.5f)*negative_product;
    w.older=distance_to_two*distance_from_minus_one;
    w.older=w.older*.5f;w.older=w.older*(phase-1.f);
    w.oldest=phase*.1666666716337204f;
    w.oldest=w.oldest*distance_to_one;w.oldest=w.oldest*distance_to_two;
    w.newest=distance_to_one*.1666666716337204f;w.newest=w.newest*negative_product;
    return w;
}
float interpolate_capture(const float history[4],const CaptureWeights& w) {
    float value=history[1]*w.previous;
    value=std::fma(history[2],w.older,value);
    value=std::fma(history[3],w.oldest,value);
    return std::fma(history[0],w.newest,value);
}

// ARM's float-to-signed conversion saturates, then capture drops16 low bits.
// Blending back to S16 stores the low16 bits without adding a limiter.
int32_t signed_integer(float value) {
    if(std::isnan(value)) return 0;
    if(value>=2147483648.f) return INT32_MAX;
    if(value<-2147483648.f) return INT32_MIN;
    return int32_t(value);
}
int32_t upper_signed16(int32_t value) {
    if(value>=0) return value/65536;
    return -1-int32_t((uint32_t(-int64_t(value))-1u)/65536u);
}
int16_t capture_sample(float interpolated,int16_t old_sample,float freeze) {
    const int32_t quantized=upper_signed16(signed_integer(interpolated));
    const float retained=std::fma(freeze,float(old_sample),float(quantized));
    const uint16_t low_bits=uint16_t(uint32_t(signed_integer(retained)));
    int16_t stored;std::memcpy(&stored,&low_bits,sizeof(stored));return stored;
}
uint32_t capture_ring(PitchKernelState& state,int16_t* rings[2],float interval,float freeze) {
    uint32_t writes=0;
    while(state.capture_phase<1.f) {
        const CaptureWeights weights=capture_weights(state.capture_phase);
        for(uint32_t channel=0;channel<2;++channel) {
            const float captured=interpolate_capture(state.history[channel],weights);
            int16_t& stored=rings[channel][state.write_index];
            stored=capture_sample(captured,stored,freeze);
        }
        state.write_index=(state.write_index+1)&(pitch_ring_length-1);
        state.capture_phase=state.capture_phase+interval;++writes;
    }
    return writes;
}
void advance_history(PitchKernelState& state,const float input[2],float freeze) {
    const float scale=(1.f-freeze)*fixed31_scale;
    for(uint32_t channel=0;channel<2;++channel) {
        for(uint32_t age=3;age>0;--age) state.history[channel][age]=state.history[channel][age-1];
        state.history[channel][0]=scale*input[channel];
    }
}
float ring_read(const int16_t* ring,float position) {
    const int32_t integer=int32_t(position);
    const float fraction=position-std::trunc(position);
    const uint32_t first=uint32_t(integer)&(pitch_ring_length-1);
    const uint32_t second=(first+1)&(pitch_ring_length-1);
    const float before=float(int32_t(ring[first])*65536);
    const float after=float(int32_t(ring[second])*65536);
    return std::fma(after-before,fraction,before);
}
float tap_weight(float offset) {
    const float phase=(ring_span-offset)*inverse_ring_span;
    const float rise=phase*4.f;return rise*(1.f-phase);
}
void accumulate_taps(PitchKernelState& state,const int16_t* rings[2],float capture_position,uint32_t spread,float output[2]) {
    const float spacing=ring_span/float(state.tap_count);
    const float first_offset=state.pitch_offset==0.f?65535.f:state.rotation_phase;
    float sum[2]={0.f,0.f},count[2]={0.f,0.f};
    for(uint32_t tap=0;tap<state.tap_count;++tap) {
        float offset=std::fma(spacing,float(tap),first_offset);
        if(offset>ring_span) offset=offset-ring_span;
        float position=capture_position-offset;
        if(position<0.f) position=position+ring_span;
        float left=ring_read(rings[0],position),right=ring_read(rings[1],position);
        if(state.pitch_offset!=0.f) {const float weight=tap_weight(offset);left=left*weight;right=right*weight;}
        if(spread==0 || (tap&1)==0) {sum[0]=sum[0]+left;count[0]=count[0]+1.f;}
        if(spread==0 || (tap&1)!=0) {sum[1]=std::fma(1.f,right,sum[1]);count[1]=count[1]+1.f;}
    }
    const float gain_step=state.pitch_offset==.5f?.009999999776482582f:-.009999999776482582f;
    state.suboctave_gain=std::fmin(1.5f,std::fmax(1.f,state.suboctave_gain+gain_step));
    float normalization=state.transition_fade*state.suboctave_gain;
    normalization=normalization*output_scale;
    for(uint32_t channel=0;channel<2;++channel) output[channel]=(normalization/std::sqrt(count[channel]))*sum[channel];
}
bool interval_valid(float x) {return std::isfinite(x)&&x>=0x1p-12f&&x<=128.f;}
bool valid(const PitchKernelState& state,const float* input,const PitchInternalParameters& p) {
    if(!interval_valid(p.time_interval)||p.spread>1||!input) return false;
    for(float x:{p.pitch_amount,p.repeat_amount,p.freeze}) if(!(x>=0.f&&x<=1.f)) return false;
    if(!std::isfinite(input[0])||!std::isfinite(input[1])) return false;
    if(state.write_index>=pitch_ring_length||state.tap_count>16||state.tap_count==1) return false;
    if(state.tap_count==0&&state.transition_fade>change_step) return false;
    if(!std::isfinite(state.capture_phase)||state.capture_phase<0.f||state.capture_phase>=128.f) return false;
    for(float x:{state.pitch_offset,state.transition_fade,state.rotation_phase,state.suboctave_gain}) if(!std::isfinite(x)) return false;
    for(const auto& channel:state.history)for(float x:channel)if(!std::isfinite(x))return false;
    return state.rotation_phase>=0.f&&state.rotation_phase<=ring_span;
}
}

uint32_t pitch_selected_taps(float amount) {return uint32_t(int32_t(std::fma(amount,14.f,2.f)));}
float pitch_selected_offset(float amount) {
    const float scaled=amount*4.f;
    const uint32_t selection=uint32_t(int32_t(std::fmin(double(scaled),4.)));
    return pitch_offsets[selection];
}
float pitch_time_step(PitchTimeState& state,float target) {
    float value=target;
    for(float& stage:state.stage) {stage=std::fma(value-stage,.0010000000474974513f,stage);value=stage;}
    return value;
}
void pitch_mode_initialize(PitchKernelState& state) {
    const float retained_gain=state.suboctave_gain;
    state=PitchKernelState{};state.suboctave_gain=retained_gain;
}
void pitch_reset(PitchProcessorState& state,int16_t* left,int16_t* right,float interval) {
    state=PitchProcessorState{};
    for(float& stage:state.time.stage)stage=interval;
    std::fill_n(left,pitch_ring_length,int16_t(0));std::fill_n(right,pitch_ring_length,int16_t(0));
}
void pitch_kernel_process(PitchKernelState& state,int16_t* left,int16_t* right,const float input[2],const PitchInternalParameters& p,PitchFrame& result) {
    update_configuration(state,pitch_selected_taps(p.repeat_amount),pitch_selected_offset(p.pitch_amount));
    int16_t* rings[2]={left,right};
    const float inverse_interval=1.f/p.time_interval;
    result.ring_writes=capture_ring(state,rings,p.time_interval,p.freeze);
    float rotation=std::fma(inverse_interval,state.pitch_offset,state.rotation_phase);
    state.capture_phase=state.capture_phase-1.f;
    advance_history(state,input,p.freeze);
    if(rotation>ring_span)rotation=rotation-ring_span;
    if(rotation<0.f)rotation=rotation+ring_span;
    state.rotation_phase=rotation;
    float capture_position=std::fma(-state.capture_phase,inverse_interval,float(state.write_index));
    if(capture_position<0.f)capture_position=capture_position+ring_span;
    const int16_t* read_rings[2]={left,right};
    accumulate_taps(state,read_rings,capture_position,p.spread,result.output);
    result.time_interval=p.time_interval;
}
void pitch_processor_process(PitchProcessorState& state,int16_t* left,int16_t* right,const float input[2],const PitchInternalParameters& target,PitchFrame& result) {
    PitchInternalParameters current=target;
    current.time_interval=pitch_time_step(state.time,target.time_interval);
    pitch_kernel_process(state.kernel,left,right,input,current,result);
}
extern "C" uint32_t readable_pitch_kernel_state_size(){return sizeof(PitchKernelState);}
extern "C" uint32_t readable_pitch_processor_state_size(){return sizeof(PitchProcessorState);}
extern "C" uint32_t readable_pitch_parameters_size(){return sizeof(PitchInternalParameters);}
extern "C" uint32_t readable_pitch_frame_size(){return sizeof(PitchFrame);}
extern "C" uint32_t readable_pitch_kernel_offset(){return offsetof(PitchProcessorState,kernel);}
extern "C" uint32_t readable_pitch_ring_size(){return pitch_ring_length;}
extern "C" int readable_pitch_mode_initialize(PitchKernelState* state) {
    if(!state)return -1;pitch_mode_initialize(*state);return 0;
}
extern "C" int readable_pitch_reset(PitchProcessorState* state,int16_t* left,int16_t* right,float interval) {
    if(!state||!left||!right||left==right||!interval_valid(interval))return -1;
    pitch_reset(*state,left,right,interval);return 0;
}
extern "C" int readable_pitch_kernel(PitchKernelState* state,int16_t* left,int16_t* right,const float* input,const PitchInternalParameters* p,PitchFrame* out) {
    if(!state||!left||!right||left==right||!p||!out||!valid(*state,input,*p))return -1;
    const float sample[2]={input[0],input[1]};pitch_kernel_process(*state,left,right,sample,*p,*out);return 0;
}
extern "C" int readable_pitch_process(PitchProcessorState* state,int16_t* left,int16_t* right,const float* input,const PitchInternalParameters* p,PitchFrame* out) {
    if(!state||!left||!right||left==right||!p||!out||!valid(state->kernel,input,*p))return -1;
    for(float stage:state->time.stage)if(!interval_valid(stage))return -1;
    const float sample[2]={input[0],input[1]};pitch_processor_process(*state,left,right,sample,*p,*out);return 0;
}
extern "C" int readable_pitch_process_block(PitchProcessorState* state,int16_t* left,int16_t* right,const float* input,const PitchInternalParameters* varying,const PitchInternalParameters* constant,float* output,uint32_t frames) {
    for(uint32_t frame=0;frame<frames;++frame) {
        if(!input||!output||(!varying&&!constant))return -1;
        PitchFrame result{};
        const PitchInternalParameters* p=varying?varying+frame:constant;
        const int status=readable_pitch_process(state,left,right,input+2*frame,p,&result);
        if(status!=0)return status;
        output[2*frame]=result.output[0];output[2*frame+1]=result.output[1];
    }
    return 0;
}
