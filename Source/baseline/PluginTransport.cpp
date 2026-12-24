#include "PluginTransport.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace lf_baseline {
bool PluginTransport::prepare(double h,double r,Native fn,void*opaque)noexcept{
 ready=false;auto rate=[](double x){return std::isfinite(x)&&x>=16000&&x<=192000&&std::fabs(x*2-std::round(x*2))<1e-8;};
 if(!rate(h)||!rate(r)||!fn)return false;
 host=h;reference=r;native=fn;context=opaque;sameRate=h==r;
 if(!sameRate&&(!down.prepare(h,r)||!up.prepare(r,h)))return false;
 padding=unsigned(std::ceil(64*h/r))+8;resetStream();ready=true;return true;
}
void PluginTransport::resetStream()noexcept{
 down.reset();up.reset();read=write=available=nativeAt=0;underflow=overflow=invalid=blocks=0;input={};output={};fifo={};
 for(unsigned i=0;i<padding;++i)enqueue(0,0);
}
std::int32_t PluginTransport::quantize(float x)noexcept{
 const double scaled=double(x)*2147483648.;if(scaled>=2147483647.)return 2147483647;if(scaled<=-2147483648.)return std::numeric_limits<std::int32_t>::min();return std::int32_t(scaled);
}
void PluginTransport::enqueue(float l,float r)noexcept{
 if(available==capacity){++overflow;return;}fifo[0][write]=l;fifo[1][write]=r;write=(write+1)&(capacity-1);++available;
}
void PluginTransport::nativeSample(float l,float r)noexcept{
 input[2*nativeAt]=quantize(l);input[2*nativeAt+1]=quantize(r);if(++nativeAt!=32)return;
 nativeAt=0;native(input.data(),output.data(),context);++blocks;
 for(unsigned i=0;i<32;++i){const float a=float(output[2*i])*0x1p-31f,b=float(output[2*i+1])*0x1p-31f;if(sameRate)enqueue(a,b);else up.push(a,b,[this](float x,float y){enqueue(x,y);});}
}
void PluginTransport::process(const float*l,const float*r,float*ol,float*orr,std::size_t frames)noexcept{
 for(std::size_t i=0;i<frames;++i){float a=l?l[i]:0.f,b=r?r[i]:0.f;
  if(!std::isfinite(a)){a=0;++invalid;}if(!std::isfinite(b)){b=0;++invalid;}a=std::clamp(a,-1.f,1.f);b=std::clamp(b,-1.f,1.f);
  if(ready){if(sameRate)nativeSample(a,b);else down.push(a,b,[this](float x,float y){nativeSample(x,y);});}
  if(ready&&available){ol[i]=fifo[0][read];orr[i]=fifo[1][read];read=(read+1)&(capacity-1);--available;}else{ol[i]=orr[i]=0;if(ready)++underflow;}
 }
}
}
