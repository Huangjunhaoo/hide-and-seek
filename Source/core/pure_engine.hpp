#pragma once
#include "kernel_rack.hpp"
#include "kernel_rack_bindings.hpp"
#include "initializer_dispatch.hpp"
#include "readable_control_receiver.hpp"
#include "readable_control_audio_bridge.hpp"
#include "readable_fft128.hpp"
#include "readable_fft512.hpp"

namespace lf_engine {
// Own all persistent numerical objects. An ordinary C++ construction is NOT
// an emulation of original reset/.data/BAE0/BED0/24-initializer startup.
// No stored pointers: contexts and bindings are borrowed for each event.
struct State {
    lf_receiver::State receiver;
    lf_control_lifecycle::State lifecycle;
    lf_control_lifecycle::Output last_control;
    lf_audio_frame::State audio;
    lf_rack::State rack;
    lf_buffers::Bank bank;
    lf_initializer::LegacyAux legacy[2];
    float swell_rms[2][2][256]{};
    float impulse_rms[2][2][2048]{};
    float phaser[2][2][64]{};
    float capture_ring[4096]{};
    lostfound_spectral::Workspace spectral_workspace;
    lostfound_spectral::Tables spectral_tables;
    lostfound_fft128::Tables fft128_tables;
    lostfound_fft512::Tables fft512_tables;
    lf_analysis::State analysis;
    lf_analysis::Workspace analysis_workspace;
    lf_analysis::Tables analysis_tables;
    float analysis_window[512]{};
    lf_control::Tables control_tables;
    int initializer_status = 0;
};
struct Math {lf_rack::Math kernels;lf_shared::Math shared;};
lf_initializer::Bindings initializer_bindings(State&) noexcept;
lf_initializer::FixedStorage initializer_storage(State&) noexcept;
lf_rack::Storage kernel_storage(State&) noexcept;
lf_receiver::Result receive_chunk(State&,const std::uint8_t chunk14[14]) noexcept;
void received_frame(const State&,lf_control::ReceivedFrame&) noexcept;
// Explicit caller events. No invented UART, clock, FFT, poll or interrupt
// cadence. advance_audio_frames remains a distinct original-counter event.
bool advance_audio_frames(State&,std::uint32_t frames=1) noexcept;
bool capture_edge(State&) noexcept;
bool poll_received_frame(State&,const lf_control::ReceivedFrame&) noexcept;
bool poll_receiver_snapshot(State&) noexcept;
int audio_frame(State&,const std::int32_t input[2],lf_audio_frame::Frame&,const Math& math={});
// The producer's gate/fade/hold/write-index inputs remain explicit until the
// foreground caller schedule/projection is independently validated.
int analysis_worker(State&,const lf_analysis::Controls&,
    lf_analysis::Unary log=nullptr,lf_analysis::Unary exp=nullptr,void* math_context=nullptr);
int spectral_worker(State&,std::uint32_t slot);
}
