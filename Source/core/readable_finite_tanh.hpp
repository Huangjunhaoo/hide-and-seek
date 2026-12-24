#pragma once
namespace lf_finite_tanh {
// All finite binary64 inputs; nearest rounding, numeric value only.
// Unsupported input/null output rejects atomically and preserves host errno.
bool evaluate(double input,double* output) noexcept;
// Finite readable path; nonfinite inputs retain the previous std::tanh policy.
double default_value(double input) noexcept;
}
extern "C" int readable_finite_tanh(double input,double* output);
extern "C" double readable_default_tanh(double input);
