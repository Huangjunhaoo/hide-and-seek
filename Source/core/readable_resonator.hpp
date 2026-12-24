#pragma once
#include <cstdint>
constexpr uint32_t resonator_voice_count=12,resonator_ring_size=32768,resonator_analysis_ring_size=4096,resonator_analysis_stages=32;
using ResonatorUnary=float(*)(float);
struct ResonatorMath {ResonatorUnary exp_fn=nullptr,sqrt_fn=nullptr;};
struct ResonatorLimiterParameters {float threshold=.800000011920929f,ratio=4.f,slope=.25f;};
struct ResonatorLimiterState {float gain=1.f,mean_square=0.f;};
struct ResonatorVoiceState {float activity=0.f,delay=0.f,carry[2]{},read_filter[2][4]{};ResonatorLimiterState limiter[2]{};};
struct ResonatorState {
    float octave=0.f,phase=0.f;uint32_t write_index=0;
    float input_history[2][4]{},output_history[2][4]{},last_internal_output[2]{},dc[2][2]{};
    ResonatorVoiceState voice[12]{};
};
// Shared background-analysis producer owns desired delays and 0/1 float flags.
// This audio kernel consumes/occasionally clears them; it does not run FFT/note selection.
struct ResonatorTargets {float active[12]{},desired_delay[12]{};};
struct ResonatorAnalysisCoefficients {float gain=0.f,feedback_one=0.f,feedback_two=0.f;};
struct ResonatorAnalysisState {
    float lowpass=0.f,phase=1.f,history[4]{};uint32_t write_index=0,used_this_frame=0;
    float previous_one[32]{},previous_two[32]{},last_intermediate[32]{};
};
struct ResonatorBuffers {float* main[2];float* analysis;}; // 2*32768 + shared4096 finite floats
struct ResonatorParameters {
    float modify=0.f,alt=0.f,time=0.f,onset_rate=0.f,hold=0.f;
    float wrapper_gate=1.f,configuration_gate=1.f,shared_transition=0.f,clip_blend=1.f,common_slew=0.f;
    uint32_t spread=0,analysis_stage_count=0;
    uint32_t voice_offset[12]={2388,2254,2128,2008,1896,1789,1689,1594,1504,1420,1340,1265};
    ResonatorLimiterParameters limiter[2][12]{};
    ResonatorAnalysisCoefficients analysis_coefficient[32]{};
};
struct ResonatorFrame {
    float output[2]{},shared_slew=0.f,feedback=0.f,read_lowpass=0.f,activity_step=0.f;
    uint32_t internal_ticks=0,captured=0,analysis_writes=0;
    float common_output_class=3.f,common_left_scale=1.f,common_right_scale=1.f;
};
// A deliberate clean reset; distinct from image C5B8's selective recall behavior.
void resonator_reset(ResonatorState&,ResonatorTargets&,ResonatorAnalysisState&,const ResonatorBuffers&);
// Only C5B8 writes belonging to this audio kernel: preserve octave/phase/write index,
// current+desired delays, carries/main rings and shared analysis state+ring.
// Actual C5B8 also clears foreign3338/5E2C/5E34 fields outside this owned subset.
void resonator_mode9_initialize(ResonatorState&,ResonatorTargets&,ResonatorParameters&);
// Caller resets shared analysis.used_this_frame once per wrapper frame and provides
// wrapper/common smooth controls and already processed input in internal audio units.
void resonator_process(ResonatorState&,ResonatorTargets&,ResonatorAnalysisState&,const ResonatorBuffers&,
                       const float input[2],const ResonatorParameters&,ResonatorFrame&,const ResonatorMath& math={});
extern "C" {
uint32_t readable_resonator_state_size();uint32_t readable_resonator_targets_size();uint32_t readable_resonator_analysis_size();
uint32_t readable_resonator_parameters_size();uint32_t readable_resonator_frame_size();uint32_t readable_resonator_buffers_size();
int readable_resonator_reset(ResonatorState*,ResonatorTargets*,ResonatorAnalysisState*,const ResonatorBuffers*);
int readable_resonator_mode9_initialize(ResonatorState*,ResonatorTargets*,ResonatorParameters*);
int readable_resonator_process(ResonatorState*,ResonatorTargets*,ResonatorAnalysisState*,const ResonatorBuffers*,const float*,const ResonatorParameters*,ResonatorFrame*,const ResonatorMath*);
int readable_resonator_process_block(ResonatorState*,ResonatorTargets*,ResonatorAnalysisState*,const ResonatorBuffers*,const float*,const ResonatorParameters*,const ResonatorParameters*,float*,uint32_t,const ResonatorMath*);
}
