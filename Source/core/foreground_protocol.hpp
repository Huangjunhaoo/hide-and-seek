#pragma once
#include <cstdint>
namespace lf_foreground {
struct State {
    std::uint16_t offset_words=0;
    std::uint8_t pending=0,reserved=0;
    std::uint32_t capture_snapshot=0;
};
// Borrow persistent typed mirrors. Original clearing/ready values are bytes;
// these views use each component's explicitly zero-extended uint32 fields.
struct Views {
    const std::uint32_t* clearing[2];
    const std::uint32_t* capture_ready;
    const std::uint32_t* capture_index;
    const std::uint32_t* spectral_ready[2];
};
using AudioBlock=int(*)(std::uint16_t offset_words,void*);
using Analysis=int(*)(std::uint32_t capture_snapshot,void*);
using Control=int(*)(void*);
using Spectral=int(*)(std::uint32_t slot,void*);
struct Callbacks {AudioBlock audio;Analysis analysis;Control control;Spectral spectral;void* context;};
struct Frame {
    std::uint32_t count=0,order[5]{}; // audio0,analysis1,control2,spectralL3/R4
    std::uint32_t offset_used=0,capture_snapshot=0;
    std::int32_t callback_status=0;
};
// Original callbacks store pending before offset; no queue or overrun counter.
void post_half(State&) noexcept;
void post_full(State&) noexcept;
// One bounded, serialized foreground iteration. Audio callback owns32frames;
// control includes its clear worker. Every condition is read at its original
// boundary, after preceding callback effects. A posted event during audio is
// cleared when audio returns, as in the image. No interrupt/timing simulation.
// Invalid pointers reject before mutation. Callback failures are new caller
// diagnostics after partial progress, not rollback or firmware error behavior.
int process(State&,const Views&,const Callbacks&,Frame&) noexcept;
}
extern "C" {
unsigned lf_foreground_state_bytes();unsigned lf_foreground_views_bytes();unsigned lf_foreground_frame_bytes();
int lf_foreground_process(lf_foreground::State*,const lf_foreground::Views*,const lf_foreground::Callbacks*,lf_foreground::Frame*);
}
