#pragma once
#include "readable_gen.hpp"
#include <cstddef>
extern "C" {
// Explicit per-frame Params; never regroups interleaved slots sharing RNG.
// State/rings must satisfy the documented finite kernel invariants.
int lf_gen_process_block(lf_gen::State*,lf_gen::Globals*,float*,float*,const lf_gen::Params*,
                         const float*,const float*,float*,float*,std::size_t);
// Actual mode11 preserves this owned state. Outer initializer writes remain caller-owned.
void lf_gen_mode11_owned_preserve(lf_gen::State*);
}
