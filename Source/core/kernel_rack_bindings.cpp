#include "kernel_rack_bindings.hpp"
namespace lf_rack {
bool initializer_objects(Context& c,InitializerObjects& out) noexcept {
    if(!c.state||!c.audio_frame)return false;
    for(unsigned i=0;i<2;++i){auto& s=c.state->slot[i];out.slot[i]={&s.reverb,&s.reverb_parameters,&s.swell,&s.pitch,&s.ensemble,&s.phaser,&s.phaser_parameters,&s.spectral,&s.tape,&s.tape_parameters,&s.grain,&s.grain_parameters,&s.impulse,&s.resonator,&s.resonator_targets,&s.resonator_parameters,&s.gen};}
    out.audio=&c.audio_frame->control;out.reverb_tables=&c.state->reverb_tables;return true;
}
int after_initializer(Context& c,uint32_t i,uint32_t mode) noexcept {
    if(!c.state||!c.audio_frame||i>1||mode>12)return -10;
    auto& s=c.state->slot[i];synchronize_shared(*c.state,i,mode);
    // InitializerDispatcher already propagates these shared parameter presets;
    // retaining the named bridge also supports callers using its component seams.
    if(mode==6)for(unsigned ch=0;ch<2;++ch){s.grain_parameters.envelope[ch].threshold=s.tape_parameters.envelope[ch].threshold;s.grain_parameters.envelope[ch].slope=s.tape_parameters.envelope[ch].slope;}
    if(mode==7)for(unsigned ch=0;ch<2;++ch){s.tape_parameters.envelope[ch].threshold=s.grain_parameters.envelope[ch].threshold;s.tape_parameters.envelope[ch].slope=s.grain_parameters.envelope[ch].slope;}
    synchronize_common(c);return 0;
}
static_assert(sizeof(InitializerObjects)==288);
}
extern "C" {
uint32_t lf_kernel_rack_initializer_objects_size(){return sizeof(lf_rack::InitializerObjects);}
int lf_kernel_rack_initializer_objects(lf_rack::Context* c,lf_rack::InitializerObjects* out){if(!c||!out)return -10;return lf_rack::initializer_objects(*c,*out)?0:-10;}
int lf_kernel_rack_after_initializer(lf_rack::Context* c,uint32_t i,uint32_t m){if(!c)return -10;return lf_rack::after_initializer(*c,i,m);}
}
