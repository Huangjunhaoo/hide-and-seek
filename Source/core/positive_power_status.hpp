#pragma once
#include <cstdint>
namespace lf_power_status {
// Numerical DSP domain only: finite0<=base<=1,finite0<=exponent<=4096.
// binary_exponent is the declared reduction result; zero/base-zero special
// cases publish0 because the original does not enter the logarithm path.
struct Result {double binary_exponent=0.;std::int32_t new_error=0;std::uint32_t in_domain=0;};
// No pow numeric value, global latch or host errno is read/written. Regular
// calls report0; caller retains its existing shared error unless new_error!=0.
// Unsupported inputs leave every byte of output unchanged.
bool assess(float base,float exponent,Result& output) noexcept;
}
extern "C" {
unsigned lf_positive_power_status_result_bytes();
int lf_positive_power_status(float base,float exponent,lf_power_status::Result* output);
}
