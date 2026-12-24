#include "startup_numerics.hpp"
#include "cosine_constants.hpp"
#include <cmath>
#include <cstring>
#include <limits>
namespace lf_startup {
float reference_cosine(float input) noexcept {
    if(!std::isfinite(input)||input<0.f||input>6.2831854820251465f)return std::numeric_limits<float>::quiet_NaN();
    std::uint32_t u;std::memcpy(&u,&input,4);unsigned top=(u>>20)&2047;
    const double* c=cosine_coefficients;double x=input,z=x*x;
    if(top<0x3f4){
        if(top<0x398)return 1.f;
        double zz=z*z,value=std::fma(z,c[7],c[6]);value=std::fma(zz,c[8],value);
        const double p=std::fma(z,c[10],c[9]);return float(std::fma(p,z*zz,value));
    }
    const std::int32_t n=(std::int32_t(x*c[4])+0x800000)>>24;
    const double sign=c[unsigned(n)&3];x=std::fma(-double(n),c[5],x);z=x*x;
    if(n&2)c+=14;
    if((n^1)&1){double zz=z*z,value=std::fma(z,c[7],c[6]);value=std::fma(zz,c[8],value);const double p=std::fma(z,c[10],c[9]);return float(std::fma(p,z*zz,value));}
    double value=sign*x,cubic=z*value;const double p=std::fma(c[13],z,c[12]);value=std::fma(c[11],cubic,value);return float(std::fma(p,z*cubic,value));
}
float default_audio_cosine(float input) noexcept {
    return input>=0.f&&input<=6.2831854820251465f?reference_cosine(input):std::cos(input);
}
}
