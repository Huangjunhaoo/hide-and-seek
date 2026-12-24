#pragma once
#include "pure_engine.hpp"
#include "foreground_protocol.hpp"
namespace lf_engine {
// Two64-word halves:128interleaved signed31-bit words,64stereo frames.
// Current callback writes only its selected32-frame half. Caller serializes
// this numerical protocol; CoreAudio/MIDI/HAL and rate adaptation are outside.
// Explicit joined receive event; old2arg raw parser entry remains unchanged.
lf_receiver::Result receive_chunk(State&,lf_foreground::State&,const std::uint8_t chunk14[14]) noexcept;
struct AudioMailboxBuffers {std::int32_t input[128]{},output[128]{};};
struct ForegroundFrame {
    lf_foreground::Frame schedule;
    lf_audio_frame::Frame last_audio;
    std::uint32_t audio_frames=0;
};
struct ForegroundMath {
    Math audio;
    lf_analysis::Unary analysis_log=nullptr,analysis_exp=nullptr;
    void* analysis_math_context=nullptr;
};
// Null analysis math selects the independently reconstructed bounded exp and
// positive log, not an original-code callback. Audio defaults retain each
// kernel's separately documented host-math differences and guard domains.
lf_analysis::Controls analysis_controls(const State&,std::uint32_t capture_snapshot) noexcept;
int foreground_once(State&,lf_foreground::State&,AudioMailboxBuffers&,
                    ForegroundFrame&,const ForegroundMath& math={});
}
