#include "pure_engine_components.hpp"
static_assert(sizeof(lf_audio_frame::State)==2560);
static_assert(sizeof(lf_audio_frame::Targets)==164);
static_assert(sizeof(lf_control_lifecycle::State)==628);
static_assert(sizeof(lf_control_lifecycle::Output)==360);
static_assert(sizeof(lf_initializer::Bindings)==304);
static_assert(sizeof(lf_initializer::Inputs)==24);
static_assert(sizeof(lf_buffers::Bank)==1179712);
static_assert(sizeof(lf_receiver::State)==1036);
static_assert(sizeof(lf_rack::State)==8824);
static_assert(sizeof(lf_foreground::State)==8);
extern "C" unsigned lf_unified_component_abi_version(){return 2;}
