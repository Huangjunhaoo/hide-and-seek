#include "readable_glue_processor.hpp"
#include <type_traits>

static_assert(std::is_standard_layout<GlueProcessorState>::value,"FFI layout must remain explicit");
static_assert(sizeof(GlueProcessorTargets)==5*sizeof(float),"five normalized targets");

void glue_processor_process(GlueProcessorState& s,const float* dry,const float* bus,
                            const GlueProcessorTargets& t,GlueProcessorFrame& result,
                            const GlueStreamMath& math) {
    // Capture both channels before any output writes, supporting exact alias
    // of interleaved limited output with either floating-point input buffer.
    const float dry_sample[2]={dry[0],dry[1]};
    const float bus_sample[2]={bus[0],bus[1]};
    glue_stream_control_step(s.stream,t.normalized_glue);
    const GlueOutputTargets output_targets{t.dry_mix,t.effect_gate_selector,t.wet_mix,t.master_wet};
    output_smooth_controls(s.output_controls,output_targets);
    glue_stream_bus_step(s.stream,bus_sample,result.glue_bus,math);
    const GlueOutputLimiterParameters parameters[2]{};
    result.output=output_process_pair(dry_sample,result.glue_bus,s.output_controls,parameters,s.limiter);
}

void glue_processor_process_block(GlueProcessorState& s,const float* dry,const float* bus,
                                  const GlueProcessorTargets* per_frame,const GlueProcessorTargets* constant,
                                  float* limited,int32_t* pcm,uint32_t frames,const GlueStreamMath& math) {
    for(uint32_t n=0;n<frames;++n) {
        const GlueProcessorTargets target=per_frame?per_frame[n]:(constant?*constant:GlueProcessorTargets{});
        GlueProcessorFrame result;
        glue_processor_process(s,dry+2*n,bus+2*n,target,result,math);
        if(limited){limited[2*n]=result.output.limited[0];limited[2*n+1]=result.output.limited[1];}
        if(pcm){pcm[2*n]=result.output.pcm[0];pcm[2*n+1]=result.output.pcm[1];}
    }
}

extern "C" uint32_t readable_glue_processor_state_size(){return sizeof(GlueProcessorState);}
extern "C" uint32_t readable_glue_processor_targets_size(){return sizeof(GlueProcessorTargets);}
extern "C" uint32_t readable_glue_processor_frame_size(){return sizeof(GlueProcessorFrame);}
extern "C" uint32_t readable_glue_processor_stream_offset(){return offsetof(GlueProcessorState,stream);}
extern "C" uint32_t readable_glue_processor_controls_offset(){return offsetof(GlueProcessorState,output_controls);}
extern "C" uint32_t readable_glue_processor_limiters_offset(){return offsetof(GlueProcessorState,limiter);}
extern "C" void readable_glue_processor_reset(GlueProcessorState* s){*s=GlueProcessorState{};}
extern "C" void readable_glue_processor_process(GlueProcessorState* s,const float* dry,const float* bus,
                                                const GlueProcessorTargets* target,GlueProcessorFrame* result,
                                                const GlueStreamMath* math) {
    glue_processor_process(*s,dry,bus,target?*target:GlueProcessorTargets{},*result,math?*math:GlueStreamMath{});
}
extern "C" void readable_glue_processor_process_block(GlueProcessorState* s,const float* dry,const float* bus,
                                                      const GlueProcessorTargets* per_frame,
                                                      const GlueProcessorTargets* constant,
                                                      float* limited,int32_t* pcm,uint32_t frames,
                                                      const GlueStreamMath* math) {
    glue_processor_process_block(*s,dry,bus,per_frame,constant,limited,pcm,frames,math?*math:GlueStreamMath{});
}
