#include "readable_control_lifecycle.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace {
struct Range {std::uintptr_t begin,end;};
bool range(const void* pointer,std::size_t size,Range& out) noexcept {
    const auto start=reinterpret_cast<std::uintptr_t>(pointer);
    if(!pointer||start>std::numeric_limits<std::uintptr_t>::max()-size)return false;
    out={start,start+size};return true;
}
bool overlap(const Range& a,const Range& b) noexcept {return a.begin<b.end&&b.begin<a.end;}
bool object_ranges(const void* const objects[6],Range ranges[6]) noexcept {
    const std::size_t sizes[6]={sizeof(lf_control_lifecycle::State),sizeof(lf_control::ReceivedFrame),
        sizeof(lf_control::Tables),sizeof(lf::mode_transition::Inputs),sizeof(lf::mode_transition::Buffers),sizeof(lf_control_lifecycle::Output)};
    const std::size_t alignment[6]={alignof(lf_control_lifecycle::State),alignof(lf_control::ReceivedFrame),
        alignof(lf_control::Tables),alignof(lf::mode_transition::Inputs),alignof(lf::mode_transition::Buffers),alignof(lf_control_lifecycle::Output)};
    for(unsigned i=0;i<6;++i){
        if(reinterpret_cast<std::uintptr_t>(objects[i])%alignment[i]||!range(objects[i],sizes[i],ranges[i]))return false;
        for(unsigned j=0;j<i;++j)if(overlap(ranges[i],ranges[j]))return false;
    }
    return true;
}
bool payload_ranges(const lf::mode_transition::Buffers& buffers,const Range objects[6]) noexcept {
    Range previous[8];
    for(unsigned i=0;i<8;++i){
        const auto pointer=i<4?buffers.main[i/2][i%2]:buffers.short_ring[(i-4)/2][(i-4)%2];
        if(!range(pointer,i<4?131072u:32768u,previous[i]))return false;
        for(unsigned j=0;j<i;++j)if(overlap(previous[i],previous[j]))return false;
        for(unsigned j=0;j<6;++j)if(overlap(previous[i],objects[j]))return false;
    }
    return true;
}
bool transition_valid(const lf::mode_transition::State& state) noexcept {
    if(state.route_actual>2||state.route_target>2||state.common_flag_actual>1||state.common_flag_target>1)return false;
    for(const auto& slot:state.slot){
        if(slot.request>1||slot.clearing>255||slot.clear_index>=32768||slot.current_mode>12||slot.pending_mode>12)return false;
        if(!(slot.spread_actual>=0.f&&slot.spread_actual<=1.f&&slot.spread_target>=0.f&&slot.spread_target<=1.f))return false;
    }
    return true;
}
}
namespace lf_control_lifecycle {
bool valid(const State& state) noexcept {return lf_control_system::valid(state.controller)&&transition_valid(state.transition);}
bool advance_audio_frames(State& state,std::uint32_t count) noexcept {
    return valid(state)&&lf_control_system::advance_audio_frames(state.controller,count);
}
bool capture_edge(State& state) noexcept {return valid(state)&&lf_control_system::capture_edge(state.controller);}
bool process_received_frame(State& state,const lf_control::ReceivedFrame& frame,const lf_control::Tables& tables,
    const transition::Inputs& inputs,const transition::Buffers& buffers,transition::Initializer initialize,void* context,Output& output) noexcept {
    const void* objects[6]={&state,&frame,&tables,&inputs,&buffers,&output};Range spans[6];
    if(!initialize||!object_ranges(objects,spans)||!payload_ranges(buffers,spans)||!valid(state))return false;
    for(float fade:inputs.mode_fade)if(!std::isfinite(fade))return false;
    lf_control::CommittedSnapshot committed{};
    committed.route=state.transition.route_actual;committed.flag10_bit1=state.transition.common_flag_actual;
    for(unsigned k=0;k<2;++k){
        committed.mode[k]=state.transition.slot[k].current_mode;
        committed.spread[k]=state.transition.slot[k].spread_actual;
        committed.request[k]=state.transition.slot[k].request;
    }
    auto controller=state.controller;lf_control_system::Output control{};
    if(!lf_control_system::process_received_frame(controller,frame,tables,committed,control))return false;
    auto next_transition=state.transition;
    for(unsigned k=0;k<2;++k){
        next_transition.slot[k].pending_mode=control.targets.slot[k].pending_mode;
        next_transition.slot[k].spread_target=control.targets.slot[k].spread;
        next_transition.slot[k].request=control.mix.request[k];
    }
    next_transition.route_target=control.targets.route;next_transition.common_flag_target=control.targets.flag10_bit1;
    if(!transition_valid(next_transition))return false;
    // End of preflight. No negative status/rollback is promised after this
    // commit point. Keep state visible to each synchronous initializer.
    state.controller=controller;state.transition=next_transition;output.control=control;
    transition::process(state.transition,inputs,buffers,initialize,context,output.transition);
    return true;
}
static_assert(sizeof(State)==628&&sizeof(Output)==360,"LifecycleABI");
}
extern "C" {
unsigned lf_control_lifecycle_state_bytes(){return sizeof(lf_control_lifecycle::State);}
unsigned lf_control_lifecycle_output_bytes(){return sizeof(lf_control_lifecycle::Output);}
unsigned lf_control_lifecycle_inputs_bytes(){return sizeof(lf::mode_transition::Inputs);}
unsigned lf_control_lifecycle_buffers_bytes(){return sizeof(lf::mode_transition::Buffers);}
int lf_control_lifecycle_advance(lf_control_lifecycle::State* state,std::uint32_t count){
    return state&&reinterpret_cast<std::uintptr_t>(state)%alignof(lf_control_lifecycle::State)==0&&lf_control_lifecycle::advance_audio_frames(*state,count)?0:-1;
}
int lf_control_lifecycle_capture(lf_control_lifecycle::State* state){
    return state&&reinterpret_cast<std::uintptr_t>(state)%alignof(lf_control_lifecycle::State)==0&&lf_control_lifecycle::capture_edge(*state)?0:-1;
}
int lf_control_lifecycle_poll(lf_control_lifecycle::State* state,const lf_control::ReceivedFrame* frame,
    const lf_control::Tables* tables,const lf::mode_transition::Inputs* inputs,const lf::mode_transition::Buffers* buffers,
    lf::mode_transition::Initializer initialize,void* context,lf_control_lifecycle::Output* output) noexcept {
    const void* objects[6]={state,frame,tables,inputs,buffers,output};Range spans[6];
    if(!initialize||!object_ranges(objects,spans))return -1;
    return lf_control_lifecycle::process_received_frame(*state,*frame,*tables,*inputs,*buffers,initialize,context,*output)?0:-1;
}
}
