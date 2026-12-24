#include "readable_common_math.hpp"
#include "readable_glue_stream.hpp"
#include <algorithm>
#include <cmath>

static float clamp_unit(float x) { return x<=0.f?0.f:x>=1.f?1.f:x; }
static float exp_value(float x,const GlueStreamMath& m) { return m.exp_fn?m.exp_fn(x):lostfound_common_math::default_audio_exp(x); }

void glue_stream_control_step(GlueStreamState& s,float target) {
    s.target_glue=target;
    s.glue=std::fma(target-s.glue,0.003000000026077032f,s.glue);
    const float signed_t=std::fmin(std::fma(s.glue,2.f,-1.f),1.f);
    auto& p=s.magnetic_parameters;
    p.pinning_k=0.47874999046325684f;
    p.feedback_q=0.0015999999595806003f;
    p.dt=3.199999991920777e-5f;
    p.reference_rate=31250.f;
    if(signed_t<0.f) {
        s.saturation_amount=0.f;
        p.Ms=1.5f;
        s.a=0.49833887815475464f;
        s.c=0.9900000095367432f;
        s.N=3.009999990463257f;
        p.inverse_a=2.006666660308838f;
        p.one_minus_c=0.009999990463256836f;
        p.cN=2.9799001216888428f;
    } else {
        s.saturation_amount=signed_t;
        const float square_argument=std::fma(-signed_t,0.9900000095367432f,1.f);
        const float nominal_N=std::fma(signed_t+1.f,3.f,0.009999999776482582f);
        p.Ms=1.5f-signed_t;
        s.a=p.Ms/nominal_N;
        p.inverse_a=1.f/s.a;
        s.N=p.Ms*p.inverse_a;
        s.c=float(std::sqrt(double(square_argument))-double(0.009999999776482582f));
        p.one_minus_c=1.f-s.c;
        p.cN=s.c*s.N;
    }
    p.q_cN=p.feedback_q*p.cN;
    p.saturation_amount=s.saturation_amount;
    const float v=std::fmin(s.glue*3.f,1.f);
    const float one_minus_v=1.f-v;
    s.compression_A=one_minus_v*one_minus_v;
    s.compression_strength=1.f-s.compression_A;
}

static void detector_step(GlueDetectorState& d,float x,float threshold,const GlueStreamMath& math) {
    const float square=x*x;
    const float outgoing=d.ring[d.index];
    d.ring[d.index]=square;
    d.sum=(d.sum-outgoing)+square;
    d.rms=std::sqrt(d.sum*0.00390625f);
    d.index=(d.index+1u)&255u;
    const float level_input=d.sum>=2.5599998737611124e-14f?d.rms:9.99999993922529e-9f;
    int exponent=0;
    const float mantissa=std::frexp(level_input,&exponent);
    float p=std::fma(mantissa,1.2314958572387695f,-4.11852502822876f);
    p=std::fma(mantissa,p,6.021970272064209f);
    d.level=std::fma(mantissa,p,float(exponent)-3.1339645385742188f)*6.020600318908691f;
    if(threshold<d.level) {
        const float target=exp_value((threshold-d.level)*0.11225102841854095f,math);
        d.gain=std::fma(target-d.gain,0.9968051314353943f,d.gain);
    } else d.gain=std::fma(1.f-d.gain,0.999360203742981f,d.gain);
}

void glue_stream_bus_step(GlueStreamState& s,const float bus[2],float output[2],const GlueStreamMath& math) {
    float magnetic[2];
    for(int c=0;c<2;++c) magnetic[c]=glue_magnetic_step(bus[c],s.magnetic[c],s.magnetic_parameters,math.tanh_fn);
    s.saturation_fade=clamp_unit(s.saturation_fade+(s.compression_A>0.f?-0.0010000000474974513f:0.0010000000474974513f));
    float detector_input[2];
    for(int c=0;c<2;++c) {
        if(s.saturation_fade==0.f) detector_input[c]=bus[c];
        else if(s.saturation_fade==1.f) detector_input[c]=magnetic[c];
        else detector_input[c]=std::fma(s.saturation_fade,magnetic[c]-bus[c],bus[c]);
    }
    const float threshold=s.compression_strength*-40.f;
    for(int c=0;c<2;++c) detector_step(s.detector[c],detector_input[c],threshold,math);
    s.compression_fade=clamp_unit(s.compression_fade+(s.compression_A>=0.9700000286102295f?-0.0010000000474974513f:0.0010000000474974513f));
    if(s.compression_fade==0.f) {
        output[0]=bus[0];output[1]=bus[1];
    } else {
        const float makeup=exp_value((s.compression_strength*s.compression_strength)*1.6118096113204956f,math);
        for(int c=0;c<2;++c) {
            const float gained=(s.detector[c].gain*detector_input[c])*makeup;
            output[c]=s.compression_fade==1.f?gained:std::fma(s.compression_fade,gained-bus[c],bus[c]);
        }
    }
}

void glue_stream_process(GlueStreamState& s,const float bus[2],float target,float output[2],const GlueStreamMath& math) {
    glue_stream_control_step(s,target);
    glue_stream_bus_step(s,bus,output,math);
}

extern "C" void readable_glue_stream_reset(GlueStreamState* s) { *s=GlueStreamState{}; }
extern "C" void readable_glue_stream_control(GlueStreamState* s,float t) { glue_stream_control_step(*s,t); }
extern "C" void readable_glue_stream_bus(GlueStreamState* s,const float* b,float* o,const GlueStreamMath* m) { glue_stream_bus_step(*s,b,o,m?*m:GlueStreamMath{}); }
extern "C" void readable_glue_stream_process(GlueStreamState* s,const float* b,float t,float* o,const GlueStreamMath* m) { glue_stream_process(*s,b,t,o,m?*m:GlueStreamMath{}); }
extern "C" void readable_glue_stream_process_block(GlueStreamState* s,const float* b,const float* ts,float t,float* o,uint32_t frames,const GlueStreamMath* m) {
    const GlueStreamMath math=m?*m:GlueStreamMath{};
    for(uint32_t n=0;n<frames;++n) glue_stream_process(*s,b+2*n,ts?ts[n]:t,o+2*n,math);
}
