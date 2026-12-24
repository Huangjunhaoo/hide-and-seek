#pragma once
#include <cstddef>
#include <cstdint>

namespace lostfound_spectral {
constexpr std::size_t capture_frames=256, transform_frames=128, complex_bins=64;
struct State {
    float left_previous_input=0, left_previous_output=0;
    float right_previous_input=0, right_previous_output=0;
    std::uint32_t worker_ready=0, worker_index=0;
};
// Each channel has256capture entries followed by256overlap-add entries.
struct Buffers { float* left; float* right; };
struct Workspace {
    float time_and_synthesis[2][128]{};
    float spectrum_and_inverse[2][128]{};
    float magnitude[2][64]{};
    float phase[2][64]{}; // zero-vector atan2 preserves the previous value
};
struct Tables { float window[128]; float sine[513]; };
struct Parameters { float phase_cycles, depth, alt; std::uint32_t spread; };
struct SampleResult { float output[2]; float phase_gate, rate_factor, algorithm_tag; };

// Destructive, packed real FFT128 interface. Forward: input time data and
// output[0]=DC/output[1]=Nyquist, followed by complex bins1..63. Inverse takes
// that packing and produces128real values. Backend may mutate input.
using FFT128Function=void (*)(float* input,float* output,std::uint32_t inverse,void* context);
struct Backend { FFT128Function fft128; void* context; };

// Hard reset is a caller/test action, NOT the original mode5 recall behavior.
void hard_reset(State& state,Buffers buffers,Workspace& workspace);
// Actual original case5 preserves this component's owned state and buffers.
void mode5_preserve_owned(State&,Buffers,Workspace&);
void make_host_tables(Tables& tables);
int phase_approximation(float imaginary,float real,float& result);
float table_sine(float angle,const float* sine513);
float table_cosine(float angle,const float* sine513);
SampleResult sample(State& state,Buffers buffers,float left,float right,
                    std::uint32_t global_counter,std::uint32_t hold_boolean);
// All storage is caller-owned. Missing FFT returns-1 before any mutation.
// This worker component does not implement FFT128 or common phase/control/
// scheduler/EQ/Glue/route lifecycle. It is NOT an independently complete3B.
int worker(State& state,Buffers buffers,Workspace& workspace,const Tables& tables,
           const Parameters& parameters,Backend backend);
}
