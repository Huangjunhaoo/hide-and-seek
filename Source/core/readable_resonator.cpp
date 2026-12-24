#include "readable_common_math.hpp"
#include "readable_resonator.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace {
constexpr float sixth=.1666666716337204f,env_rate=.0010000000474974513f,gain_attack=.004999999888241291f;
// Preserve the image's four-point weight and accumulator rounding order.
void lagrange_weights(float phase,float w[4]) {
    const float back=phase-2.f,front=phase+1.f,negative_product=-(front*phase);
    w[3]=((phase*sixth)*(1.f-phase))*back;
    w[1]=(back*.5f)*negative_product;
    w[0]=((1.f-phase)*sixth)*negative_product;
    w[2]=((back*front)*.5f)*(phase-1.f);
}
float weighted(const float h[4],const float w[4]) {
    float x=h[1]*w[1];x=std::fma(h[2],w[2],x);x=std::fma(h[3],w[3],x);return std::fma(h[0],w[0],x);
}
float cubic(const float* ring,uint32_t index,float fraction,uint32_t mask) {
    const float before=ring[(index-1)&mask],at=ring[index],after=ring[(index+1)&mask],far=ring[(index+2)&mask];
    float middle=std::fma(-at,2.5f,before);middle=std::fma(after,2.f,middle);middle=std::fma(-far,.5f,middle);
    float curvature=(at-after)*1.5f;curvature=std::fma(far-before,.5f,curvature);
    middle=std::fma(fraction,curvature,middle);middle=fraction*middle;middle=std::fma(after-before,.5f,middle);
    return std::fma(fraction,middle,at);
}
float limit(ResonatorLimiterState& s,const ResonatorLimiterParameters& p,float squared,const ResonatorMath& math) {
    s.mean_square=std::fma(squared-s.mean_square,env_rate,s.mean_square);
    const float rms=math.sqrt_fn?math.sqrt_fn(s.mean_square):std::sqrt(s.mean_square);
    const float target=rms>p.threshold?std::fma(rms-p.threshold,p.slope,p.threshold)/rms:1.f;
    // Actual VSELGT selects the fast rate; the automatic decompile mislabels it.
    s.gain=std::fma(target-s.gain,s.gain>target?gain_attack:env_rate,s.gain);return s.gain;
}
float clip(float input,float squared){return ((squared+27.f)*input)/std::fma(squared,9.f,27.f);}
void capture(ResonatorAnalysisState& a,const ResonatorBuffers& b,float input,const ResonatorParameters& p,ResonatorFrame& out) {
    a.lowpass=std::fma(input-a.lowpass,.1674034595489502f,a.lowpass);float signal=a.lowpass;
    for(uint32_t i=0;i<p.analysis_stage_count;++i) {
        const auto& c=p.analysis_coefficient[i];const float previous=a.previous_one[i],older=a.previous_two[i];
        float next=older*c.feedback_two;next=std::fma(c.feedback_one,previous,next);next=next+signal;
        a.last_intermediate[i]=next;signal=(next+std::fma(previous,2.f,older))*c.gain;
        a.previous_two[i]=previous;a.previous_one[i]=next;
    }
    const float oldest=a.history[0],center=a.history[1],newer=a.history[2],newest=a.history[3];
    float phase=a.phase;
    if(phase<1.f) {
        float curvature=center*1.5f;curvature=std::fma(oldest,-.5f,curvature);curvature=std::fma(newest,.5f,curvature);curvature=std::fma(-newer,1.5f,curvature);
        float middle=std::fma(newer,2.f,oldest);middle=std::fma(-center,2.5f,middle);middle=std::fma(-newest,.5f,middle);
        const float derivative=std::fma(oldest,-.5f,newer*.5f);float interpolation=0.f;
        // The image starts interpolation at zero, independently of stored phase.
        bool repeat;do {
            const float inner=std::fma(curvature,interpolation,middle);const float slope=std::fma(inner,interpolation,derivative);
            b.analysis[a.write_index]=std::fma(slope,interpolation,center);a.write_index=(a.write_index+1)&4095;
            interpolation=interpolation+6.9264068603515625f;const float previous=phase;phase=phase+6.9264068603515625f;
            repeat=previous < -5.9264068603515625f;++out.analysis_writes;
        }while(repeat);
    }
    a.history[0]=center;a.history[1]=newer;a.history[2]=newest;a.history[3]=signal;a.phase=phase-1.f;a.used_this_frame=1;out.captured=1;
}
bool buffers_valid(const ResonatorBuffers& b) {
    if(!b.main[0]||!b.main[1]||!b.analysis)return false;
    const uintptr_t base[3]={reinterpret_cast<uintptr_t>(b.main[0]),reinterpret_cast<uintptr_t>(b.main[1]),reinterpret_cast<uintptr_t>(b.analysis)};
    const uintptr_t size[3]={32768*sizeof(float),32768*sizeof(float),4096*sizeof(float)};
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j)if(!(base[i]+size[i]<=base[j]||base[j]+size[j]<=base[i]))return false;return true;
}
bool unit(float x){return x>=0.f&&x<=1.f;}
bool finite(float x){return std::isfinite(x);}
bool valid(const ResonatorState& s,const ResonatorTargets& t,const ResonatorAnalysisState& a,const ResonatorParameters& p) {
    if(!unit(p.modify)||!unit(p.alt)||!unit(p.time)||!unit(p.hold)||!unit(p.wrapper_gate)||!unit(p.configuration_gate)||!unit(p.shared_transition)||!unit(p.clip_blend)||!(p.onset_rate>=0.f&&p.onset_rate<=.5f)||!finite(p.common_slew)||p.spread>1||p.analysis_stage_count>32)return false;
    if(!(s.octave>=0.f&&s.octave<=2.f&&s.phase>=-4.f&&s.phase<=2.f)||s.write_index>=32768||a.write_index>=4096||a.used_this_frame>1||!(a.phase>=-16.f&&a.phase<=6.926407f))return false;
    for(unsigned i=0;i<12;++i) {
        const auto& v=s.voice[i];if(!unit(v.activity)||!(v.delay>=0.f&&v.delay<=16383.f)||!(t.desired_delay[i]>=0.f&&t.desired_delay[i]<=16383.f)||!(t.active[i]==0.f||t.active[i]==1.f)||p.voice_offset[i]>=32768)return false;
        for(unsigned c=0;c<2;++c){const auto& l=p.limiter[c][i];const auto& z=v.limiter[c];if(!(l.threshold>=0.f&&finite(l.threshold)&&unit(l.slope)&&finite(l.ratio)&&z.gain>=0.f&&z.gain<=2.f&&z.mean_square>=0.f&&finite(z.mean_square)&&finite(v.carry[c])))return false;for(float x:v.read_filter[c])if(!finite(x))return false;}
    }
    for(unsigned c=0;c<2;++c){for(float x:s.input_history[c])if(!finite(x))return false;for(float x:s.output_history[c])if(!finite(x))return false;for(float x:s.dc[c])if(!finite(x))return false;if(!finite(s.last_internal_output[c]))return false;}
    if(!finite(a.lowpass))return false;for(float x:a.history)if(!finite(x))return false;
    for(unsigned i=0;i<p.analysis_stage_count;++i){const auto& c=p.analysis_coefficient[i];if(!finite(c.gain)||!finite(c.feedback_one)||!finite(c.feedback_two)||!finite(a.previous_one[i])||!finite(a.previous_two[i]))return false;}return true;
}
}
void resonator_reset(ResonatorState& s,ResonatorTargets& t,ResonatorAnalysisState& a,const ResonatorBuffers& b) {s=ResonatorState{};t=ResonatorTargets{};a=ResonatorAnalysisState{};for(auto* ring:b.main)std::fill_n(ring,32768,0.f);std::fill_n(b.analysis,4096,0.f);}
void resonator_mode9_initialize(ResonatorState& s,ResonatorTargets& t,ResonatorParameters& p) {
    for(unsigned i=0;i<12;++i){auto& v=s.voice[i];v.activity=0.f;t.active[i]=0.f;for(unsigned c=0;c<2;++c){std::fill_n(v.read_filter[c],4,0.f);v.limiter[c]=ResonatorLimiterState{};p.limiter[c][i]=ResonatorLimiterParameters{};}}
    for(unsigned c=0;c<2;++c){std::fill_n(s.input_history[c],4,0.f);std::fill_n(s.output_history[c],4,0.f);std::fill_n(s.dc[c],2,0.f);s.last_internal_output[c]=0.f;}
}
void resonator_process(ResonatorState& s,ResonatorTargets& targets,ResonatorAnalysisState& a,const ResonatorBuffers& b,const float input[2],const ResonatorParameters& p,ResonatorFrame& out,const ResonatorMath& math) {
    out=ResonatorFrame{};
    out.activity_step=p.time<.009999999776482582f?.006000000052154064f:p.onset_rate+p.onset_rate;
    const float unmodified=1.f-p.modify;const float signed_modified=p.modify-1.f;
    out.read_lowpass=std::fmin(std::fma(unmodified,signed_modified,1.0010000467300415f),1.f);
    const float amount=std::fma(unmodified,signed_modified,1.f);
    constexpr float octave_table[4]={2.f,1.f,.5f,.5f};const float target=octave_table[int32_t(p.alt*3.f)];
    s.octave=std::fma(target-s.octave,.0003000000142492354f,s.octave);out.shared_slew=p.common_slew/s.octave;
    if(p.wrapper_gate==0.f){for(unsigned i=0;i<12;++i){s.voice[i].activity=std::fmax(s.voice[i].activity-out.activity_step,0.f);targets.active[i]=0.f;}}
    else if(a.used_this_frame!=1)capture(a,b,input[0],p,out);
    const bool frozen=p.hold>0.f||p.configuration_gate==0.f;
    const float exp_argument=(s.octave*s.octave)*-.02020268701016903f;
    const float base=math.exp_fn?math.exp_fn(exp_argument):lostfound_common_math::default_audio_exp(exp_argument);
    const float added=(1.f-base)*amount;out.feedback=std::fma(-added,p.shared_transition,base+added);
    float phase=s.phase;
    if(phase>=1.f)phase=phase-1.f;
    else {
        do {
            float weights[4];lagrange_weights(phase,weights);
            const float fresh[2]={weighted(s.input_history[0],weights),weighted(s.input_history[1],weights)};
            s.write_index=(s.write_index+1)&32767;uint32_t voice_write=s.write_index;
            float sum[2]={0.f,0.f};float left_weight=p.spread?.0416666679084301f:.0833333358168602f,right_weight=.0833333358168602f;
            for(unsigned i=0;i<12;++i) {
                auto& v=s.voice[i];const bool active=targets.active[i]==1.f;
                if(!frozen) {
                    if(active&&v.delay!=targets.desired_delay[i])v.delay=v.delay>targets.desired_delay[i]?std::fmax(v.delay-.009999999776482582f,targets.desired_delay[i]):std::fmin(v.delay+.009999999776482582f,targets.desired_delay[i]);
                    v.activity=std::fmin(std::fmax(v.activity+(active?out.activity_step:-out.activity_step),0.f),1.f);
                }
                const float scaled_feedback=std::fma(active?1.f:0.f,.019999999552965164f,.9800000190734863f)*out.feedback;
                const float square[2]={v.carry[0]*v.carry[0],v.carry[1]*v.carry[1]};
                const float clipped[2]={clip(v.carry[0],square[0]),clip(v.carry[1],square[1])};
                const float gain[2]={limit(v.limiter[0],p.limiter[0][i],square[0],math),limit(v.limiter[1],p.limiter[1][i],square[1],math)};
                const float compressed_left=v.carry[0]*gain[0];
                const float blend_left=std::fma(p.clip_blend,clipped[0]-compressed_left,compressed_left);
                float blend_right=std::fma(-v.carry[1],gain[1],clipped[1]);blend_right=p.clip_blend*blend_right;blend_right=std::fma(v.carry[1],gain[1],blend_right);
                b.main[0][voice_write]=std::fma(fresh[0],v.activity,scaled_feedback*blend_left);
                b.main[1][voice_write]=std::fma(fresh[1],v.activity,scaled_feedback*blend_right);
                const float delay=s.octave*v.delay;const int32_t whole=int32_t(delay);const uint32_t read=(voice_write-uint32_t(whole))&32767;
                const float fraction=(1.f-delay)+std::trunc(delay);const float value[2]={cubic(b.main[0],read,fraction,32767),cubic(b.main[1],read,fraction,32767)};
                voice_write=(voice_write-p.voice_offset[i])&32767;
                sum[0]=std::fma(left_weight,value[0],sum[0]);sum[1]=std::fma(right_weight,value[1],sum[1]);
                for(unsigned c=0;c<2;++c){float signal=value[c];for(unsigned pole=0;pole<4;++pole){float& z=v.read_filter[c][pole];z=std::fma(out.read_lowpass,signal-z,z);signal=z;}v.carry[c]=signal;}
                const float previous=left_weight;left_weight=right_weight;right_weight=previous;
            }
            // Append the previous internal output, then commit the newly summed one.
            for(unsigned c=0;c<2;++c){for(unsigned i=0;i<3;++i)s.output_history[c][i]=s.output_history[c][i+1];s.output_history[c][3]=s.last_internal_output[c];s.last_internal_output[c]=sum[c];}
            ++out.internal_ticks;const bool again=phase < -1.f;const float next=phase+2.f;if(!again){phase=phase+1.f;break;}phase=next;
        }while(true);
    }
    s.phase=phase;float weights[4];lagrange_weights(phase*.5f,weights);
    const float scale=(std::fma(-amount,.4000000059604645f,1.f)*12.f)*(p.spread?.25f:.21650636196136475f);
    for(unsigned c=0;c<2;++c) {
        const float raw=weighted(s.output_history[c],weights);const float previous=s.dc[c][0];s.dc[c][0]=raw;
        float dc=std::fma(s.dc[c][1],.9996799826622009f,-previous);dc=dc+raw;s.dc[c][1]=dc;out.output[c]=dc*scale;
        for(unsigned i=3;i>0;--i)s.input_history[c][i]=s.input_history[c][i-1];s.input_history[c][0]=input[c];
    }
}
extern "C" uint32_t readable_resonator_state_size(){return sizeof(ResonatorState);}extern "C" uint32_t readable_resonator_targets_size(){return sizeof(ResonatorTargets);}extern "C" uint32_t readable_resonator_analysis_size(){return sizeof(ResonatorAnalysisState);}extern "C" uint32_t readable_resonator_parameters_size(){return sizeof(ResonatorParameters);}extern "C" uint32_t readable_resonator_frame_size(){return sizeof(ResonatorFrame);}extern "C" uint32_t readable_resonator_buffers_size(){return sizeof(ResonatorBuffers);}
extern "C" int readable_resonator_reset(ResonatorState* s,ResonatorTargets* t,ResonatorAnalysisState* a,const ResonatorBuffers* b){if(!s||!t||!a||!b||!buffers_valid(*b))return -1;resonator_reset(*s,*t,*a,*b);return 0;}
extern "C" int readable_resonator_mode9_initialize(ResonatorState* s,ResonatorTargets* t,ResonatorParameters* p){if(!s||!t||!p)return -1;resonator_mode9_initialize(*s,*t,*p);return 0;}
extern "C" int readable_resonator_process(ResonatorState* s,ResonatorTargets* t,ResonatorAnalysisState* a,const ResonatorBuffers* b,const float* input,const ResonatorParameters* p,ResonatorFrame* out,const ResonatorMath* math){if(!s||!t||!a||!b||!input||!p||!out||!buffers_valid(*b)||!valid(*s,*t,*a,*p)||!finite(input[0])||!finite(input[1])||std::fabs(input[0])>16.f||std::fabs(input[1])>16.f)return -1;const float sample[2]={input[0],input[1]};resonator_process(*s,*t,*a,*b,sample,*p,*out,math?*math:ResonatorMath{});return 0;}
extern "C" int readable_resonator_process_block(ResonatorState* s,ResonatorTargets* t,ResonatorAnalysisState* a,const ResonatorBuffers* b,const float* input,const ResonatorParameters* varying,const ResonatorParameters* constant,float* output,uint32_t frames,const ResonatorMath* math){if(!frames)return 0;if(!input||!output||(!varying&&!constant))return -1;for(uint32_t i=0;i<frames;++i){const float sample[2]={input[i*2],input[i*2+1]};ResonatorFrame frame{};const int status=readable_resonator_process(s,t,a,b,sample,varying?varying+i:constant,&frame,math);if(status)return status;output[i*2]=frame.output[0];output[i*2+1]=frame.output[1];}return 0;}
