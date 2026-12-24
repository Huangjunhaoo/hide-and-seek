#pragma once
#include "readable_shared_chain.hpp"
#include "readable_audio_control.hpp"
namespace lf_audio_frame {
struct State {
    lf_shared::State shared;
    lostfound_audio_control::State control;
    float selected_slew[2];
};
struct Targets {
    lf_shared::Targets shared;
    lostfound_audio_control::NormalizedTargets normalized[2];
    float time_interval_target[2];
    lostfound_audio_control::PhaseTargets phase;
};
struct Request {
    lf_shared::LeafRequest audio;
    float time,modify,alt,time_interval,phase,phase_step,base_rate,mode_rate_factor,applied_subdivision;
    uint32_t raw_hold;
};
struct Result {
    lf_shared::LeafResult audio;
    float selected_slew;
    uint32_t active_voices;
    uint32_t frontend_ready;
};
using Leaf=int(*)(const Request*,Result*,void*);
struct Frame { lf_shared::Frame shared;uint32_t leaf_calls; };
// Pure stage protocol, supplied to caller implementations as named state.
// Glue controls advance at begin, routing/prefix at request, shared scratch at
// accept, postmetadata between accept/finish_slot, and EQ before the next slot.
struct Stages {
    lf_shared::Targets targets;
    lf_shared::Frame frame;
    lf_shared::LeafRequest request;
    float serial_dry_gain;
    uint32_t order[2],serial,completed,stage;
};
int begin_frame(lf_shared::State&,const int32_t input[2],const lf_shared::Targets&,Stages&);
int request_slot(lf_shared::State&,Stages&,uint32_t slot,lf_shared::LeafRequest&);
int accept_leaf(lf_shared::State&,Stages&,const lf_shared::LeafResult*);
int finish_slot(lf_shared::State&,Stages&,const lf_shared::Math&);
int finish_frame(lf_shared::State&,Stages&,lf_shared::Frame&,const lf_shared::Math&);
// Control targets and leaf DSP implementations remain explicit caller inputs.
// No rings, RNG, analysis worker, init/clear or CC/clock producer is owned here.
// Failed calls may retain earlier stage mutations; no implicit rollback.
int process(State&,const int32_t input[2],const Targets&,Leaf,void*,Frame&,const lf_shared::Math& math={});
}
extern "C" {
uint32_t lf_audio_frame_state_size();uint32_t lf_audio_frame_targets_size();uint32_t lf_audio_frame_request_size();uint32_t lf_audio_frame_result_size();uint32_t lf_audio_frame_frame_size();
int lf_audio_frame_process(lf_audio_frame::State*,const int32_t*,const lf_audio_frame::Targets*,lf_audio_frame::Leaf,void*,lf_audio_frame::Frame*,const lf_shared::Math*);
}
