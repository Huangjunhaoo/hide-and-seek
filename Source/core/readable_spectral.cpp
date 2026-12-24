#include "readable_spectral.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace lostfound_spectral {
namespace {
float word(std::uint32_t bits) { float value;std::memcpy(&value,&bits,4);return value; }
float phase_polynomial(float ratio) {
    // Finite-domain nine-coefficient original arctangent approximation.
    constexpr std::uint32_t coefficients[]={0xbd0492a5,0x3e0945e7,0xbe32b708,
        0xbca9fceb,0x3e5d693c,0xbb905643,0xbeaa65e5,0xb7c00cc9,0x3f800001};
    float value=word(coefficients[0]);
    for(unsigned i=1;i<9;++i)value=std::fma(ratio,value,word(coefficients[i]));
    return value;
}
float phase_from_ratio(float ratio) {
    const bool negative=ratio<0.f;
    float x=negative ? -ratio : ratio;
    float angle;
    if(x<=1.f)angle=x*phase_polynomial(x);
    else { x=1.f/x;angle=std::fma(-x,phase_polynomial(x),word(0x3fc90fdb)); }
    return negative ? -angle : angle;
}
float reject_dc(float input,float& previous_input,float& previous_output) {
    const float feedback=std::fma(previous_output,.9996799826622009f,-previous_input);
    const float output=feedback+input;
    previous_input=input;previous_output=output;return output;
}
float soft_amplitude(float input) {
    const float square=input*input;
    const float numerator=(square+27.f)*input;
    const float denominator=std::fma(square,9.f,27.f);
    return numerator/denominator;
}
float mask_shape(float fraction) {
    const float triangle=1.f-std::fabs(std::fma(fraction,2.f,-1.f));
    const float square=triangle*triangle;
    return square*std::fma(-triangle,2.f,3.f);
}
}

