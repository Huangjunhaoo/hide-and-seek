#include "readable_control_audio_bridge.hpp"
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace lf_control_audio_bridge {
namespace {void copy(float& destination,const float& source) noexcept {std::memcpy(&destination,&source,sizeof(float));}}
void make_audio_targets(const lf_control_lifecycle::State& lifecycle,const lf_control_lifecycle::Output& control,
                        const lf_audio_frame::State& audio,lf_audio_frame::Targets& output) noexcept {
    const auto& targets=control.control.targets;const auto& mix=control.control.mix;
    lf_audio_frame::Targets result{};
    copy(result.shared.glue.normalized_glue,mix.glue);
    copy(result.shared.glue.dry_mix,mix.dry_mix);copy(result.shared.glue.wet_mix,mix.wet_mix);
    copy(result.shared.glue.master_wet,targets.wet_volume);copy(result.shared.glue.effect_gate_selector,mix.shared_gate_target);
    copy(result.shared.input_fade_step,mix.engagement_delta);
    copy(result.shared.serial_wet_target,mix.spill_normalizer);copy(result.shared.serial_dry_target,mix.spill_gain);
    for(unsigned slot=0;slot<2;++slot){
        auto& out=result.shared.slot[slot];const auto& current=lifecycle.transition.slot[slot];const auto& target=targets.slot[slot];
        copy(out.eq_target,mix.eq_target[slot]);copy(out.bus_weight_target,mix.blend_target[slot]);
        copy(out.modify_consumer,audio.control.slot[slot].modify);copy(out.selected_slew,audio.selected_slew[slot]);
        out.mode=current.current_mode;out.engage=target.engaged;out.hold=target.hold;out.changing=current.request;out.clear=current.clearing;
        copy(result.normalized[slot].time,target.time);copy(result.normalized[slot].modify,target.modify);copy(result.normalized[slot].alt,target.alt);
        copy(result.time_interval_target[slot],target.resampler_time);
        copy(result.phase.base_rate[slot],target.phase_rate);copy(result.phase.subdivision[slot],target.subdivision);
    }
    result.shared.route=lifecycle.transition.route_actual;result.shared.configuration_override=lifecycle.transition.common_flag_actual;
    result.phase.free_clock=targets.free_clock;output=result;
}
void make_initializer_caller_inputs(const lf_control_lifecycle::State& lifecycle,const lf_control_lifecycle::Output& control,
                                    const lf_audio_frame::State& audio,InitializerCallerInputs& output) noexcept {
    InitializerCallerInputs result{};
    for(unsigned slot=0;slot<2;++slot){
        copy(result.subdivision[slot],control.control.targets.slot[slot].subdivision);
        copy(result.hold_consumer[slot],audio.shared.slot[slot].hold_mix);
        copy(result.actual_spread[slot],lifecycle.transition.slot[slot].spread_actual);
    }
    output=result;
}
static_assert(sizeof(lf_control_lifecycle::State)==628&&sizeof(lf_control_lifecycle::Output)==360);
static_assert(sizeof(lf_audio_frame::State)==2560&&sizeof(lf_audio_frame::Targets)==164&&sizeof(InitializerCallerInputs)==24);
}
namespace {
struct Span {std::uintptr_t begin,end;};
bool span(const void* pointer,std::size_t size,std::size_t alignment,Span& out) noexcept {
    const auto address=reinterpret_cast<std::uintptr_t>(pointer);
    if(!pointer||address%alignment||address>std::numeric_limits<std::uintptr_t>::max()-size)return false;
    out={address,address+size};return true;
}
bool overlaps(const Span& a,const Span& b) noexcept{return a.begin<b.end&&b.begin<a.end;}
template<typename Output> bool pointers(const lf_control_lifecycle::State* state,const lf_control_lifecycle::Output* control,
                                        const lf_audio_frame::State* audio,Output* output) noexcept {
    Span sources[3],destination;
    if(!span(state,sizeof(*state),alignof(lf_control_lifecycle::State),sources[0])||
       !span(control,sizeof(*control),alignof(lf_control_lifecycle::Output),sources[1])||
       !span(audio,sizeof(*audio),alignof(lf_audio_frame::State),sources[2])||
       !span(output,sizeof(*output),alignof(Output),destination))return false;
    for(const auto& source:sources)if(overlaps(source,destination))return false;
    return true;
}
}
extern "C" {
unsigned lf_control_audio_bridge_targets_bytes(){return sizeof(lf_audio_frame::Targets);}
unsigned lf_control_audio_bridge_initializer_bytes(){return sizeof(lf_control_audio_bridge::InitializerCallerInputs);}
unsigned lf_control_audio_bridge_lifecycle_state_bytes(){return sizeof(lf_control_lifecycle::State);}
unsigned lf_control_audio_bridge_lifecycle_output_bytes(){return sizeof(lf_control_lifecycle::Output);}
unsigned lf_control_audio_bridge_audio_state_bytes(){return sizeof(lf_audio_frame::State);}
int lf_control_audio_bridge_map(const lf_control_lifecycle::State* state,const lf_control_lifecycle::Output* control,
    const lf_audio_frame::State* audio,lf_audio_frame::Targets* output) noexcept {
    if(!pointers(state,control,audio,output))return -1;
    lf_control_audio_bridge::make_audio_targets(*state,*control,*audio,*output);return 0;
}
int lf_control_audio_bridge_initializer(const lf_control_lifecycle::State* state,const lf_control_lifecycle::Output* control,
    const lf_audio_frame::State* audio,lf_control_audio_bridge::InitializerCallerInputs* output) noexcept {
    if(!pointers(state,control,audio,output))return -1;
    lf_control_audio_bridge::make_initializer_caller_inputs(*state,*control,*audio,*output);return 0;
}
}
