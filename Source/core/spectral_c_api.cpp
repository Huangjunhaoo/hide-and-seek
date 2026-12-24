#include "readable_spectral.hpp"
using namespace lostfound_spectral;
static_assert(sizeof(State)==24&&sizeof(Workspace)==3072&&sizeof(Tables)==2564&&sizeof(Parameters)==16&&sizeof(SampleResult)==20);
extern "C" {
unsigned readable_spectral_state_size() { return sizeof(State); }
unsigned readable_spectral_workspace_size() { return sizeof(Workspace); }
void readable_spectral_hard_reset(State* s,Buffers b,Workspace* w) { hard_reset(*s,b,*w); }
void readable_spectral_mode5_preserve(State* s,Buffers b,Workspace* w) { mode5_preserve_owned(*s,b,*w); }
void readable_spectral_make_host_tables(Tables* t) { make_host_tables(*t); }
int readable_spectral_phase(float y,float x,float* out) { return phase_approximation(y,x,*out); }
float readable_spectral_table_sine(float x,const float* t) { return table_sine(x,t); }
float readable_spectral_table_cosine(float x,const float* t) { return table_cosine(x,t); }
SampleResult readable_spectral_sample(State* s,Buffers b,float l,float r,std::uint32_t n,std::uint32_t hold) { return sample(*s,b,l,r,n,hold); }
int readable_spectral_worker(State* s,Buffers b,Workspace* w,const Tables* t,const Parameters* p,Backend backend) { return worker(*s,b,*w,*t,*p,backend); }
}
