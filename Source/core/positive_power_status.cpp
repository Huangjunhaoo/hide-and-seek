#include "positive_power_status.hpp"
#include "positive_power_log2_coefficients.hpp"
#include <cmath>
#include <cstring>
namespace lf_power_status {
namespace {
std::uint32_t word(float x) noexcept {std::uint32_t u;std::memcpy(&u,&x,4);return u;}
float number(std::uint32_t u) noexcept {float x;std::memcpy(&x,&u,4);return x;}
double reduced_logarithm(float base) noexcept {
    std::uint32_t encoded=word(base);
    if(encoded<0x00800000u){encoded=word(base*0x1p23f)-0x0b800000u;}
    const std::uint32_t relative=encoded-0x3f330000u;
    const unsigned segment=(relative>>19)&15u;
    const std::uint32_t exponent_word=relative&0xff800000u;
    // Decode the signed exponent explicitly, avoiding a signed right shift.
    const int exponent=int(exponent_word>>23)-((exponent_word&0x80000000u)?512:0);
    const double normalized=double(number(encoded-exponent_word));
    const auto& cell=detail::segments[segment];
    const double residual=std::fma(cell.reciprocal,normalized,-1.);
    const double square=residual*residual,fourth=square*square;
    const double upper=std::fma(residual,detail::polynomial[0],detail::polynomial[1]);
    const double middle=std::fma(residual,detail::polynomial[2],detail::polynomial[3]);
    double estimate=double(exponent)+cell.logarithm;
    estimate=std::fma(residual,detail::polynomial[4],estimate);
    estimate=std::fma(square,middle,estimate);
    return std::fma(fourth,upper,estimate);
}
}
bool assess(float base,float exponent,Result& output) noexcept {
    if(!(std::isfinite(base)&&base>=0.f&&base<=1.f&&std::isfinite(exponent)&&exponent>=0.f&&exponent<=4096.f))return false;
    Result next{};next.in_domain=1;
    if(base!=0.f&&exponent!=0.f){next.binary_exponent=double(exponent)*reduced_logarithm(base);next.new_error=next.binary_exponent< -149.?34:0;}
    output=next;return true;
}
static_assert(sizeof(Result)==16);
}
extern "C" unsigned lf_positive_power_status_result_bytes(){return sizeof(lf_power_status::Result);}
extern "C" int lf_positive_power_status(float base,float exponent,lf_power_status::Result* output){return output&&lf_power_status::assess(base,exponent,*output)?0:-1;}
