#include "readable_common_math.hpp"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include "expf_constants.hpp"
#include "logarithm_constants.hpp"

namespace lostfound_common_math {
namespace {
static_assert(sizeof(float)==4&&sizeof(double)==8&&std::numeric_limits<float>::is_iec559);
std::uint32_t float_word(float x) { std::uint32_t word;std::memcpy(&word,&x,4);return word; }
float word_float(std::uint32_t word) { float x;std::memcpy(&x,&word,4);return x; }
int signed_exponent(std::uint32_t word) {
    std::int32_t value;std::memcpy(&value,&word,4);
    // Portable arithmetic-shift-by23, including negative range-reduction words.
    if(value>=0)return value/8388608;
    return -int((-std::int64_t(value)+8388607)/8388608);
}
float log_core(float input) {
    if(input==1.f)return 0.f;
    std::uint32_t word=float_word(input);
    if(word<0x00800000) {
        input=input*8388608.f; // exact2^23 lift makes subnormal normalization safe
        word=float_word(input)-0x0b800000u;
    }
    const std::uint32_t reduced_word=word+0xc0cd0000u;
    const unsigned bucket=(reduced_word>>19)&15;
    const std::uint32_t exponent_word=reduced_word&0xff800000u;
    const double normalized=word_float(word-exponent_word);
    const double residual=std::fma(logarithm_table[2*bucket],normalized,-1.);
    const double base=std::fma(double(signed_exponent(reduced_word)),logarithm_table[32],logarithm_table[2*bucket+1]);
    const double square=residual*residual;
    double polynomial=std::fma(logarithm_table[34],residual,logarithm_table[35]);
    const double linear=residual+base;
    polynomial=std::fma(logarithm_table[33],square,polynomial);
    return float(std::fma(square,polynomial,linear));
}
float exp_core(float input) {
    const double x=input;
    double rounded=std::fma(exp_inverse_ln2,x,exp_shift);
    std::uint64_t reduction_word;std::memcpy(&reduction_word,&rounded,8);
    rounded=rounded-exp_shift;
    const double residual=std::fma(exp_inverse_ln2,x,-rounded);
    const std::uint64_t scale_word=exp_table[reduction_word&31]+(reduction_word<<47);
    double scale;std::memcpy(&scale,&scale_word,8);
    const double square=residual*residual;
    const double polynomial=std::fma(exp_cubic,residual,exp_square);
    double result=std::fma(exp_linear,residual,1.);
    result=std::fma(polynomial,square,result);
    return float(result*scale);
}
}
int try_positive_log(float input,float* output) {
    if(!output||!(input>0.f)||!std::isfinite(input))return -1;
    *output=log_core(input);return 0;
}
int try_bounded_exp(float input,float* output) {
    if(!output||!(input>=-80.f&&input<=80.f))return -1;
    *output=exp_core(input);return 0;
}
int try_normal_exp(float input,float* output) {
    if(!output||!(input>=-87.f&&input<=80.f))return -1;
    *output=exp_core(input);return 0;
}
float default_audio_exp(float input) {
    float output;
    return try_normal_exp(input,&output)==0 ? output : std::exp(input);
}
float positive_log(float input) {
    float output;
    return try_positive_log(input,&output)==0 ? output : std::numeric_limits<float>::quiet_NaN();
}
float bounded_exp(float input) {
    float output;
    return try_bounded_exp(input,&output)==0 ? output : std::numeric_limits<float>::quiet_NaN();
}
}
extern "C" {
float readable_common_log_positive(float x) { return lostfound_common_math::positive_log(x); }
float readable_common_exp_bounded(float x) { return lostfound_common_math::bounded_exp(x); }
float readable_common_log_callback(float x,void*) { return lostfound_common_math::positive_log(x); }
float readable_common_exp_callback(float x,void*) { return lostfound_common_math::bounded_exp(x); }
int readable_common_try_normal_exp(float x,float* out) { return lostfound_common_math::try_normal_exp(x,out); }
float readable_common_default_audio_exp(float x) { return lostfound_common_math::default_audio_exp(x); }
int readable_common_try_log(float x,float* out) { return lostfound_common_math::try_positive_log(x,out); }
int readable_common_try_exp(float x,float* out) { return lostfound_common_math::try_bounded_exp(x,out); }
// Explicit host comparison helpers, not fallback branches of the exact API.
float readable_common_host_log(float x) { return std::log(x); }
float readable_common_host_exp(float x) { return std::exp(x); }
}
