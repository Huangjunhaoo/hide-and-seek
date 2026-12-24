#include "startup_numerics.hpp"
#include "numeric_constants.hpp"
#include <cmath>
#include <cstring>
#include <type_traits>
#include <limits>
namespace lf_startup {
namespace {
float word(std::uint32_t bits) noexcept {float x;std::memcpy(&x,&bits,4);return x;}
template<class T>void clear_payload(T& x) noexcept {static_assert(std::is_trivially_copyable<T>::value);std::memset(&x,0,sizeof(x));}
bool profile_valid(MathProfile p) noexcept {return p==MathProfile::reference_semantic||p==MathProfile::host;}
struct Range {std::uintptr_t start;std::size_t size;};
bool add(Range* ranges,unsigned& count,const void* p,std::size_t size,std::size_t alignment) noexcept {
    const auto at=reinterpret_cast<std::uintptr_t>(p);if(!p||at%alignment||at>std::numeric_limits<std::uintptr_t>::max()-size)return false;
    for(unsigned i=0;i<count;++i){auto other=ranges[i].start;if(at<other?other-at<size:at-other<ranges[i].size)return false;}
    ranges[count++]={at,size};return true;
}
template<class T>bool object(Range* r,unsigned& n,T* p)noexcept{return add(r,n,p,sizeof(T),alignof(T));}
bool addresses(const Borrowed& b) noexcept {
    Range r[96];unsigned n=0;
    if(!object(r,n,&b)||!object(r,n,b.kernels)||!object(r,n,b.fixed_storage))return false;
    const auto& k=*b.kernels;
    if(!object(r,n,k.audio)||!object(r,n,k.reverb_tables)||!object(r,n,b.globals)||
       !object(r,n,b.capture)||!object(r,n,b.capture_filter)||!object(r,n,b.analysis)||
       !object(r,n,b.analysis_workspace)||!object(r,n,b.analysis_tables)||!object(r,n,b.glue)||
       !object(r,n,b.spectral_tables)||!object(r,n,b.numeric))return false;
    for(unsigned i=0;i<2;++i){const auto& s=k.slot[i];
        if(!object(r,n,s.reverb)||!object(r,n,s.reverb_parameters)||!object(r,n,s.swell)||
           !object(r,n,s.pitch)||!object(r,n,s.ensemble)||!object(r,n,s.phaser)||
           !object(r,n,s.phaser_parameters)||!object(r,n,s.spectral)||!object(r,n,s.tape)||
           !object(r,n,s.tape_parameters)||!object(r,n,s.grain)||!object(r,n,s.grain_parameters)||
           !object(r,n,s.impulse)||!object(r,n,s.resonator)||!object(r,n,s.resonator_targets)||
           !object(r,n,s.resonator_parameters)||!object(r,n,s.gen)||!object(r,n,s.legacy)||
           !object(r,n,b.swell_parameters[i])||!object(r,n,b.pitch_parameters[i])||
           !object(r,n,b.ensemble_parameters[i])||!object(r,n,b.impulse_parameters[i])||
           !object(r,n,b.gen_parameters[i])||!object(r,n,b.spectral_parameters[i])||
           !object(r,n,b.impulse_targets[i]))return false;
        for(unsigned c=0;c<2;++c)
            if(!add(r,n,b.fixed_storage->swell_rms[i][c],1024,alignof(float))||
               !add(r,n,b.fixed_storage->impulse_rms[i][c],8192,alignof(float))||
               !add(r,n,b.fixed_storage->phaser[i][c],256,alignof(float)))return false;
    }
    return true;
}
void seed_data_and_bss(const Borrowed& b) noexcept {
    clear_payload(*b.kernels->audio);clear_payload(*b.kernels->reverb_tables);clear_payload(*b.globals);
    clear_payload(*b.capture);clear_payload(*b.capture_filter);clear_payload(*b.analysis);clear_payload(*b.analysis_workspace);
    clear_payload(*b.analysis_tables);clear_payload(*b.glue);clear_payload(*b.spectral_tables);clear_payload(*b.numeric);
    for(unsigned i=0;i<2;++i){auto s=b.kernels->slot[i];
        clear_payload(*s.reverb);clear_payload(*s.reverb_parameters);clear_payload(*s.swell);clear_payload(*s.pitch);clear_payload(*s.ensemble);
        clear_payload(*s.phaser);clear_payload(*s.phaser_parameters);clear_payload(*s.spectral);clear_payload(*s.tape);clear_payload(*s.tape_parameters);
        clear_payload(*s.grain);clear_payload(*s.grain_parameters);clear_payload(*s.impulse);clear_payload(*s.resonator);clear_payload(*s.resonator_targets);
        clear_payload(*s.resonator_parameters);clear_payload(*s.gen);clear_payload(*s.legacy);
        clear_payload(*b.swell_parameters[i]);clear_payload(*b.pitch_parameters[i]);clear_payload(*b.ensemble_parameters[i]);
        clear_payload(*b.impulse_parameters[i]);clear_payload(*b.gen_parameters[i]);clear_payload(*b.spectral_parameters[i]);clear_payload(*b.impulse_targets[i]);
        // Semantic numeric fields from Reset.data, not C++ member defaults.
        s.phaser->active_stages=4;s.gen->osc_y=-1.f;s.gen->tape_stop=1.;
        auto& a=b.kernels->audio->slot[i];a.direction=1.f;a.applied_subdivision=1.f;
        a.applied_hold_factor=1.f;a.mode_rate_factor=1.f;a.hold_rate_factor=1.f;
        b.gen_parameters[i]->mode_rate_factor=1.f;b.gen_parameters[i]->shared_rate_factor=1.f;
        for(unsigned c=0;c<2;++c){
            std::memset(b.fixed_storage->swell_rms[i][c],0,1024);
            std::memset(b.fixed_storage->impulse_rms[i][c],0,8192);
            std::memset(b.fixed_storage->phaser[i][c],0,256);
        }
    }
    b.globals->seed=1;b.globals->math_error=0;b.globals->last_tape_stop_step=0x1.0c6f7a0b5ed8dp-16;
    b.capture->resample_phase=1.f;
    auto& g=b.glue->stream;g.a=.25f;g.c=word(0x3e2e147b);
    g.magnetic_parameters.Ms=1.f;g.magnetic_parameters.pinning_k=word(0x3ef51eb8);
    g.magnetic_parameters.feedback_q=word(0x3ad1b717);g.magnetic_parameters.dt=word(0x380637bd);
    g.magnetic_parameters.reference_rate=31250.f;
    for(unsigned i=0;i<12;++i)b.analysis_tables->fallback_frequency[i]=word(lf_startup_constants::fallback_frequency[i]);
}
}
bool make_window(float* out,std::uint32_t length,MathProfile profile) noexcept {
    if(!profile_valid(profile)||length>512||(!out&&length))return false;
    if(!length)return true;out[0]=0.f;if(length==1)return true;
    const float step=word(0x40c90fdb)/float(length);
    for(std::uint32_t i=1;i<length;++i){const float argument=float(i)*step;
        const float cosine=profile==MathProfile::reference_semantic?reference_cosine(argument):std::cos(argument);
        out[i]=(1.f-cosine)*.5f;
    }
    return true;
}
void bed0_owned(GlueProcessorState& state,LimiterPreset presets[2]) noexcept {
    for(unsigned c=0;c<2;++c){auto& d=state.stream.detector[c];
        std::memset(d.ring,0,sizeof(d.ring));d.sum=0.f;d.rms=0.f;
        state.stream.magnetic[c]={0.f,0.f,0.f};state.limiter[c]={0.f,1.f};
        presets[c]={.25f,40.f,word(0x3ccccccd)};
    }
}
bool bae0_owned(const Borrowed& b,MathProfile profile) noexcept {
    if(!profile_valid(profile)||!addresses(b))return false;
    for(float f:b.analysis_tables->fallback_frequency)if(!std::isfinite(f)||f<10.f||f>10000.f)return false;
    auto& n=*b.numeric;n.fft512={512,256,440};n.unattributed.count_word=8;
    for(unsigned a=0;a<3;++a)for(unsigned i=0;i<4;++i)n.unattributed.coefficient_words[a][i]=lf_startup_constants::unattributed_bank[a][i];
    for(unsigned i=0;i<1024;++i)n.fft512_inputs[i]=word(lf_startup_constants::fft512_inputs[i]);
    make_window(n.window512,512,profile);
    for(unsigned i=0;i<12;++i){const float delay=31250.f/b.analysis_tables->fallback_frequency[i];
        const std::int32_t cap=static_cast<std::int32_t>(delay*20.f);b.analysis_tables->frequency_cap[i]=cap;
        for(unsigned slot=0;slot<2;++slot){auto s=b.kernels->slot[slot];
            s.resonator->voice[i].delay=delay;s.resonator_targets->desired_delay[i]=delay;
            s.resonator_parameters->voice_offset[i]=static_cast<std::uint32_t>(cap);
            b.analysis->note_target[slot][i]=delay;
            if(i<4){b.impulse_targets[slot]->target_delay[i]=1024.f;b.analysis->impulse_target[slot][i]=1024.f;}
            else n.extra_impulse_targets[slot][i-4]=1024.f;
        }
    }
    b.capture_filter->stages=4;
    for(unsigned i=0;i<4;++i){const float g=word(lf_startup_constants::capture_gain[i]);
        const float one=word(lf_startup_constants::capture_feedback_one[i]),two=word(lf_startup_constants::capture_feedback_two[i]);
        b.capture_filter->gain[i]=g;b.capture_filter->feedback1[i]=one;b.capture_filter->feedback2[i]=two;
        b.capture->observed_stage[i]=b.capture->memory1[i]=b.capture->memory2[i]=0.f;
        for(auto& s:b.kernels->slot){s.resonator_parameters->analysis_stage_count=4;s.resonator_parameters->analysis_coefficient[i]={g,one,two};}
    }
    return true;
}
bool initialize_owned(const Borrowed& b,MathProfile profile) noexcept {
    if(!profile_valid(profile)||!addresses(b))return false;
    seed_data_and_bss(b);if(!bae0_owned(b,profile))return false;
    b.numeric->fft128={128,64,56};
    for(unsigned i=0;i<256;++i)b.numeric->fft128_inputs[i]=word(lf_startup_constants::fft128_inputs[i]);
    make_window(b.spectral_tables->window,128,profile);
    for(unsigned i=0;i<=512;++i)b.spectral_tables->sine[i]=profile==MathProfile::reference_semantic?
        word(lf_startup_constants::spectral_sine[i]):float(std::sin(double(i)*0x1.921fb54442d18p+2/512.));
    bed0_owned(*b.glue,b.numeric->output_limiter);
    const lf_initializer::Inputs inputs{{1.f,1.f},{0.f,0.f},{0.f,0.f}};
    for(unsigned slot=0;slot<2;++slot)for(unsigned mode=0;mode<12;++mode)
        if(!lf_initializer::initialize(*b.kernels,*b.fixed_storage,inputs,slot,mode))return false;
    return true;
}
}
extern "C" unsigned lf_startup_numerics_bytes(){return sizeof(lf_startup::Numerics);}
extern "C" unsigned lf_startup_borrowed_bytes(){return sizeof(lf_startup::Borrowed);}
extern "C" int lf_startup_window(float* out,std::uint32_t length,std::uint32_t profile){return lf_startup::make_window(out,length,static_cast<lf_startup::MathProfile>(profile))?0:-1;}
extern "C" int lf_startup_owned_initialize(const lf_startup::Borrowed* b,std::uint32_t profile){
    if(!b||reinterpret_cast<std::uintptr_t>(b)%alignof(lf_startup::Borrowed))return -1;
    return lf_startup::initialize_owned(*b,static_cast<lf_startup::MathProfile>(profile))?0:-1;
}
extern "C" int lf_startup_bae0_owned(const lf_startup::Borrowed* b,std::uint32_t profile){
    if(!b||reinterpret_cast<std::uintptr_t>(b)%alignof(lf_startup::Borrowed))return -1;
    return lf_startup::bae0_owned(*b,static_cast<lf_startup::MathProfile>(profile))?0:-1;
}
extern "C" void lf_startup_bed0_owned(GlueProcessorState* s,lf_startup::LimiterPreset* p){if(s&&p)lf_startup::bed0_owned(*s,p);}
