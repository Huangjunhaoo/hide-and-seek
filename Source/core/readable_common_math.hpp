#pragma once
namespace lostfound_common_math {
// Natural log, strictly positive finite float32 including subnormals.
float positive_log(float input);
// Natural exp, finite float32 -80<=input<=80. No newlib errno/overflow path.
float bounded_exp(float input);
// New explicit API domain status:0success,-1reject; reject preserves output.
// These statuses are not claimed to reproduce original libm errno behavior.
int try_positive_log(float input,float* output);
int try_bounded_exp(float input,float* output);
// Additional normal-output exp domain, finite[-87,80]. The legacy bounded
// API above stays[-80,80]. Outside this domain only default_audio_exp retains
// the previous system-exp policy; try_normal_exp rejects atomically.
int try_normal_exp(float input,float* output);
float default_audio_exp(float input);
// positive_log and bounded_exp return quietNaN on rejected input, never host-libm
// fallback, clamp or fabricated0. Caller must respect the stated scope.
}
