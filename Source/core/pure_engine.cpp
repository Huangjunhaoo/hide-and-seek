#include "pure_engine.hpp"
#include "shared_analysis_bridge.hpp"
#include <cstddef>
#include <cstring>

namespace lf_engine {
namespace {
void synchronize_analysis_targets(State& s) noexcept {
    // These are shared words in the original RAM, not worker-owned history.
    // Audio consumers and mode9 initialization may clear activity between
    // analysis calls. Publish their live values without running the worker.
    for(unsigned i=0;i<2;++i){
        const auto& slot=s.rack.slot[i];
        std::memcpy(s.analysis.impulse_activity[i],slot.impulse_targets.activity,16);
        std::memcpy(s.analysis.impulse_target[i],slot.impulse_targets.target_delay,16);
        std::memcpy(s.analysis.note_activity[i],slot.resonator_targets.active,48);
        std::memcpy(s.analysis.note_target[i],slot.resonator_targets.desired_delay,48);
    }
}
lf_initializer::Inputs caller_inputs(State& s) noexcept {
    lf_control_audio_bridge::InitializerCallerInputs source;
    lf_control_audio_bridge::make_initializer_caller_inputs(s.lifecycle,s.last_control,s.audio,source);
    static_assert(sizeof(source)==sizeof(lf_initializer::Inputs));
    static_assert(offsetof(lf_control_audio_bridge::InitializerCallerInputs,subdivision)==offsetof(lf_initializer::Inputs,subdivision));
    static_assert(offsetof(lf_control_audio_bridge::InitializerCallerInputs,hold_consumer)==offsetof(lf_initializer::Inputs,hold_consumer));
    static_assert(offsetof(lf_control_audio_bridge::InitializerCallerInputs,actual_spread)==offsetof(lf_initializer::Inputs,actual_spread));
    lf_initializer::Inputs result;std::memcpy(&result,&source,sizeof(result));return result;
}
void initialize(std::uint32_t slot,std::uint32_t mode,void* opaque) noexcept {
    auto& s=*static_cast<State*>(opaque);
    // Re-read live state separately for each synchronous callback: left
    // commits/initializes before ModeTransitionClear considers the right slot.
    const auto inputs=caller_inputs(s);
    if(!lf_initializer::initialize(initializer_bindings(s),initializer_storage(s),inputs,slot,mode)){
        s.initializer_status=-1;return; // post-commit diagnostic; no rollback promise
    }
    lf_rack::Context c{};c.state=&s.rack;c.audio_frame=&s.audio;
    if(lf_rack::after_initializer(c,slot,mode))s.initializer_status=-2;
}
lf_rack::Context context(State& s,const float (&spread)[2],const lf_rack::Math& math={}) noexcept {
    return {&s.rack,&s.bank,&s.last_control.control.targets,&s.audio,spread,kernel_storage(s),math,0,0,0};
}
void fft512(float* input,float* output,void* opaque) {
    lostfound_fft512::real512(input,output,*static_cast<const lostfound_fft512::Tables*>(opaque),false);
}
void fft128(float* input,float* output,std::uint32_t inverse,void* opaque) {
    lostfound_fft128::real128(input,output,*static_cast<const lostfound_fft128::Tables*>(opaque),inverse!=0);
}
}
lf_initializer::Bindings initializer_bindings(State& s) noexcept {
    lf_initializer::Bindings b{};
    for(unsigned i=0;i<2;++i){auto& r=s.rack.slot[i];
        b.slot[i]={&r.reverb,&r.reverb_parameters,&r.swell,&r.pitch,&r.ensemble,
            &r.phaser,&r.phaser_parameters,&r.spectral,&r.tape,&r.tape_parameters,
            &r.grain,&r.grain_parameters,&r.impulse,&r.resonator,&r.resonator_targets,
            &r.resonator_parameters,&r.gen,&s.legacy[i]};
    }
    b.audio=&s.audio.control;b.reverb_tables=&s.rack.reverb_tables;return b;
}
lf_initializer::FixedStorage initializer_storage(State& s) noexcept {
    lf_initializer::FixedStorage r{};
    for(unsigned i=0;i<2;++i)for(unsigned c=0;c<2;++c){
        r.swell_rms[i][c]=s.swell_rms[i][c];r.impulse_rms[i][c]=s.impulse_rms[i][c];r.phaser[i][c]=s.phaser[i][c];
    }
    return r;
}
lf_rack::Storage kernel_storage(State& s) noexcept {
    lf_rack::Storage r{};
    for(unsigned i=0;i<2;++i)for(unsigned c=0;c<2;++c){
        r.swell_rms[i][c]=s.swell_rms[i][c];r.impulse_rms[i][c]=s.impulse_rms[i][c];r.phaser[i][c]=s.phaser[i][c];
    }
    r.capture_ring=s.capture_ring;r.spectral_workspace=&s.spectral_workspace;r.spectral_tables=&s.spectral_tables;return r;
}
lf_receiver::Result receive_chunk(State& s,const std::uint8_t chunk[14]) noexcept {return lf_receiver::process(s.receiver,chunk);}
void received_frame(const State& s,lf_control::ReceivedFrame& out) noexcept {
    lf_receiver::Snapshot snapshot;lf_receiver::snapshot(s.receiver,snapshot);
    std::memcpy(out.byte,snapshot.frame,14);std::memcpy(out.extended,snapshot.extended,36);
}
bool advance_audio_frames(State& s,std::uint32_t count) noexcept {return lf_control_lifecycle::advance_audio_frames(s.lifecycle,count);}
bool capture_edge(State& s) noexcept {return lf_control_lifecycle::capture_edge(s.lifecycle);}
bool poll_received_frame(State& s,const lf_control::ReceivedFrame& input) noexcept {
    // Binding preflight precedes any control commit. Callback performs no ring
    // format change, so all eight clear-worker byte spans remain authoritative
    // through both callbacks. Audio reacquires views after the poll returns.
    const auto inputs=caller_inputs(s);
    if(!lf_initializer::valid_bindings(initializer_bindings(s),initializer_storage(s),inputs))return false;
    lf::mode_transition::Inputs fades{{s.audio.shared.slot[0].mode_fade,s.audio.shared.slot[1].mode_fade}};
    lf::mode_transition::Buffers buffers{};
    for(unsigned i=0;i<2;++i)for(unsigned c=0;c<2;++c){
        buffers.main[i][c]=reinterpret_cast<std::uint8_t*>(s.bank.main[i][c].bytes());
        buffers.short_ring[i][c]=reinterpret_cast<std::uint8_t*>(s.bank.short_ring[i][c].data());
    }
    const int old_status=s.initializer_status;s.initializer_status=0;
    const bool accepted=lf_control_lifecycle::process_received_frame(s.lifecycle,input,s.control_tables,fades,buffers,initialize,&s,s.last_control);
    if(!accepted)s.initializer_status=old_status;
    else {
        // Original control writer0x0800E1F6 updates0x2406E768. This target
        // is a live shared control view; smoothing/parameters still advance
        // only in audio. Keep the typed view coherent after an idle or
        // post-audio control commit, without performing another DSP step.
        s.audio.shared.glue.stream.target_glue=s.last_control.control.mix.glue;
        synchronize_analysis_targets(s);
    }
    return accepted;
}
bool poll_receiver_snapshot(State& s) noexcept {lf_control::ReceivedFrame input;received_frame(s,input);return poll_received_frame(s,input);}
int audio_frame(State& s,const std::int32_t input[2],lf_audio_frame::Frame& output,const Math& math) {
    lf_audio_frame::Targets targets;
    lf_control_audio_bridge::make_audio_targets(s.lifecycle,s.last_control,s.audio,targets);
    const float spread[2]={s.lifecycle.transition.slot[0].spread_actual,s.lifecycle.transition.slot[1].spread_actual};
    auto c=context(s,spread,math.kernels);
    const int code=lf_rack::process(c,input,targets,output,math.shared);
    // Original0x24008800 is both the capture counter and magnitude[256]'s
    // raw-bit view. Keep it live even while the other slot's clear operation
    // suppresses analysis_worker; no numerical float(counter) conversion.
    lf_analysis::set_capture_counter_alias(s.analysis,s.rack.capture.write_index);
    synchronize_analysis_targets(s);
    return code;
}
int analysis_worker(State& s,const lf_analysis::Controls& control,lf_analysis::Unary log,lf_analysis::Unary exp,void* opaque) {
    const float spread[2]={s.lifecycle.transition.slot[0].spread_actual,s.lifecycle.transition.slot[1].spread_actual};
    auto c=context(s,spread);return lf_rack::analysis_worker(c,s.analysis,s.analysis_workspace,s.analysis_window,control,s.analysis_tables,fft512,&s.fft512_tables,log,exp,opaque);
}
int spectral_worker(State& s,std::uint32_t slot) {
    const float spread[2]={s.lifecycle.transition.slot[0].spread_actual,s.lifecycle.transition.slot[1].spread_actual};
    auto c=context(s,spread);return lf_rack::spectral_worker(c,slot,{fft128,&s.fft128_tables});
}
}
