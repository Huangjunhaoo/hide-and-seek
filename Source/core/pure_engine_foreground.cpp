#include "pure_engine_foreground.hpp"
#include "receiver_mailbox_bridge.hpp"
#include "readable_common_math.hpp"
namespace lf_engine {
lf_receiver::Result receive_chunk(State& s,lf_foreground::State& mailbox,const std::uint8_t chunk[14]) noexcept {
    return lf_receiver_mailbox::process(s.receiver,mailbox,chunk);
}
namespace {
struct ForegroundContext {State& state;AudioMailboxBuffers& buffers;ForegroundFrame& frame;const ForegroundMath& math;};
int audio_block(std::uint16_t offset,void* opaque){
    auto& c=*static_cast<ForegroundContext*>(opaque);
    if(offset!=0&&offset!=64)return -100; // declared typed buffer domain
    for(unsigned word=offset;word<offset+64u;word+=2){
        const int code=audio_frame(c.state,c.buffers.input+word,c.frame.last_audio,c.math.audio);
        if(code)return code;
        // Original991A..9924 increments the elapsed counter at the end of each
        // frame, immediately before its final PCM store. No concurrent edge
        // injection inside this C++ frame is modeled by this serialized API.
        if(!advance_audio_frames(c.state,1))return -101;
        c.buffers.output[word]=c.frame.last_audio.shared.glue.output.pcm[0];
        c.buffers.output[word+1]=c.frame.last_audio.shared.glue.output.pcm[1];
        ++c.frame.audio_frames;
    }
    return 0;
}
float semantic_log(float value,void*){return lostfound_common_math::positive_log(value);}
float semantic_exp(float value,void*){return lostfound_common_math::bounded_exp(value);}
int analyze(std::uint32_t snapshot,void* opaque){
    auto& c=*static_cast<ForegroundContext*>(opaque);
    const auto control=analysis_controls(c.state,snapshot);
    return analysis_worker(c.state,control,c.math.analysis_log?c.math.analysis_log:semantic_log,
        c.math.analysis_exp?c.math.analysis_exp:semantic_exp,c.math.analysis_math_context);
}
int control(void* opaque){auto& c=*static_cast<ForegroundContext*>(opaque);if(!poll_receiver_snapshot(c.state))return -102;return c.state.initializer_status;}
int spectral(std::uint32_t slot,void* opaque){auto& c=*static_cast<ForegroundContext*>(opaque);return spectral_worker(c.state,slot);}
}
lf_analysis::Controls analysis_controls(const State& s,std::uint32_t snapshot) noexcept {
    lf_analysis::Controls out{};
    for(unsigned i=0;i<2;++i){
        out.configuration_gate[i]=s.audio.shared.slot[i].amount_fade; //2400E668
        out.input_fade[i]=s.audio.shared.slot[i].engage_fade; //2406E794
        out.hold[i]=s.last_control.control.targets.slot[i].hold; //2406E780 byte
    }
    out.write_index=snapshot;return out;
}
int foreground_once(State& s,lf_foreground::State& mailbox,AudioMailboxBuffers& buffers,
    ForegroundFrame& frame,const ForegroundMath& math){
    frame={};ForegroundContext context{s,buffers,frame,math};
    lf_foreground::Views views{{&s.lifecycle.transition.slot[0].clearing,&s.lifecycle.transition.slot[1].clearing},
        &s.audio.control.frontend_ready,&s.rack.capture.write_index,
        {&s.rack.slot[0].spectral.worker_ready,&s.rack.slot[1].spectral.worker_ready}};
    lf_foreground::Callbacks calls{audio_block,analyze,control,spectral,&context};
    return lf_foreground::process(mailbox,views,calls,frame.schedule);
}
}
