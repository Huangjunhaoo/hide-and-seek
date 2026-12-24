#include "gen_block.hpp"
#include "gen_parameter_domain.hpp"
extern "C" int lf_gen_process_block(lf_gen::State* s,lf_gen::Globals* g,float* l,float* r,const lf_gen::Params* p,
                                     const float* il,const float* ir,float* ol,float* ore,std::size_t frames){
    if(!frames)return 0;
    if(frames>65536||!s||!g||!l||!r||!p||!il||!ir||!ol||!ore)return 1;
    for(std::size_t i=0;i<frames;++i){
        const auto& a=p[i];
        if(!lf_gen::control_rates_v2::accepts(a,il[i],ir[i]))return 2;
    }
    for(std::size_t i=0;i<frames;++i){
        const float left=il[i],right=ir[i];
        const auto output=lf_gen::process(*s,*g,l,r,p[i],left,right);
        ol[i]=output.left;ore[i]=output.right;
    }
    return 0;
}
extern "C" void lf_gen_mode11_owned_preserve(lf_gen::State* s){(void)s;}
