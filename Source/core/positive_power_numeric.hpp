#pragma once
#include <cstdint>
namespace lf_power_numeric {
// Bounded numerical DSP profile, round-to-nearest IEEE binary32/binary64:
// finite0<=base<=1 and finite0<=exponent<=4096, including signed zero.
// Explicit new_error is0 or34; caller owns sticky latch policy. No errno API.
struct Result {double binary_exponent=0.;float value=0.f;std::int32_t new_error=0;std::uint32_t in_domain=0,reserved=0;};
// Unsupported arguments leave every output byte and host errno unchanged.
bool evaluate(float base,float exponent,Result& output) noexcept;
}
extern "C" {
unsigned lf_positive_power_numeric_result_bytes();
int lf_positive_power_numeric(float,float,lf_power_numeric::Result*);
}
