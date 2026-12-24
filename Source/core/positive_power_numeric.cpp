#include "positive_power_numeric.hpp"
#include "positive_power_status.hpp"
#include "positive_power_exp2_coefficients.hpp"
#include <cmath>
#include <cstring>
#include <cerrno>
#include <limits>
namespace lf_power_numeric {
namespace {
float reduced_exponential(double argument) noexcept {
    const double shifted=argument+detail::shift;
    std::uint64_t reduction_word;std::memcpy(&reduction_word,&shifted,8);
    const double grid=shifted-detail::shift;
    const double residual=argument-grid;
    const std::uint64_t scale_word=detail::table[reduction_word&31u]+(reduction_word<<47);
    double scale;std::memcpy(&scale,&scale_word,8);
    const double square=residual*residual;
    const double polynomial=std::fma(detail::polynomial[0],residual,detail::polynomial[1]);
    double result=std::fma(detail::polynomial[2],residual,1.);
    result=std::fma(polynomial,square,result);
    return float(result*scale);
}
}
bool evaluate(float base,float exponent,Result& output) noexcept {
    const int saved=errno;lf_power_status::Result reduction;
    if(!lf_power_status::assess(base,exponent,reduction)){errno=saved;return false;}
    Result next{};next.in_domain=1;next.binary_exponent=reduction.binary_exponent;next.new_error=reduction.new_error;
    if(exponent==0.f)next.value=1.f;
    else if(base==0.f){
        // Original zero-special branch preserves the sign only for odd
        // integer exponents; bounded positive conversion is always defined.
        const auto integer=static_cast<std::uint32_t>(exponent);
        next.value=std::signbit(base)&&float(integer)==exponent&&(integer&1u)?-0.f:0.f;
    }else if(reduction.binary_exponent<=-150.)next.value=0.f;
    else if(reduction.binary_exponent< -149.)next.value=std::numeric_limits<float>::denorm_min();
    else next.value=reduced_exponential(reduction.binary_exponent);
    output=next;errno=saved;return true;
}
static_assert(sizeof(Result)==24);
}
extern "C" unsigned lf_positive_power_numeric_result_bytes(){return sizeof(lf_power_numeric::Result);}
extern "C" int lf_positive_power_numeric(float base,float exponent,lf_power_numeric::Result* out){return out&&lf_power_numeric::evaluate(base,exponent,*out)?0:-1;}
