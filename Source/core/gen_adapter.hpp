#pragma once
#include "readable_audio_frame_orchestrator.hpp"
#include "readable_gen.hpp"
namespace lf_audio_frame {
// Explicit caller storage for the Gen11/11 profile only. It allocates/resets
// nothing and does not define the future cross-mode shared-byte-bank strategy.
struct GenContext {
    lf_gen::State slot[2];
    lf_gen::Globals globals;
    float* ring[2][2];
    float committed_spread[2];
};
int process_gen(State&,GenContext&,const int32_t input[2],const Targets&,Frame&,
                const lf_shared::Math& shared_math={},lf_gen::Cosine cosine=nullptr,lf_gen::Power power=nullptr);
}
extern "C" {
uint32_t lf_audio_frame_gen_context_size();
int lf_audio_frame_process_gen(lf_audio_frame::State*,lf_audio_frame::GenContext*,const int32_t*,const lf_audio_frame::Targets*,lf_audio_frame::Frame*,const lf_shared::Math*,lf_gen::Cosine,lf_gen::Power);
}
