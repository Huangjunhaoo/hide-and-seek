#include "foreground_protocol.hpp"
namespace lf_foreground {
void post_half(State& s) noexcept {s.pending=1;s.offset_words=0;}
void post_full(State& s) noexcept {s.pending=2;s.offset_words=64;}
int process(State& s,const Views& v,const Callbacks& c,Frame& f) noexcept {
    if(!v.clearing[0]||!v.clearing[1]||!v.capture_ready||!v.capture_index||!v.spectral_ready[0]||!v.spectral_ready[1]||!c.audio||!c.analysis||!c.control||!c.spectral)return -1;
    f={};
    if(s.pending!=0){
        f.offset_used=s.offset_words;f.order[f.count++]=0;
        const int status=c.audio(s.offset_words,c.context);
        s.pending=0;
        if(status){f.callback_status=status;return -2;}
        if(*v.clearing[0]==0&&*v.clearing[1]==0&&*v.capture_ready!=0){
            s.capture_snapshot=*v.capture_index;f.capture_snapshot=s.capture_snapshot;
            f.order[f.count++]=1;
            if((f.callback_status=c.analysis(s.capture_snapshot,c.context)))return -2;
        }
    }
    f.order[f.count++]=2;
    if((f.callback_status=c.control(c.context)))return -2;
    if(*v.spectral_ready[0]!=0){
        f.order[f.count++]=3;
        if((f.callback_status=c.spectral(0,c.context)))return -2;
    }
    if(*v.spectral_ready[1]!=0){
        f.order[f.count++]=4;
        if((f.callback_status=c.spectral(1,c.context)))return -2;
    }
    return 0;
}
static_assert(sizeof(State)==8&&sizeof(Frame)==36);
}
extern "C" {
unsigned lf_foreground_state_bytes(){return sizeof(lf_foreground::State);}
unsigned lf_foreground_views_bytes(){return sizeof(lf_foreground::Views);}
unsigned lf_foreground_frame_bytes(){return sizeof(lf_foreground::Frame);}
int lf_foreground_process(lf_foreground::State* s,const lf_foreground::Views* v,const lf_foreground::Callbacks* c,lf_foreground::Frame* f){
    if(!s||!v||!c||!f)return -1;return lf_foreground::process(*s,*v,*c,*f);
}
}
