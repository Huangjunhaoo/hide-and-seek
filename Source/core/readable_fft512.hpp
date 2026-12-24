#pragma once
#include <cstdint>
namespace lostfound_fft512 {
struct Tables { float complex_twiddle[512], real_twiddle[512]; };
void make_host_tables(Tables& tables);
void complex256(float* interleaved,const Tables& tables,bool inverse);
// Separate512float input/output. Forward modifies input, inverse leaves input.
void real512(float* input,float* output,const Tables& tables,bool inverse);
}
