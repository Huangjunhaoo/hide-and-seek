#pragma once
#include "initializer_dispatch.hpp"
#include "readable_shared_analysis.hpp"
#include "readable_glue_processor.hpp"
namespace lf_startup {
enum class MathProfile:std::uint32_t {reference_semantic=0,host=1};
struct FftShape {std::uint32_t real_length,complex_length,bit_reversal_entries;};
struct UnattributedBanks {std::uint32_t count_word;std::uint64_t coefficient_words[3][4];};
struct LimiterPreset {float threshold,ratio,slope;};
struct Numerics {
    float window512[512];
    float fft512_inputs[1024],fft128_inputs[256];
    FftShape fft512,fft128; // nooriginalpointers
    UnattributedBanks unattributed;
    float extra_impulse_targets[2][8];
    LimiterPreset output_limiter[2];
};
// Every object is caller-owned,persistent anddisjoint. Main/Shortbank,whole
// AudioFrame/controller/HAL/receiver state are notowned bythis module.
struct Borrowed {
    const lf_initializer::Bindings* kernels;
    const lf_initializer::FixedStorage* fixed_storage;
    SwellParameters* swell_parameters[2];PitchInternalParameters* pitch_parameters[2];
    EnsembleParameters* ensemble_parameters[2];ImpulseParameters* impulse_parameters[2];
    lf_gen::Params* gen_parameters[2];lostfound_spectral::Parameters* spectral_parameters[2];
    ImpulseAnalysis* impulse_targets[2];
    lf_gen::Globals* globals;
    ImpulseFrontendState* capture;ImpulseFrontendFilter* capture_filter;
    lf_analysis::State* analysis;lf_analysis::Workspace* analysis_workspace;
    lf_analysis::Tables* analysis_tables;
    GlueProcessorState* glue;lostfound_spectral::Tables* spectral_tables;
    Numerics* numeric;
};
// Only0<=angle<=2pi is needed/validated here; no arbitrarycosine API claim.
float reference_cosine(float angle) noexcept;
// Default audio uses the existing reference range; outside preserves std::cos.
float default_audio_cosine(float angle) noexcept;
bool make_window(float* output,std::uint32_t length,MathProfile) noexcept;
// Selective original BED0 behavior: preservesdetectorindex/gain/diagnosticlevel,
// controls/coefficient/fades; originaloutputlimiterpresets restored separately.
void bed0_owned(GlueProcessorState&,LimiterPreset output_presets[2]) noexcept;
// BAE0-owned numeric writes plusportableFFTtable/shape materialization. Requires
// caller fallbackfrequencies positivefinite; preserves allunwrittenleaf fields.
bool bae0_owned(const Borrowed&,MathProfile=MathProfile::reference_semantic) noexcept;
// Reset.data/BSS semantic seed ->BAE0/window128/BED0 ->slot0mode0..11 ->slot1.
// Thiscoldowned profile isnot fulloriginalboot or an audio-ready guarantee:
// actualTIMEfourpoles start0, below existingleaf APItested guard. No clamp.
bool initialize_owned(const Borrowed&,MathProfile=MathProfile::reference_semantic) noexcept;
}
extern "C" {
unsigned lf_startup_numerics_bytes();unsigned lf_startup_borrowed_bytes();
int lf_startup_window(float*,std::uint32_t,std::uint32_t profile);
int lf_startup_owned_initialize(const lf_startup::Borrowed*,std::uint32_t profile);
int lf_startup_bae0_owned(const lf_startup::Borrowed*,std::uint32_t profile);
void lf_startup_bed0_owned(GlueProcessorState*,lf_startup::LimiterPreset*);
}