void hard_reset(State& state,Buffers buffers,Workspace& workspace) {
    state=State{};workspace=Workspace{};
    std::fill(buffers.left,buffers.left+512,0.f);
    std::fill(buffers.right,buffers.right+512,0.f);
}
void mode5_preserve_owned(State&,Buffers,Workspace&) {}
void make_host_tables(Tables& tables) {
    constexpr double pi=3.1415926535897932384626433832795;
    for(unsigned i=0;i<128;++i)tables.window[i]=float(.5*(1.-std::cos(2.*pi*i/128.)));
    for(unsigned i=0;i<513;++i)tables.sine[i]=float(std::sin(2.*pi*i/512.));
}
int phase_approximation(float imaginary,float real,float& result) {
    if(real>0.f) { result=phase_from_ratio(imaginary/real);return 0; }
    if(real<0.f) {
        if(imaginary>0.f)result=phase_from_ratio(imaginary/real)+word(0x40490fdb);
        else if(imaginary<0.f)result=phase_from_ratio(imaginary/real)-word(0x40490fdb);
        else result=word(0x40490fdb);
        return 0;
    }
    if(imaginary>0.f) { result=word(0x3fc90fdb);return 0; }
    if(imaginary<0.f) { result=word(0xbfc90fdb);return 0; }
    return -4; // Preserve destination at (0,0), including both signed zeros.
}
float table_cosine(float angle,const float* sine) {
    const float cycle=std::fma(angle,word(0x3e22f983),.25f);
    int whole=int(cycle);
    if(angle<word(0xbfc90fdb))--whole;
    float scaled=(cycle-float(whole))*512.f;
    unsigned index=unsigned(scaled)&65535;
    float fraction,weight;
    if(index>=512) { scaled=scaled-512.f;index=0;fraction=scaled;weight=1.f-scaled; }
    else { const float integral=std::trunc(scaled);fraction=scaled-integral;weight=(integral+1.f)-scaled; }
    return std::fma(weight,sine[index],fraction*sine[index+1]);
}
float table_sine(float angle,const float* sine) {
    const float cycle=angle*word(0x3e22f983);
    int whole=int(cycle);
    if(angle<0.f)--whole;
    const float fraction=cycle-float(whole);
    float scaled=fraction*512.f;
    if(fraction>=1.f)scaled=scaled-512.f;
    const unsigned index=unsigned(scaled)&511;
    const float remainder=scaled-float(index),weight=(1.f-scaled)+float(index);
    return std::fma(weight,sine[index],remainder*sine[index+1]);
}
SampleResult sample(State& state,Buffers buffers,float left,float right,
                    std::uint32_t global_counter,std::uint32_t hold_boolean) {
    const unsigned index=global_counter&255;
    buffers.left[index]=reject_dc(left,state.left_previous_input,state.left_previous_output);
    buffers.right[index]=reject_dc(right,state.right_previous_input,state.right_previous_output);
    SampleResult result{{buffers.left[256+index]*.833f,buffers.right[256+index]*.833f},
                         1.f-float(std::int32_t(hold_boolean)),.25f,2.f};
    buffers.left[256+index]=0.f;buffers.right[256+index]=0.f;
    if((global_counter&31)==0) { state.worker_ready=1;state.worker_index=index; }
    return result;
}
int worker(State& state,Buffers buffers,Workspace& w,const Tables& tables,
           const Parameters& p,Backend backend) {
    if(!backend.fft128)return -1;
    const unsigned start=state.worker_index+128;
    float* rings[]={buffers.left,buffers.right};
    for(unsigned i=0;i<128;++i) {
        const unsigned index=(start+i)&255;
        for(unsigned ch=0;ch<2;++ch)w.time_and_synthesis[ch][i]=rings[ch][index]*tables.window[i];
    }
    for(unsigned ch=0;ch<2;++ch)backend.fft128(w.time_and_synthesis[ch],w.spectrum_and_inverse[ch],0,backend.context);
    for(unsigned ch=0;ch<2;++ch) {
        for(unsigned i=0;i<64;++i) {
            const float real=w.spectrum_and_inverse[ch][2*i],imaginary=w.spectrum_and_inverse[ch][2*i+1];
            const float square=imaginary*imaginary;
            w.magnitude[ch][i]=std::sqrt(std::fma(real,real,square));
        }
        for(unsigned i=0;i<64;++i)phase_approximation(w.spectrum_and_inverse[ch][2*i+1],w.spectrum_and_inverse[ch][2*i],w.phase[ch][i]);
    }
    const float square=p.alt*p.alt;
    const float drive=std::fma(square,99.f,1.f);
    const float normalization=square>.020202020183205605f ? 1.f : soft_amplitude(drive);
    const float inverse=1.f/(std::fma(square,.7f,1.f)*normalization);
    const float remaining=1.f-p.depth;
    const float attenuation=std::fmin((remaining*remaining)*1.1f,1.f);
    for(unsigned i=0;i<64;++i) {
        const float position=std::fma(float(i),.015625f,p.phase_cycles);
        const float fraction=position-std::trunc(position);
        const float left_shape=mask_shape(fraction);
        float right_shape=left_shape;
        if(p.spread) { const float shifted=fraction+.5f;right_shape=mask_shape(shifted-std::trunc(shifted)); }
        for(unsigned ch=0;ch<2;++ch) {
            float magnitude=drive*w.magnitude[ch][i];
            magnitude=magnitude>3.f ? inverse : soft_amplitude(magnitude)*inverse;
            if((ch==0 ? left_shape : right_shape)>.25f)magnitude=magnitude*attenuation;
            const float phase=w.phase[ch][i];
            w.time_and_synthesis[ch][2*i]=table_cosine(phase,tables.sine)*magnitude;
            w.time_and_synthesis[ch][2*i+1]=magnitude*table_sine(phase,tables.sine);
        }
    }
    for(unsigned ch=0;ch<2;++ch)backend.fft128(w.time_and_synthesis[ch],w.spectrum_and_inverse[ch],1,backend.context);
    for(unsigned i=0;i<128;++i) {
        const unsigned index=((start+i)&255)+256;
        const float window=inverse*tables.window[i];
        for(unsigned ch=0;ch<2;++ch)rings[ch][index]=std::fma(window,w.spectrum_and_inverse[ch][i],rings[ch][index]);
    }
    state.worker_ready=0;
    return 0;
}
}
