#include "readable_glue_output.hpp"
extern "C" void readable_output_pair(const float*dry,const float*bus,const GlueOutputControls*control,
                                    const GlueOutputLimiterParameters*parameters,GlueOutputLimiterState*state,
                                    GlueOutputResult*result) {
    *result=output_process_pair(dry,bus,*control,parameters,state);
}
extern "C" void readable_output_smooth(GlueOutputControls*state,const GlueOutputTargets*target) {
    output_smooth_controls(*state,*target);
}
extern "C" float readable_input_precondition(int32_t pcm) {return output_input_precondition(pcm);}
extern "C" int32_t readable_fixed31(float x) {return output_s32_fixed31(x);}
