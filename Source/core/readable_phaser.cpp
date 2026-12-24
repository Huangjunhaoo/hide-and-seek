#include "readable_phaser.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace {
constexpr float envelope_rate=.0010000000474974513f,attenuation_rate=.004999999888241291f;
constexpr float stage_rate=.003000000026077032f;
float modulation_coefficient(float phase,double range) {
    const float bipolar=std::fma(phase,2.f,-1.f);
    const float curvature=std::fma(-std::fabs(bipolar),2.f,3.f);
    const float squared=bipolar*bipolar;
    const float folded=std::fabs(std::fma(curvature,squared+squared,-1.f));
    return float(std::fma(double(folded),range,.5499999523162842));
}
float limiter(PhaserChannelState& state,const PhaserLimiterParameters& p,float input,const PhaserMath& math) {
    state.mean_square=std::fma(std::fma(input,input,-state.mean_square),envelope_rate,state.mean_square);
    const float rms=math.sqrt_fn?math.sqrt_fn(state.mean_square):std::sqrt(state.mean_square);
    const float target=rms>p.threshold?std::fma(rms-p.threshold,p.slope,p.threshold)/rms:1.f;
    const float rate=state.limiter_gain>target?attenuation_rate:envelope_rate;
    state.limiter_gain=std::fma(target-state.limiter_gain,rate,state.limiter_gain);
    return state.limiter_gain;
}
float stage_transition(PhaserState& s,uint32_t requested,float compensation) {
    if(s.active_stages!=requested) {
        if(s.stage_fade>=stage_rate) {
            s.stage_fade=s.stage_fade-stage_rate;
            return (s.stage_fade*128.f)*compensation;
        }
        s.active_stages=requested;s.stage_fade=0.f;return 0.f;
    }
    if(s.stage_fade<.996999979019165f) {
        s.stage_fade=s.stage_fade+stage_rate;
        return (s.stage_fade*128.f)*compensation;
    }
    s.stage_fade=1.f;return compensation*128.f;
}
bool buffers_valid(const PhaserBuffers& b) {
    if(!b.channel[0]||!b.channel[1])return false;
    const uintptr_t a=reinterpret_cast<uintptr_t>(b.channel[0]),z=reinterpret_cast<uintptr_t>(b.channel[1]);
    return a+sizeof(float)*64<=z||z+sizeof(float)*64<=a;
}
bool parameters_valid(const PhaserParameters& p) {
    if(!(p.pole_amount>=0.f&&p.pole_amount<=1.f&&p.resonance>=0.f&&p.resonance<=1.f&&p.phase_cycles>=0.f&&p.phase_cycles<=1.f)||p.spread>1)return false;
    for(const auto& e:p.limiter)if(!(e.threshold>=0.f&&std::isfinite(e.threshold)&&e.slope>=0.f&&e.slope<=1.f&&std::isfinite(e.ratio)))return false;
    return true;
}
bool state_valid(const PhaserState& s,const PhaserBuffers& b) {
    if(s.active_stages>64||!(s.stage_fade>=0.f&&s.stage_fade<=1.003001f))return false;
    for(const auto& c:s.channel)if(!(std::isfinite(c.feedback_carry)&&c.mean_square>=0.f&&std::isfinite(c.mean_square)&&c.limiter_gain>=0.f&&c.limiter_gain<=2.f))return false;
    for(uint32_t channel=0;channel<2;++channel)for(uint32_t i=0;i<64;++i)if(!std::isfinite(b.channel[channel][i]))return false;
    return true;
}
}
void phaser_reset(PhaserState& s,const PhaserBuffers& b) {s=PhaserState{};for(auto* channel:b.channel)std::fill_n(channel,64,0.f);}
void phaser_state_related_initialize(PhaserState& s,const PhaserBuffers& b,PhaserParameters& p) {
    phaser_reset(s,b);
    p.limiter[0]=PhaserLimiterParameters{};p.limiter[1]=PhaserLimiterParameters{};
}
void phaser_mode4_preserve(PhaserState&,const PhaserBuffers&) {}
void phaser_process(PhaserState& s,const PhaserBuffers& b,const float input[2],const PhaserParameters& p,PhaserFrame& out,const PhaserMath& math) {
    const uint32_t stages=s.active_stages;
    const float count_scale=std::fma(2.f-float(stages),.016129031777381897f,1.f);
    const float width=std::fma(count_scale,.4000000059604645f,.6000000238418579f);
    const double range=double(width)*.4000000059604645;
    out.coefficient[0]=modulation_coefficient(p.phase_cycles,range);
    float shifted=p.phase_cycles;
    if(p.spread) {shifted=std::fma(float(p.spread),.25f,shifted);shifted=shifted-std::trunc(shifted);}
    out.coefficient[1]=p.spread?modulation_coefficient(shifted,range):out.coefficient[0];
    const float squared=p.pole_amount*p.pole_amount;
    const uint32_t requested=uint32_t(int32_t(squared*62.f)+2);
    const float unresonant=1.f-p.resonance;
    out.feedback=float(double(std::fma(-unresonant,unresonant,1.f))*.95);
    // Preserve the original operation order in the two input accumulators.
    float signal[2]={std::fma(input[0],.0078125f,out.feedback*s.channel[0].feedback_carry),
                     std::fma(out.feedback,s.channel[1].feedback_carry,input[1]*.0078125f)};
    signal[0]=signal[0]*128.f;signal[1]=signal[1]*128.f;
    out.limiter_gain[0]=limiter(s.channel[0],p.limiter[0],signal[0],math);
    signal[0]=signal[0]*.0078125f;
    out.limiter_gain[1]=limiter(s.channel[1],p.limiter[1],signal[1],math);
    signal[0]=out.limiter_gain[0]*signal[0];
    signal[1]=(signal[1]*.0078125f)*out.limiter_gain[1];
    out.output_scale=stage_transition(s,requested,std::fma(-out.feedback,.5f,1.f));
    for(uint32_t stage=0;stage<stages;++stage) {
        const float previous[2]={b.channel[0][stage],b.channel[1][stage]};
        const float feed[2]={std::fma(out.coefficient[0],previous[0],signal[0]),std::fma(out.coefficient[1],previous[1],signal[1])};
        b.channel[0][stage]=feed[0];b.channel[1][stage]=feed[1];
        signal[0]=std::fma(feed[0],-out.coefficient[0],previous[0]);
        signal[1]=std::fma(feed[1],-out.coefficient[1],previous[1]);
    }
    for(uint32_t channel=0;channel<2;++channel) {s.channel[channel].feedback_carry=signal[channel];out.output[channel]=signal[channel]*out.output_scale;}
    out.processed_stages=stages;out.requested_stages=requested;
}
extern "C" uint32_t readable_phaser_state_size(){return sizeof(PhaserState);}
extern "C" uint32_t readable_phaser_parameters_size(){return sizeof(PhaserParameters);}
extern "C" uint32_t readable_phaser_frame_size(){return sizeof(PhaserFrame);}
extern "C" uint32_t readable_phaser_buffers_size(){return sizeof(PhaserBuffers);}
extern "C" int readable_phaser_reset(PhaserState* s,const PhaserBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;phaser_reset(*s,*b);return 0;}
extern "C" int readable_phaser_state_related_initialize(PhaserState* s,const PhaserBuffers* b,PhaserParameters* p){if(!s||!b||!p||!buffers_valid(*b))return -1;phaser_state_related_initialize(*s,*b,*p);return 0;}
extern "C" int readable_phaser_mode4_preserve(PhaserState* s,const PhaserBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;phaser_mode4_preserve(*s,*b);return 0;}
extern "C" int readable_phaser_process(PhaserState* s,const PhaserBuffers* b,const float* input,const PhaserParameters* p,PhaserFrame* out,const PhaserMath* math) {
    if(!s||!b||!input||!p||!out||!buffers_valid(*b)||!parameters_valid(*p)||!state_valid(*s,*b)||!std::isfinite(input[0])||!std::isfinite(input[1])||std::fabs(input[0])>16.f||std::fabs(input[1])>16.f)return -1;
    const float sample[2]={input[0],input[1]};phaser_process(*s,*b,sample,*p,*out,math?*math:PhaserMath{});return 0;
}
extern "C" int readable_phaser_process_block(PhaserState* s,const PhaserBuffers* b,const float* input,const PhaserParameters* varying,const PhaserParameters* constant,float* output,uint32_t frames,const PhaserMath* math) {
    if(frames==0)return 0;
    if(!input||!output||(!varying&&!constant))return -1;
    for(uint32_t frame=0;frame<frames;++frame) {
        const float sample[2]={input[frame*2],input[frame*2+1]};PhaserFrame result{};
        const int status=readable_phaser_process(s,b,sample,varying?varying+frame:constant,&result,math);
        if(status)return status;output[frame*2]=result.output[0];output[frame*2+1]=result.output[1];
    }
    return 0;
}
