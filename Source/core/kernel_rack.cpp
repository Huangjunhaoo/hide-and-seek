#include "kernel_rack.hpp"
#include "gen_parameter_domain.hpp"
#include "tape_math_status.hpp"
#include "shared_analysis_bridge.hpp"
#include <cmath>
#include <cstring>
namespace lf_rack {
namespace {
void tape_to_grain(Slot& s) noexcept {
    s.grain.capture_phase=s.tape.loop_phase;s.grain.write_index=s.tape.write_index;
    for(unsigned c=0;c<2;++c){std::memcpy(s.grain.channel[c].input_history,s.tape.channel[c].input_history,16);s.grain.channel[c].envelope.energy=s.tape.channel[c].envelope.energy;s.grain.channel[c].envelope.gain=s.tape.channel[c].envelope.gain;}
}
void grain_to_tape(Slot& s) noexcept {
    s.tape.loop_phase=s.grain.capture_phase;s.tape.write_index=s.grain.write_index;
    for(unsigned c=0;c<2;++c){std::memcpy(s.tape.channel[c].input_history,s.grain.channel[c].input_history,16);s.tape.channel[c].envelope.energy=s.grain.channel[c].envelope.energy;s.tape.channel[c].envelope.gain=s.grain.channel[c].envelope.gain;}
}
void impulse_dc_to_views(Slot& s) noexcept {
    std::memcpy(s.resonator.dc,s.impulse.output_dc,16);
    s.spectral.left_previous_input=s.impulse.output_dc[0][0];s.spectral.left_previous_output=s.impulse.output_dc[0][1];s.spectral.right_previous_input=s.impulse.output_dc[1][0];s.spectral.right_previous_output=s.impulse.output_dc[1][1];
}
ResonatorAnalysisState capture_view(const ImpulseFrontendState& s) noexcept {
    ResonatorAnalysisState r;r.lowpass=s.lowpass;r.phase=s.resample_phase;std::memcpy(r.history,s.input_history,16);r.write_index=s.write_index;r.used_this_frame=s.ready;std::memcpy(r.previous_one,s.memory1,128);std::memcpy(r.previous_two,s.memory2,128);std::memcpy(r.last_intermediate,s.observed_stage,128);return r;
}
void publish_capture(ImpulseFrontendState& s,const ResonatorAnalysisState& r) noexcept {
    s.lowpass=r.lowpass;s.resample_phase=r.phase;std::memcpy(s.input_history,r.history,16);s.write_index=r.write_index;s.ready=r.used_this_frame;std::memcpy(s.memory1,r.previous_one,128);std::memcpy(s.memory2,r.previous_two,128);std::memcpy(s.observed_stage,r.last_intermediate,128);
}
bool gen_domain(const lf_gen::Params& p,const float x[2]) noexcept {
    return lf_gen::control_rates_v2::accepts(p,x[0],x[1]);
}
}
void synchronize_shared(State& state,uint32_t i,uint32_t source) noexcept {
    if(i>1)return;auto& s=state.slot[i];
    if(source==7)grain_to_tape(s);
    if(source==6||source==7)tape_to_grain(s);
    if(source==5){s.impulse.output_dc[0][0]=s.spectral.left_previous_input;s.impulse.output_dc[0][1]=s.spectral.left_previous_output;s.impulse.output_dc[1][0]=s.spectral.right_previous_input;s.impulse.output_dc[1][1]=s.spectral.right_previous_output;}
    if(source==9)std::memcpy(s.impulse.output_dc,s.resonator.dc,16);
    if(source==5||source==8||source==9)impulse_dc_to_views(s);
}
int leaf(const lf_audio_frame::Request* q,lf_audio_frame::Result* out,void* opaque){
    if(!q||!out||!opaque)return -10;auto& c=*static_cast<Context*>(opaque);unsigned i=q->audio.slot,m=q->audio.mode;
    if(!c.state||!c.bank||!c.control||!c.audio_frame||!c.committed_spread||i>1||m>11)return -10;
    c.last_mode=m;c.last_slot=i;c.last_kernel_code=0;auto& s=c.state->slot[i];const auto& k=c.control->slot[i];const float spread=c.committed_spread[i];
    if(!(spread>=0&&spread<=1)||q->raw_hold>1)return c.last_kernel_code=-11;
    s.impulse.selected_ar=out->selected_slew; // same physical shared E7B4 word
    const uint32_t spread_flag=static_cast<uint32_t>(spread);const float x[2]={q->audio.input.left,q->audio.input.right};float output[2]{};int code=0;
    if(m==6||m==7)tape_to_grain(s);if(m==5||m==8||m==9)impulse_dc_to_views(s);
    c.state->capture.ready=out->frontend_ready;
    const auto floats=[&](unsigned ch){return c.bank->main[i][ch].floats();};const auto s16=[&](unsigned ch){return c.bank->main[i][ch].split_s16();};const auto short_ring=[&](unsigned ch){return c.bank->short_ring[i][ch].data();};
    switch(m){
    case 0:case 1:{auto& p=s.reverb_parameters;p.time_interval=q->time_interval;p.decay=q->modify;p.diffusion=q->alt;p.freeze=q->audio.hold_mix;p.shared_factor=q->audio.input_level;p.spread=spread_flag;p.variant=m;ReverbBuffers b{{floats(0),floats(1)}};ReverbFrame r;ReverbMath math{c.math.sqrt};code=readable_reverb_process(&s.reverb,&b,&c.state->reverb_tables,x,&p,&r,&math);std::memcpy(output,r.output,8);break;}
    case 2:{if(!c.storage.swell_rms[i][0]||!c.storage.swell_rms[i][1])return c.last_kernel_code=-12;auto& p=s.swell_parameters;p.feedback=q->alt;p.attack_control=q->time;p.pitch_amount=q->modify;p.freeze=q->audio.hold_mix;p.clock_rate=k.onset_rate;p.feedback_transition=q->audio.input_level;p.spread=spread_flag;p.hold=q->raw_hold;p.write_index=q->audio.write_index;SwellBuffers b{{floats(0),floats(1)},{short_ring(0),short_ring(1)},{c.storage.swell_rms[i][0],c.storage.swell_rms[i][1]}};SwellFrame r;code=readable_swell_process(&s.swell,&b,x,&p,&r);std::memcpy(output,r.output,8);out->selected_slew=r.clock_report;break;}
    case 3:{auto& p=s.pitch_parameters;p.time_interval=q->time_interval;p.pitch_amount=q->modify;p.repeat_amount=q->alt;p.freeze=q->audio.hold_mix;p.spread=spread_flag;PitchFrame r;code=readable_pitch_kernel(&s.pitch,s16(0),s16(1),x,&p,&r);std::memcpy(output,r.output,8);break;}
    case 4:{if(!c.storage.phaser[i][0]||!c.storage.phaser[i][1])return c.last_kernel_code=-12;auto& p=s.phaser_parameters;p.pole_amount=q->modify;p.resonance=q->alt;p.phase_cycles=q->phase;p.spread=spread_flag;PhaserBuffers b{{c.storage.phaser[i][0],c.storage.phaser[i][1]}};PhaserFrame r;PhaserMath math{c.math.sqrt};code=readable_phaser_process(&s.phaser,&b,x,&p,&r,&math);std::memcpy(output,r.output,8);break;}
    case 5:{if(s.spectral.worker_index>=256)return c.last_kernel_code=-13;auto r=lostfound_spectral::sample(s.spectral,{floats(0),floats(1)},x[0],x[1],q->audio.write_index,q->raw_hold);std::memcpy(output,r.output,8);break;}
    case 6:{auto& p=s.tape_parameters;p.time_interval=q->time_interval;p.feedback_amount=q->modify;p.instability=q->alt;p.freeze=q->audio.hold_mix;p.shared_factor=q->audio.input_level;p.spread=spread_flag;TapeBuffers b{{floats(0),floats(1)},{short_ring(0),short_ring(1)}};TapeFrame r;TapeMath math{c.math.exp};code=readable_tape_process(&s.tape,&b,&c.state->globals.seed,q->audio.write_index,x,&p,&r,&math);std::memcpy(output,r.output,8);break;}
    case 7:{auto& p=s.grain_parameters;p.time_interval=q->time_interval;p.capture_clock=c.control->qbase;p.feedback_amount=q->modify;p.shape=q->alt;p.freeze=q->audio.hold_mix;p.shared_factor=q->audio.input_level;p.spread=spread;GrainBuffers b{{s16(0),s16(1)}};GrainFrame r;GrainGlobals g{c.state->globals.seed,c.state->globals.math_error};GrainMath math{c.math.power,c.math.sqrt};code=readable_grain_process(&s.grain,&b,&g,x,&p,&r,&math);c.state->globals.seed=g.random_seed;c.state->globals.math_error=g.math_error;std::memcpy(output,r.output,8);break;}
    case 8:{if(!c.storage.impulse_rms[i][0]||!c.storage.impulse_rms[i][1]||!c.storage.capture_ring)return c.last_kernel_code=-12;auto& p=s.impulse_parameters;p.texture=q->modify;p.attack_release_amount=q->alt;p.portamento_amount=q->time;p.inverse_attack_release=k.alt_rate;p.inverse_portamento=k.onset_rate;p.common_slew=c.control->common_slew;p.freeze_mix=q->audio.hold_mix;p.analysis_enable=q->audio.amount_consumer;p.input_level=q->audio.input_level;p.spread=spread_flag;if(p.analysis_enable!=0.f&&c.state->capture.ready!=1){uint32_t emitted;code=readable_impulse_frontend_process(&c.state->capture,&c.state->capture_filter,c.storage.capture_ring,x[0],&emitted);if(code)break;}ImpulseBuffers b{{s16(0),s16(1)},{c.storage.impulse_rms[i][0],c.storage.impulse_rms[i][1]},{short_ring(0),short_ring(1)}};ImpulseFrame r;ImpulseMath math{c.math.sqrt};code=readable_impulse_process(&s.impulse,&b,&s.impulse_targets,q->audio.write_index,x,&p,&r,&math);std::memcpy(output,r.output,8);out->selected_slew=r.selected_ar;break;}
    case 9:{if(!c.storage.capture_ring)return c.last_kernel_code=-12;auto& p=s.resonator_parameters;p.modify=q->modify;p.alt=q->alt;p.time=q->time;p.onset_rate=k.onset_rate;p.hold=q->audio.hold_mix;p.wrapper_gate=q->audio.amount_consumer;p.configuration_gate=c.audio_frame->shared.slot[i].amount_fade;p.shared_transition=q->audio.input_level;p.clip_blend=k.clip_blend;p.common_slew=c.control->common_slew;p.spread=spread_flag;p.analysis_stage_count=c.state->capture_filter.stages;for(unsigned n=0;n<32;++n)p.analysis_coefficient[n]={c.state->capture_filter.gain[n],c.state->capture_filter.feedback1[n],c.state->capture_filter.feedback2[n]};auto a=capture_view(c.state->capture);ResonatorBuffers b{{floats(0),floats(1)},c.storage.capture_ring};ResonatorFrame r;ResonatorMath math{c.math.exp,c.math.sqrt};code=readable_resonator_process(&s.resonator,&s.resonator_targets,&a,&b,x,&p,&r,&math);publish_capture(c.state->capture,a);std::memcpy(output,r.output,8);out->selected_slew=r.shared_slew;break;}
    case 10:{auto& p=s.ensemble_parameters;p.depth_amount=q->modify;p.voice_amount=q->alt;p.periodic_phase=q->phase;p.phase_step=q->phase_step;p.spread=spread_flag;p.hold_flag=q->raw_hold;EnsembleBuffers b{{floats(0),floats(1)}};EnsembleFrame r;EnsembleMath math{c.math.sqrt};code=readable_ensemble_process(&s.ensemble,&b,&c.state->globals.seed,q->audio.write_index,x,&p,&r,&math);std::memcpy(output,r.output,8);out->active_voices=s.ensemble.active_voices;break;}
    case 11:{auto& p=s.gen_parameters;p={q->modify,q->alt,q->phase_step,q->base_rate,q->mode_rate_factor,q->applied_subdivision,spread,q->raw_hold,q->audio.write_index};if(!gen_domain(p,x))return c.last_kernel_code=-14;auto r=lf_gen::process(s.gen,c.state->globals,floats(0),floats(1),p,x[0],x[1],c.math.cosine,c.math.power);output[0]=r.left;output[1]=r.right;break;}
    }
    c.last_kernel_code=code;if(code)return code;
    if(m==6)c.state->globals.math_error=tape_math_status(s.tape_parameters.time_interval,c.state->globals.math_error);
    synchronize_shared(*c.state,i,m);s.impulse.selected_ar=out->selected_slew;out->audio.wet={output[0],output[1]};out->frontend_ready=c.state->capture.ready;return 0;
}
void synchronize_common(Context& c) noexcept {
    if(!c.state||!c.audio_frame)return;
    c.state->capture.ready=c.audio_frame->control.frontend_ready;
    for(unsigned i=0;i<2;++i)c.state->slot[i].impulse.selected_ar=c.audio_frame->selected_slew[i];
}
int process(Context& c,const int32_t input[2],const lf_audio_frame::Targets& targets,lf_audio_frame::Frame& out,const lf_shared::Math& math){
    if(!c.state||!c.audio_frame)return -10;
    const int code=lf_audio_frame::process(*c.audio_frame,input,targets,leaf,&c,out,math);
    // Covers postmetadata E7B4 updates and a frame containing only neutral12,
    // where no leaf callback can transfer the phase-cleared shared ready byte.
    synchronize_common(c);return code;
}
int spectral_worker(Context& c,uint32_t i,lostfound_spectral::Backend backend){
    if(!c.state||!c.bank||!c.audio_frame||!c.committed_spread||i>1||!c.storage.spectral_workspace||!c.storage.spectral_tables)return -10;
    if(!backend.fft128)return -1;if(!(c.committed_spread[i]>=0.f&&c.committed_spread[i]<=1.f))return -11;
    auto& s=c.state->slot[i];const auto& control=c.audio_frame->control.slot[i];s.spectral_parameters={control.phase,control.modify,control.alt,static_cast<uint32_t>(c.committed_spread[i])};
    return lostfound_spectral::worker(s.spectral,{c.bank->main[i][0].floats(),c.bank->main[i][1].floats()},*c.storage.spectral_workspace,*c.storage.spectral_tables,s.spectral_parameters,backend);
}
int analysis_worker(Context& c,lf_analysis::State& analysis,lf_analysis::Workspace& workspace,const float* window,const lf_analysis::Controls& control,const lf_analysis::Tables& tables,lf_analysis::Fft512 fft,void* fft_context,lf_analysis::Unary log,lf_analysis::Unary exp,void* math_context){
    if(!c.state||!c.storage.capture_ring||!window||!fft)return -10;
    for(unsigned i=0;i<2;++i){std::memcpy(analysis.impulse_activity[i],c.state->slot[i].impulse_targets.activity,16);std::memcpy(analysis.impulse_target[i],c.state->slot[i].impulse_targets.target_delay,16);std::memcpy(analysis.note_activity[i],c.state->slot[i].resonator_targets.active,48);std::memcpy(analysis.note_target[i],c.state->slot[i].resonator_targets.desired_delay,48);}
    lf_analysis::set_capture_counter_alias(analysis,c.state->capture.write_index);
    if(!lf_analysis::process(analysis,workspace,c.storage.capture_ring,window,control,tables,fft,fft_context,log,exp,math_context))return -1;
    for(unsigned i=0;i<2;++i){std::memcpy(c.state->slot[i].impulse_targets.activity,analysis.impulse_activity[i],16);std::memcpy(c.state->slot[i].impulse_targets.target_delay,analysis.impulse_target[i],16);std::memcpy(c.state->slot[i].resonator_targets.active,analysis.note_activity[i],48);std::memcpy(c.state->slot[i].resonator_targets.desired_delay,analysis.note_target[i],48);}
    return 0;
}
}
extern "C" {
uint32_t lf_kernel_rack_state_size(){return sizeof(lf_rack::State);}uint32_t lf_kernel_rack_slot_size(){return sizeof(lf_rack::Slot);}uint32_t lf_kernel_rack_context_size(){return sizeof(lf_rack::Context);}uint32_t lf_kernel_rack_storage_size(){return sizeof(lf_rack::Storage);}
void* lf_kernel_rack_component(lf_rack::State* s,uint32_t i,uint32_t m){if(!s||i>1)return nullptr;auto& v=s->slot[i];switch(m){case 0:case 1:return &v.reverb;case 2:return &v.swell;case 3:return &v.pitch;case 4:return &v.phaser;case 5:return &v.spectral;case 6:return &v.tape;case 7:return &v.grain;case 8:return &v.impulse;case 9:return &v.resonator;case 10:return &v.ensemble;case 11:return &v.gen;default:return nullptr;}}
void* lf_kernel_rack_parameters(lf_rack::State* s,uint32_t i,uint32_t m){if(!s||i>1)return nullptr;auto& v=s->slot[i];switch(m){case 0:case 1:return &v.reverb_parameters;case 2:return &v.swell_parameters;case 3:return &v.pitch_parameters;case 4:return &v.phaser_parameters;case 5:return &v.spectral_parameters;case 6:return &v.tape_parameters;case 7:return &v.grain_parameters;case 8:return &v.impulse_parameters;case 9:return &v.resonator_parameters;case 10:return &v.ensemble_parameters;case 11:return &v.gen_parameters;default:return nullptr;}}
void* lf_kernel_rack_shared(lf_rack::State* s,uint32_t object){if(!s)return nullptr;switch(object){case 0:return &s->globals;case 1:return &s->capture;case 2:return &s->capture_filter;case 3:return &s->reverb_tables;default:return nullptr;}}
int lf_kernel_rack_leaf(const lf_audio_frame::Request* q,lf_audio_frame::Result* r,void* c){return lf_rack::leaf(q,r,c);}
int lf_kernel_rack_process(lf_rack::Context* c,const int32_t* x,const lf_audio_frame::Targets* t,lf_audio_frame::Frame* f,const lf_shared::Math* m){if(!c||!x||!t||!f)return -10;return lf_rack::process(*c,x,*t,*f,m?*m:lf_shared::Math{});}
int lf_kernel_rack_spectral_worker(lf_rack::Context* c,uint32_t i,lostfound_spectral::Backend b){if(!c)return -10;return lf_rack::spectral_worker(*c,i,b);}
void lf_kernel_rack_synchronize_common(lf_rack::Context* c){if(c)lf_rack::synchronize_common(*c);}
}
