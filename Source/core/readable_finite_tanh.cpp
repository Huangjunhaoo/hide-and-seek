// Adapted from fdlibm s_tanh.c/s_expm1.c, Sun Microsystems 1993/2004.
// Permission to use, copy, modify, and distribute this software is freely
// granted, provided that the copyright/permission notices are preserved.
// Full notices: LICENSE.fdlibm.txt. Explicit FMA order is independently checked.
#include "readable_finite_tanh.hpp"
#include "finite_tanh_coefficients.hpp"
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace lf_finite_tanh {
namespace {
std::uint64_t bits(double x) noexcept {std::uint64_t v;std::memcpy(&v,&x,8);return v;}
double number(std::uint64_t x) noexcept {double v;std::memcpy(&v,&x,8);return v;}
double scale(double x,int exponent) noexcept {
    // Here x is normal and positive; reachable exponent is small and bounded.
    return number(bits(x)+std::uint64_t(std::int64_t(exponent))*(std::uint64_t(1)<<52));
}
// This helper is only reached with finite x in[-2,44], by the tanh branches.
double exp_minus_one(double x) noexcept {
    using namespace detail;
    const auto high=std::uint32_t((bits(x)>>32)&0x7fffffffu);
    const bool negative=std::signbit(x);int k=0;double correction=0.;
    if(high>0x3fd62e42u){
        double hi,lo;
        if(high<0x3ff0a2b2u){
            if(negative){hi=x+ln2_hi;lo=-ln2_lo;k=-1;}
            else{hi=x-ln2_hi;lo=ln2_lo;k=1;}
        }else{
            const double scaled=x*invln2;
            k=int(scaled+(negative?-.5:.5));
            hi=std::fma(-double(k),ln2_hi,x);lo=double(k)*ln2_lo;
        }
        x=hi-lo;correction=(hi-x)-lo;
    }else if(high<0x3c900000u)return x;
    const double half=x*.5;const double square=x*half;
    double polynomial=std::fma(square,Q5,Q4);
    polynomial=std::fma(square,polynomial,Q3);
    polynomial=std::fma(square,polynomial,Q2);
    polynomial=std::fma(square,polynomial,Q1);
    polynomial=std::fma(square,polynomial,1.);
    const double t=std::fma(-half,polynomial,3.);
    const double numerator=polynomial-t;
    const double denominator=std::fma(-x,t,6.);
    double error=(numerator/denominator)*square;
    if(k==0)return x-std::fma(x,error,-square);
    error=std::fma(x,error-correction,-correction);error=error-square;
    if(k==-1)return std::fma(x-error,.5,-.5);
    if(k==1){
        if(x<-.25)return -2.*(error-(x+.5));
        return std::fma(x-error,2.,1.);
    }
    if(k<=-2||k>56)return scale(1.-(error-x),k)-1.;
    double value;
    if(k<20){
        const double unit_minus_scale=number(std::uint64_t(0x3ff00000u-(0x200000u>>unsigned(k)))<<32);
        value=unit_minus_scale-(error-x);
    }else{
        const double inverse_scale=number(std::uint64_t((0x3ffu-unsigned(k))<<20)<<32);
        value=(x-(error+inverse_scale))+1.;
    }
    return scale(value,k);
}
}
bool evaluate(double input,double* output) noexcept {
    if(!output||!std::isfinite(input))return false;
    const int saved=errno;const auto word=bits(input);
    const auto high=std::uint32_t((word>>32)&0x7fffffffu);
    double value;
    if(high<0x3c800000u)value=input*(1.+input);
    else{
        if(high>=0x40360000u)value=1.;
        else if(high>=0x3ff00000u){const double t=exp_minus_one(2.*std::fabs(input));value=1.-2./(t+2.);}
        else{const double t=exp_minus_one(-2.*std::fabs(input));value=-t/(t+2.);}
        if(word>>63)value=-value;
    }
    *output=value;errno=saved;return true;
}
double default_value(double input) noexcept {double value;return evaluate(input,&value)?value:std::tanh(input);}
}
extern "C" int readable_finite_tanh(double input,double* output){return lf_finite_tanh::evaluate(input,output)?0:-1;}
extern "C" double readable_default_tanh(double input){return lf_finite_tanh::default_value(input);}
