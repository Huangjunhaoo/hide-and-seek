#pragma once
#include <cstdint>
namespace lostfound_fft128 {
// Explicit transform coefficients; no firmware or hidden static tables.
// complex_twiddle[2k:2k+2] = cos/sin(2pi*k/64).
// real_twiddle[2k:2k+2] = sin/cos(2pi*k/128).
struct Tables { float complex_twiddle[128], real_twiddle[128]; };
void make_host_tables(Tables& tables);
void complex64(float* interleaved,const Tables& tables,bool inverse);
// Separate non-overlapping128float input/output. Forward mutates input;
// inverse leaves input untouched and normalizes its real output.
void real128(float* input,float* output,const Tables& tables,bool inverse);
}
