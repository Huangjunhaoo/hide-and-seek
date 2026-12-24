#pragma once
#include "readable_glue_processor.hpp"
#include "readable_eq.hpp"
namespace lf_shared {
using Pair=lostfound_eq::Pair;
struct SlotState {
 lostfound_eq::State equalizer{};
 lostfound_eq::Coefficients coefficients{};
 float eq_position=.5f,bus_weight=0.f,engage_fade=0.f,mode_fade=1.f;
 float hold_mix=0.f,amount_fade=0.f,input_level=0.f,amount_consumer=0.f;
};
struct State {
 GlueProcessorState glue{};
 SlotState slot[2];
 float input_fade=1.f,serial_wet_mix=1.f,serial_dry_mix=0.f;
 Pair leaf_scratch{},slot_input[2]{},slot_output[2]{};
 uint32_t write_index=0;
};
// Already-smoothed Modify and selected_slew are supplied at the leaf boundary.
// Parameter/phase/clock producers and mode initialization are caller-owned.
struct SlotTargets {
 float eq_target=.5f,bus_weight_target=0.f,modify_consumer=0.f,selected_slew=.001f;
 uint32_t mode=12,engage=0,hold=0,changing=0,clear=0;
};
struct Targets {
 GlueProcessorTargets glue{};
 float input_fade_step=0.f,serial_wet_target=1.f,serial_dry_target=0.f;
 SlotTargets slot[2];
 uint32_t route=1,configuration_override=0;
};
struct LeafRequest {
 uint32_t slot=0,mode=12,write_index=0;
 Pair dry_input{},input{};
 float hold_mix=0.f,amount_consumer=0.f,input_level=0.f,eq_position=0.f;
};
struct LeafResult {Pair wet{};float amount_consumer_after=0.f;};
using LeafFunction=int(*)(const LeafRequest*,LeafResult*,void*);
struct Math {GlueStreamMath glue{};lostfound_eq::ExpFunction eq_exp=nullptr;void* eq_context=nullptr;};
struct Frame {
 Pair dry{},slot_input[2]{},leaf_input[2]{},leaf_output[2]{},eq_output[2]{},bus{};
 GlueProcessorFrame glue{};
 float eq_gate=0.f;
 uint32_t slot_order[2]{},write_index=0;
};
// A callback is invoked in the original route order for each mode0..11 leaf.
// Mode12 keeps the shared previous leaf scratch without invoking the callback.
// This is the shared digital chain only, never a full-pedal implementation.
int process(State&,const int32_t input[2],const Targets&,LeafFunction,void*,Frame&,const Math& math={});
}
extern "C" {
uint32_t readable_shared_chain_state_size();uint32_t readable_shared_chain_slot_size();uint32_t readable_shared_chain_targets_size();uint32_t readable_shared_chain_frame_size();uint32_t readable_shared_chain_request_size();uint32_t readable_shared_chain_result_size();
void readable_shared_chain_reset(lf_shared::State*);
int readable_shared_chain_process(lf_shared::State*,const int32_t*,const lf_shared::Targets*,lf_shared::LeafFunction,void*,lf_shared::Frame*,const lf_shared::Math*);
int readable_shared_chain_process_block(lf_shared::State*,const int32_t*,const lf_shared::Targets*,const lf_shared::Targets*,lf_shared::LeafFunction,void*,float*,int32_t*,uint32_t,const lf_shared::Math*);
}
