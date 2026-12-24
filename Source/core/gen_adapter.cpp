#include "gen_adapter.hpp"
#include "gen_parameter_domain.hpp"
#include <cmath>
namespace lf_audio_frame {
namespace {
struct Call {GenContext& gen;lf_gen::Cosine cosine;lf_gen::Power power;};
int leaf(const Request* q,Result* r,void* opaque){
 if(q->audio.mode!=11)return 1;
 auto& call=*static_cast<Call*>(opaque);auto& c=call.gen;const unsigned i=q->audio.slot;
 const lf_gen::Params p{q->modify,q->alt,q->phase_step,q->base_rate,q->mode_rate_factor,q->applied_subdivision,c.committed_spread[i],q->raw_hold,q->audio.write_index};
 // Shared finite control_rates_v2 contract; no independent duplicate ranges.
 if(!lf_gen::control_rates_v2::accepts(p,q->audio.input.left,q->audio.input.right))return 2;
 const auto out=lf_gen::process(c.slot[i],c.globals,c.ring[i][0],c.ring[i][1],p,q->audio.input.left,q->audio.input.right,call.cosine,call.power);
 r->audio.wet={out.left,out.right};return 0;
}
}
int process_gen(State& s,GenContext& gen,const int32_t input[2],const Targets& t,Frame& frame,const lf_shared::Math& math,lf_gen::Cosine cosine,lf_gen::Power power){
 for(unsigned i=0;i<2;++i)if(!gen.ring[i][0]||!gen.ring[i][1]||t.shared.slot[i].mode!=11)return -1;
 Call call{gen,cosine,power};return process(s,input,t,leaf,&call,frame,math);
}
static_assert(sizeof(GenContext)==568);
}
extern "C" {
uint32_t lf_audio_frame_gen_context_size(){return sizeof(lf_audio_frame::GenContext);}
int lf_audio_frame_process_gen(lf_audio_frame::State* s,lf_audio_frame::GenContext* g,const int32_t* x,const lf_audio_frame::Targets* t,lf_audio_frame::Frame* f,const lf_shared::Math* m,lf_gen::Cosine c,lf_gen::Power p){if(!s||!g||!x||!t||!f)return -1;return lf_audio_frame::process_gen(*s,*g,x,*t,*f,m?*m:lf_shared::Math{},c,p);}
}
