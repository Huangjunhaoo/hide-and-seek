#include "readable_shared_analysis.hpp"
#include <cmath>
#include <cstring>
namespace lf_analysis {
static float mean256(const float* a) noexcept {
    float sum=0.f;
    for(unsigned i=0;i<256;i+=4){float part=a[i]+a[i+1];part+=a[i+2];part+=a[i+3];sum+=part;}
    return sum/256.f;
}
static float rms256(const float* a) noexcept {
    float sum=0.f;
    for(unsigned i=0;i<256;i+=4){float part=a[i+1]*a[i+1];part=std::fma(a[i],a[i],part);part=std::fma(a[i+2],a[i+2],part);part=std::fma(a[i+3],a[i+3],part);sum+=part;}
    const float mean=sum/256.f;return mean<0.f?0.f:std::sqrt(mean);
}
static int harmonic_order(int fundamental,int candidate) noexcept {
    if(std::fabs(static_cast<float>(2*fundamental)-static_cast<float>(candidate))<=3.f)return 2;
    for(int order=3;order<=20;++order)
        if(std::fabs(static_cast<float>(order*fundamental)-static_cast<float>(candidate))<=3.f)return order;
    return 0;
}
bool process(State& s,Workspace& w,const float* ring,const float* window,const Controls& c,const Tables& t,Fft512 fft,void* fft_ctx,Unary log_fn,Unary exp_fn,void* math_ctx) noexcept {
    if(!ring||!window||!fft)return false;
    for(unsigned i=0;i<512;++i)w.input[i]=ring[(c.write_index+3584u+i)&4095u]*window[i];
    fft(w.input,w.packed,fft_ctx);
    for(unsigned i=0;i<256;++i){const float re=w.packed[2*i],im=w.packed[2*i+1];s.magnitude[i]=std::sqrt(std::fma(re,re,im*im));}
    for(unsigned i=0;i<256;++i)s.magnitude[i]*=.001953125f;
    const float mean=mean256(s.magnitude);
    for(unsigned i=0;i<256;++i)s.magnitude[i]=static_cast<float>(std::fmax(static_cast<double>(s.magnitude[i]-mean),0.));
    float sum=0.f;
    for(unsigned j=1;j<255;j+=2){
        const float previous=s.magnitude[j-1],current=s.magnitude[j],next=s.magnitude[j+1],after=s.magnitude[j+2];
        s.smoothed[j]=std::fma(current-s.smoothed[j],.05f,s.smoothed[j]);
        float denominator=std::fma(current,2.f,-previous);denominator-=next;denominator+=denominator;
        s.frequency[j]=(denominator==0.f?static_cast<float>(j):((next-previous)/denominator+static_cast<float>(j)))*8.81195068359375f;
        s.smoothed[j+1]=std::fma(next-s.smoothed[j+1],.05f,s.smoothed[j+1]);
        float d=std::fma(next,2.f,-after);d-=current;d+=d;
        s.frequency[j+1]=(d==0.f?static_cast<float>(j+1):((after-current)/d+static_cast<float>(j+1)))*8.81195068359375f;
        const float pair=s.smoothed[j+1]+s.smoothed[j];sum+=pair;
    }
    const float before=s.magnitude[254],last=s.magnitude[255],edge=s.magnitude[256];
    float denominator=std::fma(last,2.f,-(edge+before));denominator+=denominator;
    s.smoothed[255]=std::fma(last-s.smoothed[255],.05f,s.smoothed[255]);
    s.frequency[255]=denominator==0.f?2247.04736328125f:((edge-before)/denominator+255.f)*8.81195068359375f;
    s.sum=s.smoothed[255]+sum;
    float rms=rms256(s.smoothed);float threshold;
    if(rms<.00001f){rms=.00001f;threshold=.000015f;}else threshold=std::fmax(rms*1.5f,.00001f);
    s.slow_rms=std::fma(rms-s.slow_rms,.01f,s.slow_rms);
    int peaks[256],orders[256];int count=0;
    for(int j=1;j<=254;++j){
        const float a=s.smoothed[j];
        if(a>s.smoothed[j-1]&&a>s.smoothed[j+1]&&a>threshold&&s.frequency[j]>8.f)peaks[count++]=j;
    }
    if(count){
        s.candidates[0]=peaks[0];orders[0]=0;
        for(int i=1;i<count;++i){
            int order=0;
            for(int j=0;j<i;++j){const int found=harmonic_order(s.candidates[j],peaks[i]);if(found)order=found;}
            s.candidates[i]=peaks[i];orders[i]=order;
        }
    }
    int selected=0;
    for(int i=0;i<count;++i){
        bool harmonic=false;
        for(int j=0;j<selected;++j)if(harmonic_order(s.selected[j],s.candidates[i]))harmonic=true;
        if(!harmonic&&orders[i]==0)s.selected[selected++]=s.candidates[i];
    }
    s.selected_count=selected;s.active_count=selected<4?selected:4;
    float novelty=s.sum*s.sum;novelty*=novelty;novelty*=s.sum;novelty*=novelty;novelty=std::fmax(novelty,.00001f);
    for(unsigned slot=0;slot<2;++slot){
        if(c.hold[slot]||c.configuration_gate[slot]*c.input_fade[slot]==0.f)continue;
        s.impulse_count[slot]=s.active_count;
        for(int i=0;i<s.active_count;++i){
            const int bin=s.selected[i];const float freq=s.frequency[bin];
            if(s.smoothed[bin]-s.previous[bin]>novelty&&freq>8.f){
                const float delay=62500.f/freq;
                if(delay<8192.f){s.impulse_target[slot][i]=delay;s.impulse_activity[slot][i]=1.f;}
                else s.impulse_activity[slot][i]=0.f;
            }
        }
        for(int i=0;i<4;++i)
            if(s.slow_rms>s.smoothed[s.selected[i]]||s.impulse_activity[slot][i]==0.f)s.impulse_activity[slot][i]=0.f;
    }
    const bool enabled[2]={c.hold[0]==0&&c.configuration_gate[0]!=0.f,c.hold[1]==0&&c.configuration_gate[1]!=0.f};
    if(std::fmax(s.slow_rms,.0001f)<rms){
        bool notes[12]={};
        for(int i=0;i<selected;++i){
            const float frequency=s.frequency[s.selected[i]];
            const float log_input=frequency*.0022727272007614374f;
            const float logarithm=log_fn?log_fn(log_input,math_ctx):std::log(log_input);
            const float rounded=std::round(std::fma(logarithm,17.312339782714844f,69.f));
            const int note=static_cast<int>(rounded);
            if(note<1||note>127)continue;
            const int octave=note/12,pitch_class=note-octave*12;
            const float exponent=static_cast<float>(5-octave)*.6931471824645996f;
            const float factor=exp_fn?exp_fn(exponent,math_ctx):std::exp(exponent);
            float normalized=frequency*factor;
            if(normalized>static_cast<float>(t.frequency_cap[pitch_class]))normalized=t.fallback_frequency[pitch_class];
            const float delay=31250.f/normalized;
            for(unsigned slot=0;slot<2;++slot)if(enabled[slot]){s.note_target[slot][pitch_class]=delay;s.note_activity[slot][pitch_class]=1.f;}
            notes[pitch_class]=true;
        }
        for(unsigned note=0;note<12;++note)if(!notes[note])for(unsigned slot=0;slot<2;++slot)if(enabled[slot])s.note_activity[slot][note]=0.f;
    }
    std::memcpy(s.previous,s.smoothed,256*sizeof(float));return true;
}
}
extern "C" unsigned lf_shared_analysis_state_bytes(){return sizeof(lf_analysis::State);}
extern "C" int lf_shared_analysis_process(lf_analysis::State* s,lf_analysis::Workspace* w,const float* r,const float* win,const lf_analysis::Controls* c,const lf_analysis::Tables* t,lf_analysis::Fft512 fft,void* fc,lf_analysis::Unary log,lf_analysis::Unary exp,void* mc){
    if(!s||!w||!c||!t)return 1;
    return lf_analysis::process(*s,*w,r,win,*c,*t,fft,fc,log,exp,mc)?0:1;
}
