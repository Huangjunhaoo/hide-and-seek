#include "readable_fft128.hpp"
#include <cmath>
#include <utility>
namespace lostfound_fft128 {
namespace {
struct Complex { float real,imaginary; };
Complex load(const float* data,unsigned k) { return {data[2*k],data[2*k+1]}; }
void store(float* data,unsigned k,Complex x) { data[2*k]=x.real;data[2*k+1]=x.imaginary; }
Complex rotate(Complex x,float cosine,float sine) {
    const float real=std::fma(cosine,x.real,sine*x.imaginary);
    const float imaginary=std::fma(cosine,x.imaginary,-(x.real*sine));
    return {real,imaginary};
}
// Eight-point DFT via even/odd pair sums and sqrt(1/2) rotations. The
// asymmetric add/FMA grouping is retained because f32 regrouping changes bits.
void octet(const Complex* x,Complex* out) {
    constexpr float diagonal=0x1.6a09e6p-1f;
    const float r04=x[0].real+x[4].real,r26=x[2].real+x[6].real;
    const float r15=x[1].real+x[5].real,r37=x[3].real+x[7].real;
    const float i04=x[0].imaginary+x[4].imaginary,i26=x[2].imaginary+x[6].imaginary;
    const float i15=x[1].imaginary+x[5].imaginary,i37=x[3].imaginary+x[7].imaginary;
    const float r_even=r04+r26,r_odd=r15+r37;
    const float i_even=i04+i26,i_odd=i15+i37;
    out[0]={r_even+r_odd,i_even+i_odd};
    out[4]={r_even-r_odd,i_even-i_odd};
    const float r_quarter=r04-r26,i_quarter=i04-i26;
    out[2]={(r_quarter-i37)+i15,(i_quarter-r15)+r37};
    out[6]={(r_quarter-i15)+i37,(i_quarter-r37)+r15};

    const float rd04=x[0].real-x[4].real,rd26=x[2].real-x[6].real;
    const float rd15=x[1].real-x[5].real;
    const float r_skew=(rd15-x[3].real)+x[7].real;
    const float r_cross=(rd15-x[7].real)+x[3].real;
    const float id04=x[0].imaginary-x[4].imaginary,id26=x[2].imaginary-x[6].imaginary;
    const float id15=x[1].imaginary-x[5].imaginary;
    const float i_skew=(id15-x[3].imaginary)+x[7].imaginary;
    const float i_cross=(id15-x[7].imaginary)+x[3].imaginary;
    const float r_plus=std::fma(r_skew,diagonal,rd04),r_minus=std::fma(-r_skew,diagonal,rd04);
    const float i_plus=std::fma(i_skew,diagonal,id04),i_minus=std::fma(-i_skew,diagonal,id04);
    const float r_cross_plus=std::fma(r_cross,diagonal,rd26);
    const float r_cross_reverse=std::fma(r_cross,diagonal,x[6].real-x[2].real);
    const float i_cross_plus=std::fma(i_cross,diagonal,id26);
    const float i_cross_reverse=std::fma(i_cross,diagonal,x[6].imaginary-x[2].imaginary);
    out[1]={r_plus+i_cross_plus,i_plus-r_cross_plus};
    out[7]={r_plus-i_cross_plus,r_cross_plus+i_plus};
    out[3]={i_cross_reverse+r_minus,rd26+std::fma(-r_cross,diagonal,i_minus)};
    out[5]={std::fma(-i_cross,diagonal,r_minus)+id26,i_minus+r_cross_reverse};
}
}
void make_host_tables(Tables& t) {
    constexpr double pi=3.1415926535897932384626433832795;
    for(unsigned k=0;k<64;++k) {
        t.complex_twiddle[2*k]=float(std::cos(2*pi*k/64.));
        t.complex_twiddle[2*k+1]=float(std::sin(2*pi*k/64.));
        t.real_twiddle[2*k]=float(std::sin(2*pi*k/128.));
        t.real_twiddle[2*k+1]=float(std::cos(2*pi*k/128.));
    }
}
void complex64(float* data,const Tables& t,bool inverse) {
    if(inverse)for(unsigned k=0;k<64;++k)data[2*k+1]=-data[2*k+1];
    // Radix8 DIF64:8strided columns, then8contiguous octets.
    for(unsigned column=0;column<8;++column) {
        Complex input[8],output[8];
        for(unsigned k=0;k<8;++k)input[k]=load(data,column+8*k);
        octet(input,output);
        for(unsigned k=0;k<8;++k) {
            Complex value=output[k];
            if(column&&k)value=rotate(value,t.complex_twiddle[2*column*k],t.complex_twiddle[2*column*k+1]);
            store(data,column+8*k,value);
        }
    }
    for(unsigned group=0;group<8;++group) {
        Complex input[8],output[8];
        for(unsigned k=0;k<8;++k)input[k]=load(data,group*8+k);
        octet(input,output);
        for(unsigned k=0;k<8;++k)store(data,group*8+k,output[k]);
    }
    // Reverse the two radix8 digits. Disjoint pair swaps need no ROM index LUT.
    for(unsigned k=0;k<64;++k) {
        const unsigned reverse=(k%8)*8+k/8;
        if(reverse>k) { std::swap(data[2*k],data[2*reverse]);std::swap(data[2*k+1],data[2*reverse+1]); }
    }
    if(inverse)for(unsigned k=0;k<64;++k) {
        data[2*k]=data[2*k]*.015625f;data[2*k+1]=-(data[2*k+1]*.015625f);
    }
}
void real128(float* input,float* output,const Tables& t,bool inverse) {
    if(!inverse) {
        complex64(input,t,false);
        const float twice_imaginary=input[1]+input[1];
        output[0]=std::fma(input[0],2.f,twice_imaginary)*.5f;
        output[1]=std::fma(input[0],2.f,-twice_imaginary)*.5f;
    } else {
        output[0]=(input[0]+input[1])*.5f;
        output[1]=(input[0]-input[1])*.5f;
    }
    for(unsigned k=1;k<64;++k) {
        const Complex a=load(input,k),b=load(input,64-k);
        const float sine=t.real_twiddle[2*k],cosine=t.real_twiddle[2*k+1];
        const float difference=inverse ? a.real-b.real : b.real-a.real;
        float real=b.real+a.real,imaginary=a.imaginary-b.imaginary;
        const float sum_imaginary=b.imaginary+a.imaginary;
        real=std::fma(inverse ? -sine : sine,difference,real);
        imaginary=std::fma(cosine,difference,imaginary);
        real=std::fma(inverse ? -cosine : cosine,sum_imaginary,real);
        imaginary=std::fma(-sine,sum_imaginary,imaginary);
        store(output,k,{real*.5f,imaginary*.5f});
    }
    if(inverse)complex64(output,t,true);
}
}
extern "C" {
void readable_fft128_make_host_tables(lostfound_fft128::Tables* t) { lostfound_fft128::make_host_tables(*t); }
void readable_fft64_complex(float* x,const lostfound_fft128::Tables* t,std::uint32_t inverse) { lostfound_fft128::complex64(x,*t,inverse!=0); }
void readable_fft128_real(float* x,float* y,const lostfound_fft128::Tables* t,std::uint32_t inverse) { lostfound_fft128::real128(x,y,*t,inverse!=0); }
void readable_fft128_callback(float* x,float* y,std::uint32_t inverse,void* context) { lostfound_fft128::real128(x,y,*static_cast<const lostfound_fft128::Tables*>(context),inverse!=0); }
}
