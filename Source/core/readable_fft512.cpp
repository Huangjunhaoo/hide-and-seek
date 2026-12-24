#include "readable_fft512.hpp"
#include "readable_fft128.hpp"
#include <algorithm>
#include <cmath>

namespace lostfound_fft512 {
namespace {
struct Complex { float real,imaginary; };
Complex load(const float* x,unsigned k) { return {x[2*k],x[2*k+1]}; }
void store(float* x,unsigned k,Complex v) { x[2*k]=v.real;x[2*k+1]=v.imaginary; }
Complex rotate(Complex x,float c,float s) {
    return {std::fma(x.real,c,x.imaginary*s),std::fma(x.imaginary,c,-(s*x.real))};
}
// Radix4 DIF front of256. The edge, positive, mirrored and center columns
// retain the original f32 sum grouping while naming their DFT relationships.
void radix4_front(float* x,const float* t) {
    auto edge=[&](unsigned j,bool center) {
        const Complex a=load(x,j),b=load(x,j+64),c=load(x,j+128),d=load(x,j+192);
        const float sum_r=a.real+c.real,sum_i=a.imaginary+c.imaginary;
        const float diff_r=a.real-c.real,diff_i=a.imaginary-c.imaginary;
        const Complex dc{(sum_r+d.real)+b.real,(sum_i+d.imaginary)+b.imaginary};
        Complex first{(diff_r+b.imaginary)-d.imaginary,
            center ? (diff_i-b.real)+d.real : (diff_i+d.real)-b.real};
        Complex second{(sum_r-b.real)-d.real,(sum_i-b.imaginary)-d.imaginary};
        Complex third{(diff_r+d.imaginary)-b.imaginary,(diff_i+b.real)-d.real};
        if(center) {
            first=rotate(first,t[2*j],t[2*j+1]);
            second=rotate(second,t[4*j],t[4*j+1]);
            third=rotate(third,t[6*j],t[6*j+1]);
        }
        store(x,j,dc);store(x,j+64,first);store(x,j+128,second);store(x,j+192,third);
    };
    edge(0,false);
    for(unsigned j=1;j<32;++j) {
        const Complex a=load(x,j),b=load(x,j+64),c=load(x,j+128),d=load(x,j+192);
        const float sum_r=a.real+c.real,sum_i=a.imaginary+c.imaginary;
        const float diff_r=a.real-c.real,diff_i=a.imaginary-c.imaginary;
        store(x,j,{(b.real+d.real)+sum_r,(b.imaginary+d.imaginary)+sum_i});
        store(x,j+64,rotate({(diff_r-d.imaginary)+b.imaginary,(diff_i-b.real)+d.real},t[2*j],t[2*j+1]));
        store(x,j+128,rotate({(sum_r-b.real)-d.real,(sum_i-b.imaginary)-d.imaginary},t[4*j],t[4*j+1]));
        store(x,j+192,rotate({(diff_r-b.imaginary)+d.imaginary,(diff_i-d.real)+b.real},t[6*j],t[6*j+1]));

        // W^(64-j), W^(128-2j), W^(192-3j) use complementary
        // angles. Preserve each mirrored real/imag subtraction order.
        const unsigned k=64-j;
        const Complex ma=load(x,k),mb=load(x,k+64),mc=load(x,k+128),md=load(x,k+192);
        const float mirror_sum_i=ma.imaginary+mc.imaginary;
        store(x,k,{(mb.real+md.real)+(ma.real+mc.real),mirror_sum_i+(mb.imaginary+md.imaginary)});
        const float first_i=((ma.imaginary+md.real)-mc.imaginary)-mb.real;
        const float first_r=((mb.imaginary-md.imaginary)-mc.real)+ma.real;
        const float c1=t[2*j],s1=t[2*j+1];
        store(x,k+64,{std::fma(first_r,s1,first_i*c1),std::fma(first_i,s1,-(c1*first_r))});
        const float second_r=((ma.real+mc.real)-mb.real)-md.real;
        const float second_i=(mirror_sum_i-mb.imaginary)-md.imaginary;
        const float second_reverse_i=(mb.imaginary+md.imaginary)-mirror_sum_i;
        const float c2=t[4*j],s2=t[4*j+1];
        store(x,k+128,{std::fma(-second_r,c2,second_i*s2),std::fma(c2,second_reverse_i,-(s2*second_r))});
        const float third_reverse_i=((mc.imaginary+md.real)-mb.real)-ma.imaginary;
        const float third_reverse_r=((mb.imaginary-md.imaginary)-ma.real)+mc.real;
        const float c3=t[6*j],s3=t[6*j+1];
        store(x,k+192,{std::fma(third_reverse_r,s3,third_reverse_i*c3),std::fma(third_reverse_i,s3,-(c3*third_reverse_r))});
    }
    edge(32,true);
}
}
void make_host_tables(Tables& t) {
    constexpr double pi=3.1415926535897932384626433832795;
    for(unsigned k=0;k<256;++k) {
        t.complex_twiddle[2*k]=float(std::cos(2*pi*k/256.));t.complex_twiddle[2*k+1]=float(std::sin(2*pi*k/256.));
        t.real_twiddle[2*k]=float(std::sin(2*pi*k/512.));t.real_twiddle[2*k+1]=float(std::cos(2*pi*k/512.));
    }
}
void complex256(float* x,const Tables& tables,bool inverse) {
    if(inverse)for(unsigned k=0;k<256;++k)x[2*k+1]=-x[2*k+1];
    radix4_front(x,tables.complex_twiddle);
    lostfound_fft128::Tables sub_tables;
    for(unsigned k=0;k<64;++k) {
        sub_tables.complex_twiddle[2*k]=tables.complex_twiddle[8*k];
        sub_tables.complex_twiddle[2*k+1]=tables.complex_twiddle[8*k+1];
    }
    for(unsigned quarter=0;quarter<4;++quarter)lostfound_fft128::complex64(x+128*quarter,sub_tables,false);
    // The reused complex64 already reverses its local radix8 digits. Natural
    // frequency order is then a pure4x64 transpose, with no bitrev index LUT.
    float transpose[512];
    for(unsigned quarter=0;quarter<4;++quarter)for(unsigned k=0;k<64;++k) {
        transpose[2*(4*k+quarter)]=x[2*(64*quarter+k)];
        transpose[2*(4*k+quarter)+1]=x[2*(64*quarter+k)+1];
    }
    std::copy(transpose,transpose+512,x);
    if(inverse)for(unsigned k=0;k<256;++k) {
        x[2*k]=x[2*k]*.00390625f;x[2*k+1]=-(x[2*k+1]*.00390625f);
    }
}
void real512(float* input,float* output,const Tables& t,bool inverse) {
    if(!inverse) {
        complex256(input,t,false);
        const float twice_imaginary=input[1]+input[1];
        output[0]=std::fma(input[0],2.f,twice_imaginary)*.5f;
        output[1]=std::fma(input[0],2.f,-twice_imaginary)*.5f;
    } else {
        output[0]=(input[0]+input[1])*.5f;output[1]=(input[0]-input[1])*.5f;
    }
    for(unsigned k=1;k<256;++k) {
        const Complex a=load(input,k),b=load(input,256-k);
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
    if(inverse)complex256(output,t,true);
}
}
extern "C" {
void readable_fft512_make_host_tables(lostfound_fft512::Tables* t) { lostfound_fft512::make_host_tables(*t); }
void readable_fft256_complex(float* x,const lostfound_fft512::Tables* t,std::uint32_t inverse) { lostfound_fft512::complex256(x,*t,inverse!=0); }
void readable_fft512_real(float* x,float* y,const lostfound_fft512::Tables* t,std::uint32_t inverse) { lostfound_fft512::real512(x,y,*t,inverse!=0); }
void readable_fft512_callback(float* x,float* y,std::uint32_t inverse,void* context) { lostfound_fft512::real512(x,y,*static_cast<const lostfound_fft512::Tables*>(context),inverse!=0); }
}
