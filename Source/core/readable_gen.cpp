#include "readable_gen.hpp"
#include "positive_power_numeric.hpp"
#include <cmath>
#include <cerrno>
#include <climits>
namespace lf_gen {
static float clip01(float x) noexcept {return x<=0.f?0.f:x<1.f?x:1.f;}
static float random_unit(std::uint32_t seed) noexcept {return static_cast<float>(seed&0x7fffffffu)*0x1p-31f;}
static float power_value(float x,float y,Globals& g,Power fn) noexcept {
    if(y==0.f)return 1.f;
    int error=0;float value;
    if(fn)value=fn(x,y,&error);
    else {
        lf_power_numeric::Result assessed;
        if(lf_power_numeric::evaluate(x,y,assessed)){value=assessed.value;error=assessed.new_error;}
        else {const int saved=errno;errno=0;value=std::pow(x,y);error=errno;errno=saved;}
    }
    if(error)g.math_error=error;
    return value;
}
static std::int32_t cubic_trunc_saturated(float value) noexcept {
    if(std::isnan(value))return 0;
    if(value>=2147483648.f)return INT32_MAX;
    if(value< -2147483648.f)return INT32_MIN;
    return static_cast<std::int32_t>(value);
}
static float cubic(const float* ring,float position) noexcept {
    const auto index=static_cast<std::uint32_t>(cubic_trunc_saturated(position));
    const float t=position-std::trunc(position);
    const float a=ring[(index-1u)&32767u],b=ring[index&32767u],c=ring[(index+1u)&32767u],d=ring[(index+2u)&32767u];
    float q=c+c;q=std::fma(-b,2.5f,q);q=a+q;q=std::fma(-d,.5f,q);
    float r=(b-c)*1.5f;r=std::fma(d-a,.5f,r);
    q=std::fma(t,r,q);q=t*q;q=std::fma(c-a,.5f,q);
    return std::fma(t,q,b);
}
Frame process(State& s,Globals& g,float* left_ring,float* right_ring,const Params& p,float left,float right,Cosine cosine,Power power) noexcept {
    s.depth=std::fma(p.modify-s.depth,.001f,s.depth);
    const double old_stop=s.tape_stop;
    const float available=static_cast<float>(1.-old_stop);
    const float scaled_rate=available*p.actual_phase_rate;
    const float frequency=scaled_rate*15625.f;
    const float noise_depth=std::fmax(std::fma(s.depth,6.f,-5.f)*256.f,0.f);
    const double stop_step=static_cast<double>((p.base_phase_rate*p.mode_rate_factor)*p.shared_rate_factor);
    g.last_tape_stop_step=stop_step;
    const std::uint32_t index=p.write_index&32767u;
    left_ring[index]=left;right_ring[index]=right;
    motion_step(s.motion[0],s.motion[1],g.seed,frequency,scaled_rate,cosine);
    const float base_depth=s.depth*256.f;
    const float alt=std::fmin(p.alt*1.5f,1.f);
    float drive=std::fma(-alt,.2f,.99f);
    const float inverted=1.f-alt;
    drive*=std::fma(-inverted,inverted*inverted,1.f);
    const float phase_step=(p.base_phase_rate*28.f)*available;
    float phase=std::fma(std::fma(alt,.85f,.15f),phase_step,s.uniform_phase);
    s.uniform_phase=phase;
    float random_next=s.next_random,random_old=s.old_random;
    if(phase>=1.f){
        phase-=1.f;s.uniform_phase=phase;
        const std::uint32_t first=g.seed*16807u;
        g.seed*=0x10d63af1u;
        const std::uint32_t third=g.seed*16807u;
        random_old=random_next;s.old_random=random_old;
        random_next=random_unit(first);s.next_random=random_next;
        const float exponent=std::fma(alt,3.f,1.f);
        const float shape=alt*50.f;
        s.old_value[0]=s.value[0];s.old_shape[0]=s.shape[0];s.shape[0]=shape;
        const float new_left=power_value(random_unit(g.seed),exponent,g,power);
        g.seed*=0x10d63af1u;s.value[0]=new_left;
        s.old_value[1]=s.value[1];s.old_shape[1]=s.shape[1];s.shape[1]=shape;
        s.value[1]=power_value(random_unit(third),exponent,g,power);
        if(random_unit(g.seed)<=p.alt*.01f){
            g.seed=third*0x10d63af1u;
            const float lag_random=random_unit(g.seed*16807u);
            g.seed*=0x10d63af1u;
            s.lag_target=(s.depth*p.alt)*std::fma(static_cast<float>(g.seed&0x7fffffffu),0x1p-19f,256.f);
            const double rr=static_cast<double>(lag_random)*static_cast<double>(lag_random);
            s.lag_alpha=static_cast<float>(std::fma(rr,.004,.0001));
        }else s.lag_target=0.f;
    }
    const float exponent=std::fma(s.shape[0]-s.old_shape[0],phase,s.old_shape[0]);
    const float power_left=power_value(std::fma(s.old_value[0]-s.value[0],phase,1.f-s.old_value[0]),exponent,g,power);
    const float random_amount=std::fma(random_next-random_old,phase,random_old);
    g.seed*=16807u;
    for(int i=0;i<4;++i){
        const float previous=i?s.lag[i-1]:s.lag_target;
        s.lag[i]=std::fma(previous-s.lag[i],s.lag_alpha,s.lag[i]);
    }
    s.noise[0]=std::fma(std::fma(static_cast<float>(g.seed&0x7fffffffu),0x1p-31f,-s.noise[0]),.01f,s.noise[0]);
    s.noise[1]=std::fma(s.noise[0]-s.noise[1],.01f,s.noise[1]);
    const float osc_step=std::fma(available,.008f,.00001f);
    s.osc_x=std::fma(s.osc_y,osc_step,s.osc_x);
    s.osc_y=std::fma(-s.osc_x,osc_step,s.osc_y);
    const float lag_noise=std::fma(noise_depth,s.noise[1],s.lag[3]);
    const float random_depth=s.depth*7.5f;
    float left_offset=std::fma(std::fma(s.osc_x,random_amount,1.f),random_depth,0.f);
    left_offset=std::fma(s.motion[0].output+1.f,base_depth,left_offset);
    left_offset=lag_noise+left_offset;
    float right_offset=left_offset,power_right=power_left;
    if(static_cast<std::int32_t>(p.spread)!=0){
        power_right=power_value(std::fma(s.old_value[1]-s.value[1],phase,1.f-s.old_value[1]),exponent,g,power);
        float motion=(s.motion[1].output+1.f)*base_depth;
        motion=std::fma(std::fma(s.osc_y,random_amount,1.f),random_depth,motion);
        right_offset=lag_noise+motion;
    }
    float base_left=static_cast<float>(index)-left_offset;
    if(base_left<0.f)base_left+=32768.f;
    float base_right=static_cast<float>(index)-right_offset;
    if(base_right<0.f)base_right+=32768.f;
    const std::uint32_t old_hold=s.previous_hold;s.previous_hold=p.hold;
    if(old_hold!=p.hold&&p.hold==0)s.rearm=1;
    if(s.rearm){
        const float previous=s.restart_fade;s.restart_fade=previous-.001f;
        if(!(previous>.001f)){
            float offset=static_cast<float>((old_stop*old_stop*.5)/stop_step);
            offset=offset<=0.f?-offset:32768.f-offset;
            s.rearm=0;s.stop_offset=offset;s.restart_fade=0.f;
        }
    }else s.restart_fade+=.001f;
    if(s.restart_fade>0.f){if(s.restart_fade>=1.f)s.restart_fade=1.f;}
    else s.restart_fade=0.f;
    double speed=old_stop+(p.hold?stop_step:-stop_step);
    float delayed_left,delayed_right;bool stopped;
    if(speed<=0.){
        s.tape_stop=0.;stopped=false;
        if(s.stop_offset>32768.f)s.stop_offset-=32768.f;
        if(s.stop_offset>100.f){s.stop_offset=0.f;delayed_left=base_left;delayed_right=base_right;}
        else {delayed_left=base_left-s.stop_offset;delayed_right=base_right-s.stop_offset;}
        speed=0.;
    }else{
        if(speed>=1.)speed=1.;s.tape_stop=speed;stopped=true;
        const float next=static_cast<float>(static_cast<double>(s.stop_offset)+speed);
        if(next>32768.f){
            s.stop_offset=next-32768.f;
            const float correction=32768.f-next;
            delayed_left=correction+base_left;delayed_right=correction+base_right;
        }else{s.stop_offset=next;delayed_left=base_left-next;delayed_right=base_right-next;}
    }
    delayed_left=delayed_left<1.f?delayed_left+32767.f:delayed_left-1.f;
    delayed_right=delayed_right<1.f?delayed_right+32767.f:delayed_right-1.f;
    s.crossfade_right=clip01(s.crossfade_right+((std::fabs(base_right-delayed_right)<4096.f&&stopped)?-0x1p-12f:0x1p-12f));
    s.crossfade_left=clip01(s.crossfade_left+((std::fabs(base_left-delayed_left)<4096.f&&stopped)?-0x1p-12f:0x1p-12f));
    s.rolloff_envelope=clip01(s.rolloff_envelope+(speed>=.969482421875?-.001f:.001f));
    const float tape_gain=s.rolloff_envelope*s.restart_fade;
    const float other_left=delayed_left<4096.f?delayed_left+28672.f:delayed_left-4096.f;
    const float other_right=delayed_right<4096.f?delayed_right+28672.f:delayed_right-4096.f;
    const float lbase=cubic(left_ring,delayed_left),rbase=cubic(right_ring,delayed_right);
    float lvalue=cubic(left_ring,other_left),rvalue=cubic(right_ring,other_right);
    lvalue=std::fma(lbase-lvalue,s.crossfade_left,lvalue);
    rvalue=std::fma(rbase-rvalue,s.crossfade_right,rvalue);
    const float lg=std::fma(-power_left,drive,1.f),rg=std::fma(-drive,power_right,1.f);
    s.readout[0][0]=std::fma(lg,std::fma(lvalue,tape_gain,-s.readout[0][0]),s.readout[0][0]);
    s.readout[0][1]=std::fma(lg,s.readout[0][0]-s.readout[0][1],s.readout[0][1]);
    s.readout[1][0]=std::fma(rg,std::fma(rvalue,tape_gain,-s.readout[1][0]),s.readout[1][0]);
    s.readout[1][1]=std::fma(rg,s.readout[1][0]-s.readout[1][1],s.readout[1][1]);
    return {s.readout[0][1],s.readout[1][1]};
}
}
extern "C" unsigned lf_gen_state_bytes(){return sizeof(lf_gen::State);}
extern "C" void lf_gen_process(lf_gen::State* s,lf_gen::Globals* g,float* l,float* r,const lf_gen::Params* p,float il,float ir,lf_gen::Frame* f,lf_gen::Cosine c,lf_gen::Power pw){
    if(s&&g&&l&&r&&p&&f)*f=lf_gen::process(*s,*g,l,r,*p,il,ir,c,pw);
}
