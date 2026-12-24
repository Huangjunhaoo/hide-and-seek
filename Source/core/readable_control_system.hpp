#pragma once
#include "readable_clock_state.hpp"
#include "readable_internal_control.hpp"
namespace lf_control_system {
struct State { lf_clock::State clock{}; lf_control::State internal{}; };
struct Output { lf_clock::Frame clock{}; lf_control::Targets targets{}; lf_control::MixTargets mix{}; };
// Value-initialized State is a new clean aggregate state, not firmware mode init.
// Caller owns event ordering, accepted-frame coherence and committed snapshot.
// These functions do not receive MIDI, clear modes, initialize audio, or commit.
// false preserves all State/Output bytes, including when a later substep rejects.
// Numeric outputs must stay finite; no upper128 audio guard is added here.
bool valid(const State&) noexcept;
bool advance_audio_frames(State&,std::uint32_t frames=1) noexcept;
bool capture_edge(State&) noexcept;
bool process_received_frame(State&,const lf_control::ReceivedFrame&,const lf_control::Tables&,
                            const lf_control::CommittedSnapshot&,Output&) noexcept;
}
extern "C" {
unsigned lf_control_system_state_bytes();
unsigned lf_control_system_output_bytes();
unsigned lf_control_system_frame_bytes();
unsigned lf_control_system_tables_bytes();
unsigned lf_control_system_committed_bytes();
// All pointers must be live/aligned objects. State/output/read-input objects
// must not overlap. Return0success,-1atomic rejection, a new aggregate API status.
int lf_control_system_advance(lf_control_system::State*,std::uint32_t frames);
int lf_control_system_capture(lf_control_system::State*);
int lf_control_system_process(lf_control_system::State*,const lf_control::ReceivedFrame*,
                              const lf_control::Tables*,const lf_control::CommittedSnapshot*,
                              lf_control_system::Output*);
}
