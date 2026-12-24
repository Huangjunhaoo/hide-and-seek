#include "readable_audio_frame_orchestrator.hpp"
#include <cmath>
namespace lf_audio_frame {
int process(State& s,const int32_t input[2],const Targets& t,Leaf leaf,void* context,Frame& out,const lf_shared::Math& math){
 for(unsigned i=0;i<2;++i){if(t.shared.slot[i].hold>255||!std::isfinite(t.time_interval_target[i]))return -1;const float* p=&t.normalized[i].time;for(unsigned j=0;j<3;++j)if(!std::isfinite(p[j]))return -1;if(!std::isfinite(t.phase.base_rate[i])||!std::isfinite(t.phase.subdivision[i]))return -1;}
 auto shared=t.shared;lostfound_audio_control::step_normalized(s.control,t.normalized);
 for(unsigned i=0;i<2;++i){shared.slot[i].modify_consumer=s.control.slot[i].modify;shared.slot[i].selected_slew=s.selected_slew[i];}
 Stages stages;int rc=begin_frame(s.shared,input,shared,stages);if(rc)return rc;
 lostfound_audio_control::step_phase(s.control,t.phase);out={};
 for(unsigned n=0;n<2;++n){unsigned slot=stages.order[n];auto& control=s.control.slot[slot];
  lostfound_audio_control::step_dispatch_time(control,t.time_interval_target[slot]);Request q{};rc=request_slot(s.shared,stages,slot,q.audio);if(rc)return rc;
  q.time=control.time;q.modify=control.modify;q.alt=control.alt;q.time_interval=control.time_interval;q.phase=control.phase;q.phase_step=control.phase_step;q.base_rate=t.phase.base_rate[slot];q.mode_rate_factor=control.mode_rate_factor;q.applied_subdivision=control.applied_subdivision;q.raw_hold=shared.slot[slot].hold;
  Result result{{s.shared.leaf_scratch,q.audio.amount_consumer},s.selected_slew[slot],2,s.control.frontend_ready};
  if(q.audio.mode!=12){if(!leaf)return -2;if(leaf(&q,&result,context))return -3;++out.leaf_calls;if(!std::isfinite(result.selected_slew)||result.frontend_ready>255)return -4;}
  rc=accept_leaf(s.shared,stages,&result.audio);if(rc)return rc;
  lostfound_audio_control::ModeEffects effects;
  if(!lostfound_audio_control::finish_mode_metadata(control,q.audio.mode,static_cast<uint8_t>(q.raw_hold),result.active_voices,result.selected_slew,effects))return -6;
  s.selected_slew[slot]=effects.selected_slew;s.control.frontend_ready=result.frontend_ready;
  rc=finish_slot(s.shared,stages,math);if(rc)return rc;
 }
 return finish_frame(s.shared,stages,out.shared,math);
}
static_assert(sizeof(State)==2560&&sizeof(Targets)==164&&sizeof(Request)==84&&sizeof(Result)==24&&sizeof(Frame)==132);
}
extern "C" {
uint32_t lf_audio_frame_state_size(){return sizeof(lf_audio_frame::State);}uint32_t lf_audio_frame_targets_size(){return sizeof(lf_audio_frame::Targets);}uint32_t lf_audio_frame_request_size(){return sizeof(lf_audio_frame::Request);}uint32_t lf_audio_frame_result_size(){return sizeof(lf_audio_frame::Result);}uint32_t lf_audio_frame_frame_size(){return sizeof(lf_audio_frame::Frame);}
int lf_audio_frame_process(lf_audio_frame::State* s,const int32_t* x,const lf_audio_frame::Targets* t,lf_audio_frame::Leaf leaf,void* ctx,lf_audio_frame::Frame* out,const lf_shared::Math* math){if(!s||!x||!t||!out)return -1;return lf_audio_frame::process(*s,x,*t,leaf,ctx,*out,math?*math:lf_shared::Math{});}
}
