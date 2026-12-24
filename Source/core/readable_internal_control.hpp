#pragma once
#include <cstdint>
namespace lf_control {
struct ReceivedFrame {std::uint8_t byte[14]{};std::uint32_t extended[9]{};};
struct State {float hemisphere[2]{};}; // valid prior0/1; independent from Modify amount
struct ClockSnapshot {float effective_period=16384.f;}; // internal period after caller source filter, not BPM/seconds
struct Tables {
 float subdivision[14]={.125f,.25f,.33333298563957214f,.5f,.6666666865348816f,.75f,1.f,1.3333333730697632f,1.5f,2.f,3.f,4.f,8.f,8.f};
 float delay[14]={.125f,.25f,.33333298563957214f,.5f,.6666666865348816f,.75f,1.f,1.3333333730697632f,1.5f,2.f,3.f,4.f,8.f,8.f};
};
using Unary=float(*)(float);
struct Math {Unary exp_function=nullptr;};
struct SlotTargets {
 float time=0.f,modify=0.f,alt=0.f;
 float resampler_time=0.f,phase_rate=0.f,alt_rate=0.f,onset_rate=0.f,subdivision=0.f;
 float clip_blend=1.f,spread=0.f;
 std::uint32_t pending_mode=0,hold=0,engaged=0,amount_active=0,time_index=0,alt_index=0;
};
struct Targets {
 float normalized_front[6]{}; // byte1,2,3,4,5,6 => timeL,mix,timeR,ModifyL,blend,ModifyR
 float normalized_extended[6]{}; // ext0..5 =>altL,spill,altR,eqL,glue,eqR
 float wet_volume=0.f,period=0.f,common_slew=0.f,qbase=0.f;
 SlotTargets slot[2]{};
 std::uint32_t route=0,clock_source=0,free_clock=0,flag10_bit1=0,flag11_bit4=0,flag11_bit7=0;
 std::int32_t selector[3]{}; // low/middle/high raw2bits minus1; external menu bridge unknown
 std::uint32_t extended_mirror[2]{}; // ext7/8 copied as internal mirrors only
};
// Declared post-receive numeric sublayer. Does not receive C4 packets, update
// extended[index], vote/read clocks, run mode clear/initializers or audio smoothing.
// Legal family/route selector fields are1..3; invalid code returns false without mutation.
// Raw bytes remain0..255. Caller supplies already-resolved period for source1/2.
bool derive(State&,const ReceivedFrame&,const ClockSnapshot&,const Tables&,Targets&,const Math& math={}) noexcept;
}
extern "C" {
unsigned lf_internal_control_state_bytes();unsigned lf_internal_control_frame_bytes();unsigned lf_internal_control_targets_bytes();unsigned lf_internal_control_tables_bytes();
int lf_internal_control_derive(lf_control::State*,const lf_control::ReceivedFrame*,const lf_control::ClockSnapshot*,const lf_control::Tables*,lf_control::Targets*,const lf_control::Math*);
}

namespace lf_control {
struct CommittedSnapshot {
 std::uint32_t mode[2]{},route=0,flag10_bit1=0;
 float spread[2]{};std::uint32_t request[2]{};
};
struct MixTargets {
 float blend_gain[2]{},blend_target[2]{};
 float dry_mix=0.f,wet_mix=0.f,shared_gate_target=0.f;
 float spill_normalizer=1.f,spill_gain=0.f,eq_target[2]{},glue=0.f,engagement_delta=0.f;
 std::uint32_t request[2]{};
};
struct MixMath {Unary sqrt_function=nullptr;};
// Consumes Targets returned by derive plus committed caller state. Only derives
// pre-clear gains and latched transition requests; does not clear rings or commit.
bool derive_mix(const Targets&,const CommittedSnapshot&,MixTargets&,const MixMath& math={}) noexcept;
}
extern "C" unsigned lf_internal_control_mix_bytes();
extern "C" unsigned lf_internal_control_committed_bytes();
extern "C" int lf_internal_control_derive_mix(const lf_control::Targets*,const lf_control::CommittedSnapshot*,lf_control::MixTargets*,const lf_control::MixMath*);
