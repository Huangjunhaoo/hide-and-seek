#include "readable_control_system.hpp"
#include "readable_common_math.hpp"
#include <cmath>
#include <initializer_list>
#include <cstddef>
#include <cstdint>
namespace lf_control_system {
namespace {
bool finite_targets(const lf_control::Targets& t) noexcept {
    for(float x:t.normalized_front)if(!std::isfinite(x))return false;
    for(float x:t.normalized_extended)if(!std::isfinite(x))return false;
    for(float x:{t.wet_volume,t.period,t.common_slew,t.qbase})if(!std::isfinite(x))return false;
    for(const auto& s:t.slot)
        for(float x:{s.time,s.modify,s.alt,s.resampler_time,s.phase_rate,s.alt_rate,
                     s.onset_rate,s.subdivision,s.clip_blend,s.spread})if(!std::isfinite(x))return false;
    return true;
}
bool finite_mix(const lf_control::MixTargets& m) noexcept {
    for(float x:m.blend_gain)if(!std::isfinite(x))return false;
    for(float x:m.blend_target)if(!std::isfinite(x))return false;
    for(float x:m.eq_target)if(!std::isfinite(x))return false;
    for(float x:{m.dry_mix,m.wet_mix,m.shared_gate_target,m.spill_normalizer,
                 m.spill_gain,m.glue,m.engagement_delta})if(!std::isfinite(x))return false;
    return true;
}
}
bool valid(const State& s) noexcept {
    if(!lf_clock::valid(s.clock))return false;
    for(float x:s.internal.hemisphere)if(!(x==0.f||x==1.f))return false;
    return true;
}
bool advance_audio_frames(State& state,std::uint32_t frames) noexcept {
    if(!valid(state))return false;
    lf_clock::advance_audio_frames(state.clock,frames);return true;
}
bool capture_edge(State& state) noexcept {
    if(!valid(state))return false;
    lf_clock::capture_edge(state.clock);return true;
}
bool process_received_frame(State& state,const lf_control::ReceivedFrame& frame,
                            const lf_control::Tables& tables,const lf_control::CommittedSnapshot& committed,
                            Output& output) noexcept {
    if(!valid(state))return false;
    State next=state;Output result{};
    result.clock=lf_clock::select_source(next.clock,frame.byte[13],frame.byte[10]);
    const lf_control::ClockSnapshot clock{result.clock.consumer_period};
    const lf_control::Math math{lostfound_common_math::bounded_exp};
    if(!lf_control::derive(next.internal,frame,clock,tables,result.targets,math))return false;
    if(!lf_control::derive_mix(result.targets,committed,result.mix))return false;
    if(!finite_targets(result.targets)||!finite_mix(result.mix))return false;
    state=next;output=result;return true;
}
static_assert(sizeof(State)==556&&sizeof(Output)==312,"aggregate ABI");
}
namespace {
bool aligned(const void* p) noexcept {return reinterpret_cast<std::uintptr_t>(p)%alignof(std::uint32_t)==0;}
bool overlap(const void* a,std::size_t an,const void* b,std::size_t bn) noexcept {
    const auto x=reinterpret_cast<std::uintptr_t>(a),y=reinterpret_cast<std::uintptr_t>(b);
    return x<y?y-x<an:x-y<bn;
}
}
extern "C" {
unsigned lf_control_system_state_bytes(){return sizeof(lf_control_system::State);}
unsigned lf_control_system_output_bytes(){return sizeof(lf_control_system::Output);}
unsigned lf_control_system_frame_bytes(){return sizeof(lf_control::ReceivedFrame);}
unsigned lf_control_system_tables_bytes(){return sizeof(lf_control::Tables);}
unsigned lf_control_system_committed_bytes(){return sizeof(lf_control::CommittedSnapshot);}
int lf_control_system_advance(lf_control_system::State* s,std::uint32_t n){
    return s&&aligned(s)&&lf_control_system::advance_audio_frames(*s,n)?0:-1;
}
int lf_control_system_capture(lf_control_system::State* s){
    return s&&aligned(s)&&lf_control_system::capture_edge(*s)?0:-1;
}
int lf_control_system_process(lf_control_system::State* s,const lf_control::ReceivedFrame* f,
    const lf_control::Tables* t,const lf_control::CommittedSnapshot* c,lf_control_system::Output* o){
    const void* pointers[5]={s,f,t,c,o};
    const std::size_t sizes[5]={sizeof(*s),sizeof(*f),sizeof(*t),sizeof(*c),sizeof(*o)};
    for(unsigned i=0;i<5;++i){
        if(!pointers[i]||!aligned(pointers[i]))return -1;
        for(unsigned j=0;j<i;++j)if(overlap(pointers[i],sizes[i],pointers[j],sizes[j]))return -1;
    }
    return lf_control_system::process_received_frame(*s,*f,*t,*c,*o)?0:-1;
}
}
