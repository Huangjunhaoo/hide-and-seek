#include "initializer_dispatch.hpp"
#include <cstring>
#include <cstdint>
namespace lf_initializer {
namespace {
void sync_tape_to_grain(SlotBindings& s) noexcept {
    std::memcpy(&s.grain->capture_phase,&s.tape->loop_phase,4);
    s.grain->write_index=s.tape->write_index;
    for(unsigned c=0;c<2;++c){
        std::memcpy(s.grain->channel[c].input_history,s.tape->channel[c].input_history,16);
        std::memcpy(&s.grain->channel[c].envelope,&s.tape->channel[c].envelope,8);
        std::memcpy(&s.grain_parameters->envelope[c],&s.tape_parameters->envelope[c],8);
    }
}
void sync_grain_to_tape(SlotBindings& s) noexcept {
    std::memcpy(&s.tape->loop_phase,&s.grain->capture_phase,4);
    s.tape->write_index=s.grain->write_index;
    for(unsigned c=0;c<2;++c){
        std::memcpy(s.tape->channel[c].input_history,s.grain->channel[c].input_history,16);
        std::memcpy(&s.tape->channel[c].envelope,&s.grain->channel[c].envelope,8);
        std::memcpy(&s.tape_parameters->envelope[c],&s.grain_parameters->envelope[c],8);
    }
}
void zero_shared_dc(SlotBindings& s) noexcept {
    std::memset(s.impulse->output_dc,0,sizeof(s.impulse->output_dc));
    std::memset(s.resonator->dc,0,sizeof(s.resonator->dc));
    s.spectral->left_previous_input=s.spectral->left_previous_output=0.f;
    s.spectral->right_previous_input=s.spectral->right_previous_output=0.f;
}
struct Range {std::uintptr_t start;std::size_t size;};
bool add(Range* ranges,unsigned& count,const void* p,std::size_t size,std::size_t alignment) noexcept {
    const auto a=reinterpret_cast<std::uintptr_t>(p);
    if(!p||a%alignment)return false;
    for(unsigned i=0;i<count;++i){const auto b=ranges[i].start;
        if(a<b?b-a<size:a-b<ranges[i].size)return false;}
    ranges[count++]={a,size};return true;
}
template<class T>bool object(Range* r,unsigned& n,T* p)noexcept{return add(r,n,p,sizeof(T),alignof(T));}
}
bool valid_bindings(const Bindings& b,const FixedStorage& storage,const Inputs& inputs) noexcept {
    Range r[64];unsigned n=0;
    if(!object(r,n,&b)||!object(r,n,&storage)||!object(r,n,b.audio)||
       !object(r,n,b.reverb_tables)||!object(r,n,&inputs))return false;
    for(unsigned k=0;k<2;++k){const auto& s=b.slot[k];
        if(!object(r,n,s.reverb)||!object(r,n,s.reverb_parameters)||!object(r,n,s.swell)||
           !object(r,n,s.pitch)||!object(r,n,s.ensemble)||!object(r,n,s.phaser)||
           !object(r,n,s.phaser_parameters)||!object(r,n,s.spectral)||!object(r,n,s.tape)||
           !object(r,n,s.tape_parameters)||!object(r,n,s.grain)||!object(r,n,s.grain_parameters)||
           !object(r,n,s.impulse)||!object(r,n,s.resonator)||!object(r,n,s.resonator_targets)||
           !object(r,n,s.resonator_parameters)||!object(r,n,s.gen)||!object(r,n,s.legacy))return false;
        if(s.spectral->worker_ready>255||s.swell->channel[0].armed>255||
           s.swell->channel[1].armed>255)return false;
        for(unsigned c=0;c<2;++c)
            if(!add(r,n,storage.swell_rms[k][c],1024,alignof(float))||
               !add(r,n,storage.impulse_rms[k][c],8192,alignof(float))||
               !add(r,n,storage.phaser[k][c],256,alignof(float)))return false;
    }
    return true;
}
bool initialize(const Bindings& bindings,const FixedStorage& storage,const Inputs& in,
                std::uint32_t slot,std::uint32_t mode) noexcept {
    if(slot>1||mode>12||!valid_bindings(bindings,storage,in))return false;
    // Bindings are borrowed references; copying the pointers does not clone state.
    auto s=bindings.slot[slot];
    switch(mode){
    case 0:case 1:reverb_mode_initialize(*s.reverb,*s.reverb_parameters,*bindings.reverb_tables);
        std::memcpy(&s.reverb->spread_morph,&in.actual_spread[slot],4);
        for(auto& channel:s.legacy->reverb_envelope_ratio)for(float& ratio:channel)ratio=4.f;break;
    case 2:{SwellBuffers buffers{{nullptr,nullptr},{nullptr,nullptr},
              {storage.swell_rms[slot][0],storage.swell_rms[slot][1]}};
        swell_mode_initialize(*s.swell,buffers);break;}
    case 3:pitch_mode_initialize(*s.pitch);break;
    case 4:ensemble_mode4_initialize_owned(*s.ensemble,in.hold_consumer[slot]);
        phase_recall(*bindings.audio,slot,in.subdivision[slot]);break;
    case 5:mode5_effects(*s.gen,*bindings.audio,slot,in.subdivision[slot]);break;
    case 6:tape_mode_initialize(*s.tape,*s.tape_parameters);sync_tape_to_grain(s);
        for(float& ratio:s.legacy->tape_grain_envelope_ratio)ratio=4.f;break;
    case 7:grain_mode_initialize(*s.grain,*s.grain_parameters);sync_grain_to_tape(s);
        for(auto& channel:s.tape->channel)std::memset(channel.read_history,0,sizeof(channel.read_history));
        for(float& ratio:s.legacy->tape_grain_envelope_ratio)ratio=4.f;break;
    case 8:{ImpulseBuffers buffers{{nullptr,nullptr},
              {storage.impulse_rms[slot][0],storage.impulse_rms[slot][1]},{nullptr,nullptr}};
        impulse_mode8_initialize_owned(*s.impulse,buffers);zero_shared_dc(s);break;}
    case 9:resonator_mode9_initialize(*s.resonator,*s.resonator_targets,*s.resonator_parameters);
        zero_shared_dc(s);s.reverb->write_phase=0.f;s.reverb->write_index=0;
        std::memset(s.legacy->resonator_delay,0,sizeof(s.legacy->resonator_delay));
        std::memset(s.legacy->resonator_filter_padding,0,sizeof(s.legacy->resonator_filter_padding));break;
    case 10:{PhaserBuffers buffers{{storage.phaser[slot][0],storage.phaser[slot][1]}};
        phaser_state_related_initialize(*s.phaser,buffers,*s.phaser_parameters);
        phase_recall(*bindings.audio,slot,in.subdivision[slot]);break;}
    case 11:phase_recall(*bindings.audio,slot,in.subdivision[slot]);
        std::memset(s.legacy->old_gen_first,0,sizeof(s.legacy->old_gen_first));
        std::memset(s.legacy->old_gen_second,0,sizeof(s.legacy->old_gen_second));
        s.spectral->worker_ready=0;s.spectral->worker_index=0;
        s.legacy->old_gen_word=0;break;
    case 12:break;
    }
    return true;
}
}
extern "C" unsigned lf_initializer_bindings_bytes(){return sizeof(lf_initializer::Bindings);}
extern "C" unsigned lf_initializer_slot_bindings_bytes(){return sizeof(lf_initializer::SlotBindings);}
extern "C" unsigned lf_initializer_fixed_storage_bytes(){return sizeof(lf_initializer::FixedStorage);}
extern "C" unsigned lf_initializer_legacy_bytes(){return sizeof(lf_initializer::LegacyAux);}
extern "C" int lf_initializer_dispatch(const lf_initializer::Bindings* b,
    const lf_initializer::FixedStorage* storage,const lf_initializer::Inputs* in,
    std::uint32_t slot,std::uint32_t mode){
    if(!b||!storage||!in||reinterpret_cast<std::uintptr_t>(b)%alignof(lf_initializer::Bindings)||
       reinterpret_cast<std::uintptr_t>(storage)%alignof(lf_initializer::FixedStorage)||
       reinterpret_cast<std::uintptr_t>(in)%alignof(lf_initializer::Inputs))return -1;
    return lf_initializer::initialize(*b,*storage,*in,slot,mode)?0:-1;
}
