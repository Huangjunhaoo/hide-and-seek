#include "HostAdapter.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace lf_research {
namespace {
double i0(double x) noexcept{double sum=1,part=1;for(unsigned k=1;k<40;++k){part*=x*x/(4.*k*k);sum+=part;if(part<sum*1e-16)break;}return sum;}
bool rate(double r) noexcept{return std::isfinite(r)&&r>=16000&&r<=192000&&std::fabs(r*2-std::round(r*2))<1e-8;}
}
bool RateConverter::prepare(double source,double destination) noexcept{
 if(!rate(source)||!rate(destination))return false;
 inTicks=std::uint64_t(std::llround(source*2));outTicks=std::uint64_t(std::llround(destination*2));position=inputs=0;head=0;history={};
 constexpr double pi=3.1415926535897932384626433832795,beta=10.;const double norm=i0(beta),cutoff=.9*std::min(1.,destination/source);
 for(unsigned p=0;p<=phases;++p){double sum=0;const double fraction=double(p)/phases;
  for(unsigned j=0;j<taps;++j){const double w=2.*j/(taps-1)-1.;const double window=i0(beta*std::sqrt(std::max(0.,1-w*w)))/norm;const double x=double(j)-.5*(taps-1)+fraction;const double value=(std::fabs(x)<1e-14?cutoff:std::sin(pi*cutoff*x)/(pi*x))*window;coeff[p*taps+j]=float(value);sum+=value;}
  for(unsigned j=0;j<taps;++j)coeff[p*taps+j]=float(double(coeff[p*taps+j])/sum);
 }
 return true;
}
bool HostAdapter::prepare(double h,double r,Native fn,void* opaque) noexcept{
 ready=false;if(!rate(h)||!rate(r)||!fn)return false;
 host=h;reference=r;native=fn;context=opaque;sameRate=h==r;
 if(!sameRate&&(!down.prepare(h,r)||!up.prepare(r,h)))return false;
 read=write=available=nativeAt=0;underflow=overflow=invalid=blocks=0;input={};output={};fifo={};padding=unsigned(std::ceil(64*h/r))+8;
 for(unsigned i=0;i<padding;++i)enqueue(0,0);ready=true;return true;
}
std::int32_t HostAdapter::quantize(float x) noexcept{
 const double scaled=double(x)*2147483648.;if(scaled>=2147483647.)return 2147483647;if(scaled<=-2147483648.)return std::numeric_limits<std::int32_t>::min();return std::int32_t(scaled);
}
void HostAdapter::enqueue(float l,float r) noexcept{
 if(available==capacity){++overflow;return;}fifo[0][write]=l;fifo[1][write]=r;write=(write+1)&(capacity-1);++available;
}
void HostAdapter::nativeSample(float l,float r) noexcept{
 input[2*nativeAt]=quantize(l);input[2*nativeAt+1]=quantize(r);
 if(++nativeAt!=32)return;nativeAt=0;native(input.data(),output.data(),context);++blocks;
 for(unsigned i=0;i<32;++i){const float a=float(output[2*i])*0x1p-31f,b=float(output[2*i+1])*0x1p-31f;if(sameRate)enqueue(a,b);else up.push(a,b,[this](float x,float y){enqueue(x,y);});}
}
void HostAdapter::process(const float* l,const float* r,float* ol,float* oright,std::size_t frames) noexcept{
 for(std::size_t i=0;i<frames;++i){
  float a=l?l[i]:0.f,b=r?r[i]:0.f;if(!std::isfinite(a)){a=0;++invalid;}if(!std::isfinite(b)){b=0;++invalid;}
  a=std::clamp(a,-1.f,1.f);b=std::clamp(b,-1.f,1.f);
  if(ready){if(sameRate)nativeSample(a,b);else down.push(a,b,[this](float x,float y){nativeSample(x,y);});}
  if(ready&&available){ol[i]=fifo[0][read];oright[i]=fifo[1][read];read=(read+1)&(capacity-1);--available;}
  else{ol[i]=oright[i]=0;if(ready)++underflow;}
 }
}
}
