#include "readable_grain.hpp"
#include "positive_power_numeric.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstring>
namespace {
constexpr float fixed31=0x1p31f,inverse_fixed31=0x1p-31f;
struct Weights {float newest,previous,older,oldest;};
Weights capture_weights(float p) {
    const float a=p-2.f,b=p+1.f,c=1.f-p,negative_product=-(b*p);
    return {(c*.1666666716337204f)*negative_product,(a*.5f)*negative_product,((a*b)*.5f)*(p-1.f),((p*.1666666716337204f)*c)*a};
}
float capture_interpolate(const float history[4],const Weights& w) {
    float value=history[1]*w.previous;value=std::fma(history[2],w.older,value);value=std::fma(history[3],w.oldest,value);return std::fma(history[0],w.newest,value);
}
void push_input(float history[4],float sample) {history[3]=history[2];history[2]=history[1];history[1]=history[0];history[0]=sample;}
int32_t signed_integer(float x) {
    if(std::isnan(x))return 0;if(x>=2147483648.f)return INT32_MAX;if(x<-2147483648.f)return INT32_MIN;return int32_t(x);
}
int32_t upper_signed16(int32_t value) {return value>=0?value/65536:-1-int32_t((uint32_t(-int64_t(value))-1u)/65536u);}
int16_t low_signed16(int32_t value) {const uint16_t bits=uint16_t(uint32_t(value));int16_t sample;std::memcpy(&sample,&bits,2);return sample;}
float power(float base,float exponent,const GrainMath& math,int& status) {
    if(math.pow_fn)return math.pow_fn(base,exponent,&status);
    // Independent value and fresh status in the declared positive domain.
    // Explicit callbacks and the existing unsupported-domain policy remain.
    lf_power_numeric::Result assessed;
    if(lf_power_numeric::evaluate(base,exponent,assessed)){status=assessed.new_error;return assessed.value;}
    const int saved=errno;errno=0;const float value=std::pow(base,exponent);status=errno;errno=saved;return value;
}
float envelope_gain(GrainEnvelopeState& s,const GrainEnvelopeParameters& p,float input,const GrainMath& math) {
    s.energy=std::fma(std::fma(input,input,-s.energy),.0010000000474974513f,s.energy);
    const float level=math.sqrt_fn?math.sqrt_fn(s.energy):std::sqrt(s.energy);
    const float target=level>p.threshold?std::fma(level-p.threshold,p.slope,p.threshold)/level:1.f;
    s.gain=std::fma(target-s.gain,s.gain>target?.004999999888241291f:.0010000000474974513f,s.gain);return s.gain;
}
uint32_t capture(GrainState& s,const GrainBuffers& b,const GrainParameters& p,float clock,float feedback,const GrainMath& math) {
    uint32_t writes=0;
    while(s.capture_phase<1.f) {
        const int32_t old[2]={b.channel[0][s.write_index],b.channel[1][s.write_index]};
        float normalized[2]{};const float feedback_scale=feedback*fixed31;
        for(uint32_t ch=0;ch<2;++ch) {
            normalized[ch]=float(old[ch]*65536)*inverse_fixed31;
            envelope_gain(s.channel[ch].envelope,p.envelope[ch],normalized[ch],math);
        }
        const Weights w=capture_weights(s.capture_phase);s.capture_phase=s.capture_phase+clock;
        for(uint32_t ch=0;ch<2;++ch) {
            // One FMA joins envelope-scaled stored sample and input history.
            const float previous=normalized[ch]*feedback_scale;
            const float value=std::fma(s.channel[ch].envelope.gain,previous,capture_interpolate(s.channel[ch].input_history,w));
            const float quantized=float(upper_signed16(signed_integer(value)));
            const float blended=std::fma(quantized,1.f-p.freeze,float(old[ch])*p.freeze);
            b.channel[ch][s.write_index]=low_signed16(signed_integer(blended));
        }
        s.write_index=(s.write_index+1)&(grain_ring_length-1);++writes;
    }
    return writes;
}
void advance_cycle(GrainState& s,GrainGlobals& global,float step,float inverse,float freeze,GrainFrame& frame) {
    s.cycle_phase=std::fma(step,inverse,s.cycle_phase);frame.cycle_wrapped=0;
    if(s.cycle_phase>=65536.f) {
        s.cycle_phase=s.cycle_phase-65536.f;frame.cycle_wrapped=1;
        const float old=s.random_table[s.previous_table_index],next=s.random_table[s.current_table_index];
        s.current_table_index=(s.current_table_index+1)&7;s.previous_table_index=(s.current_table_index+1)&7;
        s.head[1]=s.head[0];s.head[0]=std::trunc(next*8.f)*8192.f;
        s.head[3]=s.head[2];s.head[2]=std::trunc(old*8.f)*8192.f;
        if(freeze==0.f) {global.random_seed=global.random_seed*16807u;s.random_table[s.previous_table_index]=float(global.random_seed&0x7fffffffu)*inverse_fixed31;}
    }
}
float grain_blend(float cycle,float time,float inverse,float shape) {
    float fast=1.f;
    if(inverse*50.f>cycle) {const float u=(time*.019999999552965164f)*cycle;fast=(u*u)*std::fma(-u,2.f,3.f);}
    float q=cycle*0x1p-16f;const float curve=std::fma(-q,2.f,3.f);q=q*q;
    return std::fma(std::fma(curve,q,-fast),shape,fast);
}
float cubic_read(const int16_t* ring,float phase) {
    const int32_t integer=int32_t(phase);const float fraction=phase-std::trunc(phase);float sample[4]{};
    for(uint32_t j=0;j<4;++j)sample[j]=float(int32_t(ring[(uint32_t(integer)+j)&(grain_ring_length-1)])*65536);
    const float difference=sample[1]-sample[2],outer=sample[2]-sample[0];
    const float a=std::fma(outer,.5f,difference);float b=std::fma(sample[3]-sample[1],.5f,a);b=b+difference;
    const float sum=a+b;float term=std::fma(fraction,b,-sum);term=fraction*term;term=std::fma(outer,.5f,term);
    return std::fma(fraction,term,sample[1]);
}
bool buffers_valid(const GrainBuffers& b){return b.channel[0]&&b.channel[1]&&b.channel[0]!=b.channel[1];}
bool parameters_valid(const GrainParameters& p) {
    if(!(p.time_interval>=0x1p-12f&&p.time_interval<=128.f)||!(std::isfinite(p.capture_clock)&&p.capture_clock>=0.f)||!(p.spread>=0.f&&p.spread<=1.f))return false;
    for(float x:{p.feedback_amount,p.shape,p.freeze,p.shared_factor})if(!(x>=0.f&&x<=1.f))return false;
    for(const auto& e:p.envelope)if(!(std::isfinite(e.threshold)&&std::isfinite(e.slope)&&e.threshold>=0.f&&e.slope>=0.f))return false;
    return true;
}
bool state_valid(const GrainState& s) {
    if(s.write_index>=65536||s.previous_table_index>7||s.current_table_index>7||!(std::isfinite(s.capture_phase)&&s.capture_phase>=0.f)||!(s.cycle_phase>=0.f&&s.cycle_phase<65536.f))return false;
    for(float x:s.head)if(!(x>=0.f&&x<=65536.f))return false;
    for(float x:s.random_table)if(!(x>=0.f&&x<=1.f))return false;
    for(const auto& c:s.channel) {for(float x:c.input_history)if(!std::isfinite(x))return false;if(!std::isfinite(c.envelope.energy)||!std::isfinite(c.envelope.gain))return false;}
    return true;
}
}
void grain_reset(GrainState& s,const GrainBuffers& b) {s=GrainState{};for(uint32_t ch=0;ch<2;++ch)std::fill_n(b.channel[ch],grain_ring_length,int16_t(0));}
void grain_mode_initialize(GrainState& s,GrainParameters& p) {
    s.capture_phase=0.f;s.write_index=0;s.cycle_phase=0.f;
    for(uint32_t ch=0;ch<2;++ch) {s.channel[ch]=GrainChannelState{};p.envelope[ch]=GrainEnvelopeParameters{};}
}
void grain_process(GrainState& s,const GrainBuffers& b,GrainGlobals& global,const float input[2],const GrainParameters& p,GrainFrame& out,const GrainMath& math) {
    const float inverse=1.f/p.time_interval,clock=std::fmax(p.capture_clock,1.f),read_step=1.f/clock;
    const float base=std::fma(std::fmin(p.feedback_amount,.5f)-p.feedback_amount,p.shared_factor,p.feedback_amount);
    int status=0;const float feedback=power(base,inverse,math,status);if(status)global.math_error=status;
    out.capture_writes=capture(s,b,p,clock,feedback,math);
    for(uint32_t ch=0;ch<2;++ch)push_input(s.channel[ch].input_history,input[ch]*fixed31);
    s.capture_phase=s.capture_phase-1.f;advance_cycle(s,global,read_step,inverse,p.freeze,out);
    out.blend=grain_blend(s.cycle_phase,p.time_interval,inverse,p.shape);
    for(float& head:s.head) {head=head+read_step;if(head>65536.f)head=head-65536.f;}
    const uint32_t right_head=uint32_t(int32_t(p.spread*2.f));
    const float left_new=cubic_read(b.channel[0],s.head[0]),left_old=cubic_read(b.channel[0],s.head[1]);
    const float right_new=cubic_read(b.channel[1],s.head[right_head]),right_old=cubic_read(b.channel[1],s.head[right_head+1]);
    out.output[0]=std::fma(left_new-left_old,out.blend,left_old)*inverse_fixed31;
    out.output[1]=std::fma(right_new-right_old,out.blend,right_old)*inverse_fixed31;
    out.feedback=feedback;out.math_status=status;out.effective_clock=clock;
}
extern "C" uint32_t readable_grain_state_size(){return sizeof(GrainState);}
extern "C" uint32_t readable_grain_parameters_size(){return sizeof(GrainParameters);}
extern "C" uint32_t readable_grain_buffers_size(){return sizeof(GrainBuffers);}
extern "C" uint32_t readable_grain_globals_size(){return sizeof(GrainGlobals);}
extern "C" uint32_t readable_grain_frame_size(){return sizeof(GrainFrame);}
extern "C" uint32_t readable_grain_channel_offset(){return offsetof(GrainState,channel);}
extern "C" uint32_t readable_grain_channel_size(){return sizeof(GrainChannelState);}
extern "C" int readable_grain_reset(GrainState* s,const GrainBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;grain_reset(*s,*b);return 0;}
extern "C" int readable_grain_mode_initialize(GrainState* s,GrainParameters* p){if(!s||!p)return -1;grain_mode_initialize(*s,*p);return 0;}
extern "C" int readable_grain_process(GrainState* s,const GrainBuffers* b,GrainGlobals* g,const float* input,const GrainParameters* p,GrainFrame* out,const GrainMath* math) {
    if(!s||!b||!g||!input||!p||!out||!buffers_valid(*b)||!parameters_valid(*p)||!state_valid(*s)||!std::isfinite(input[0])||!std::isfinite(input[1]))return -1;
    const float sample[2]={input[0],input[1]};grain_process(*s,*b,*g,sample,*p,*out,math?*math:GrainMath{});return 0;
}
extern "C" int readable_grain_process_block(GrainState* s,const GrainBuffers* b,GrainGlobals* g,const float* input,const GrainParameters* varying,const GrainParameters* constant,float* output,uint32_t frames,const GrainMath* math) {
    for(uint32_t i=0;i<frames;++i) {if(!input||!output||(!varying&&!constant))return -1;GrainFrame result{};const int status=readable_grain_process(s,b,g,input+2*i,varying?varying+i:constant,&result,math);if(status)return status;output[2*i]=result.output[0];output[2*i+1]=result.output[1];}return 0;
}
