#pragma once
#include "readable_control_system.hpp"
#include "mode_transition.hpp"
namespace lf_control_lifecycle {
namespace transition=lf::mode_transition;
struct State {lf_control_system::State controller{};transition::State transition{};};
struct Output {lf_control_system::Output control{};transition::Frame transition{};};
// Serial caller event ordering; zero initialization is newstate,not mode init.
bool valid(const State&) noexcept;
bool advance_audio_frames(State&,std::uint32_t frames=1) noexcept;
bool capture_edge(State&) noexcept;
// Failure only before any state/output/payload/callback sideeffects. Success
// commits control metadata,then runs clear directly on persistent state. The
// synchronous callback sees each committed mode before the following-slot test.
// Callback must not throw or modify Lifecycle state,readonly poll objects,
// Output,or buffer descriptors; it may readcommittedstate and write payloads
// and external audio state. Caller must prevalidate callback bindings/storage.
// Callback effects are not rollbackable or converted to atomic rejection.
// All objects/spans must be live and disjoint; mode_fade may be any finitefloat.
bool process_received_frame(State&,const lf_control::ReceivedFrame&,const lf_control::Tables&,
                            const transition::Inputs&,const transition::Buffers&,
                            transition::Initializer,void* context,Output&) noexcept;
}
extern "C" {
unsigned lf_control_lifecycle_state_bytes();unsigned lf_control_lifecycle_output_bytes();
unsigned lf_control_lifecycle_inputs_bytes();unsigned lf_control_lifecycle_buffers_bytes();
int lf_control_lifecycle_advance(lf_control_lifecycle::State*,std::uint32_t);
int lf_control_lifecycle_capture(lf_control_lifecycle::State*);
// 0success,-1preflightrejection. These statuses are new aggregateAPI behavior.
int lf_control_lifecycle_poll(lf_control_lifecycle::State*,const lf_control::ReceivedFrame*,
    const lf_control::Tables*,const lf::mode_transition::Inputs*,const lf::mode_transition::Buffers*,
    lf::mode_transition::Initializer,void*,lf_control_lifecycle::Output*) noexcept;
}
