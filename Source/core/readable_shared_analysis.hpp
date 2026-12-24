#pragma once
#include <cstdint>
namespace lf_analysis {
struct State {
    std::int32_t candidates[256],selected[256];
    float impulse_activity[2][4],impulse_target[2][4];
    std::int32_t impulse_count[2],active_count,selected_count;
    float note_activity[2][12],note_target[2][12];
    float frequency[256],slow_rms,previous[256],smoothed[256],magnitude[257],sum;
};
struct Workspace {float input[512],packed[512];};
struct Controls {float configuration_gate[2],input_fade[2];std::uint32_t hold[2],write_index;};
struct Tables {std::int32_t frequency_cap[12];float fallback_frequency[12];};
using Fft512=void(*)(float*,float*,void*);
using Unary=float(*)(float,void*);
// Window and transform tables/backend are explicitly caller supplied.
// Returns false on missing pointers/backend before state/workspace mutation.
bool process(State&,Workspace&,const float* ring4096,const float* window512,
             const Controls&,const Tables&,Fft512,void* fft_context,
             Unary log_function=nullptr,Unary exp_function=nullptr,void* math_context=nullptr) noexcept;
}
extern "C" unsigned lf_shared_analysis_state_bytes();
extern "C" int lf_shared_analysis_process(lf_analysis::State*,lf_analysis::Workspace*,const float*,const float*,
    const lf_analysis::Controls*,const lf_analysis::Tables*,lf_analysis::Fft512,void*,lf_analysis::Unary,lf_analysis::Unary,void*);
