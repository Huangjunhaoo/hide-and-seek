#pragma once
#include "readable_control_lifecycle.hpp"
#include "readable_audio_frame_orchestrator.hpp"
namespace lf_control_audio_bridge {
// Deliberately no initializer header: this is a caller adapter value,not a
// second persistent state or a linked InitializerDispatcher implementation.
struct InitializerCallerInputs {float subdivision[2],hold_consumer[2],actual_spread[2];};
// Trusted read-only raw projection,not numeric validation or a DSP step.
// Caller supplies coherent/current sourceobjects. Output is separate/live.
// Float bits are copied without clamping,arithmetic or unrelated-state scans.
void make_audio_targets(const lf_control_lifecycle::State&,const lf_control_lifecycle::Output&,
                        const lf_audio_frame::State&,lf_audio_frame::Targets&) noexcept;
// Call again at EACH initializer callback after the clear worker's current
// commits. Nevercache actual_spread or this value before the poll/clear step.
void make_initializer_caller_inputs(const lf_control_lifecycle::State&,const lf_control_lifecycle::Output&,
                                    const lf_audio_frame::State&,InitializerCallerInputs&) noexcept;
}
extern "C" {
unsigned lf_control_audio_bridge_targets_bytes();unsigned lf_control_audio_bridge_initializer_bytes();
unsigned lf_control_audio_bridge_lifecycle_state_bytes();unsigned lf_control_audio_bridge_lifecycle_output_bytes();unsigned lf_control_audio_bridge_audio_state_bytes();
// 0copied,-1null/alignment/declared output-overlap/range rejection before any
// write. No logical/numeric-domain validation or arbitrary bad-pointer guarantee.
int lf_control_audio_bridge_map(const lf_control_lifecycle::State*,const lf_control_lifecycle::Output*,
    const lf_audio_frame::State*,lf_audio_frame::Targets*) noexcept;
int lf_control_audio_bridge_initializer(const lf_control_lifecycle::State*,const lf_control_lifecycle::Output*,
    const lf_audio_frame::State*,lf_control_audio_bridge::InitializerCallerInputs*) noexcept;
}
