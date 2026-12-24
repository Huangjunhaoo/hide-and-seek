#include "HostAdapter.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <limits>
#include <vector>
using lf_research::HostAdapter;
static void wire(const std::int32_t* in,std::int32_t* out,void*){std::memcpy(out,in,256);}
struct Result {std::vector<float> l,r;std::uint64_t under=0,over=0;double latency=0;};
static Result run(double host,double ref,const std::vector<float>& l,const std::vector<float>& r,const std::vector<unsigned>& pattern,bool inPlace=false){
 auto a=std::make_unique<HostAdapter>();if(!a->prepare(host,ref,wire,nullptr))std::abort();Result result{l,r};if(!inPlace){std::fill(result.l.begin(),result.l.end(),0);std::fill(result.r.begin(),result.r.end(),0);}std::size_t at=0,p=0;
 while(at<l.size()){const auto n=std::min<std::size_t>(pattern[p++%pattern.size()],l.size()-at);a->process((inPlace?result.l:l).data()+at,(inPlace?result.r:r).data()+at,result.l.data()+at,result.r.data()+at,n);at+=n;}
 result.under=a->underflows();result.over=a->overflows();result.latency=a->nominalLatencySamples();return result;
}
static double rms(const std::vector<float>& x,unsigned start){double e=0;for(unsigned i=start;i<x.size();++i)e+=double(x[i])*x[i];return std::sqrt(e/(x.size()-start));}
int main(){
 bool pass=true;unsigned cases=0;constexpr double pi=3.14159265358979323846;
 for(double host:{44100.,48000.,96000.})for(double ref:{31250.,39062.5,46875.,48000.,62500.}){
  constexpr unsigned n=24000;std::vector<float> l(n),r(n);for(unsigned i=0;i<n;++i){l[i]=float(.1*std::sin(2*pi*997*i/host));r[i]=float(.13*std::cos(2*pi*1523*i/host));}
  auto a=run(host,ref,l,r,{512}),b=run(host,ref,l,r,{1,7,32,67,128,511,2048}),c=run(host,ref,l,r,{17,33,1024},true);
  const bool exact=a.l==b.l&&a.r==b.r&&a.l==c.l&&a.r==c.r;
  const bool queues=!(a.under+a.over+b.under+b.over+c.under+c.over);const double gain=rms(a.l,4096)/rms(l,4096);const bool flat=std::fabs(20*std::log10(gain))<.04;pass&=exact&&queues&&flat;++cases;
  std::printf("{\"host\":%.1f,\"reference\":%.1f,\"partition_and_inplace_exact\":%s,\"queue_errors\":%llu,\"gain997_db\":%.6f,\"nominal_latency_host_samples\":%.6f}\n",host,ref,exact?"true":"false",(unsigned long long)(a.under+a.over+b.under+b.over+c.under+c.over),20*std::log10(gain),a.latency);
  std::fill(r.begin(),r.end(),0);auto isolated=run(host,ref,l,r,{31,63,127});const bool noCross=std::all_of(isolated.r.begin(),isolated.r.end(),[](float v){return v==0;});pass&=noCross;
  std::vector<float> impulse(4096),silence(4096);impulse[0]=.25f;auto delayed=run(host,ref,impulse,silence,{1,17,511});const auto peak=std::max_element(delayed.l.begin(),delayed.l.end(),[](float a,float b){return std::fabs(a)<std::fabs(b);});const double location=double(peak-delayed.l.begin());pass&=std::fabs(location-delayed.latency)<2.;
  if(ref==31250.){for(unsigned i=0;i<n;++i)l[i]=float(.1*std::sin(2*pi*20000*i/host));auto anti=run(host,ref,l,r,{128});const double aliasDb=20*std::log10(std::max(rms(anti.l,4096),1e-20)/(.1/std::sqrt(2.)));pass&=aliasDb<-75;std::printf("{\"host\":%.1f,\"reference\":%.1f,\"20k_rejection_db\":%.6f,\"right_channel_exact_zero\":%s}\n",host,ref,aliasDb,noCross?"true":"false");}
 }
 auto invalid=std::make_unique<HostAdapter>();const bool rejected=!invalid->prepare(0,31250,wire,nullptr)&&!invalid->prepare(48000,std::numeric_limits<double>::quiet_NaN(),wire,nullptr)&&!invalid->prepare(48000,31250,nullptr,nullptr);pass&=rejected;
 invalid->prepare(48000,48000,wire,nullptr);std::vector<float> special(256,std::numeric_limits<float>::infinity()),zero(256),outL(256),outR(256);special[0]=std::numeric_limits<float>::quiet_NaN();special[1]=std::numeric_limits<float>::max();invalid->process(special.data(),zero.data(),outL.data(),outR.data(),256);pass&=invalid->invalidInputs()==255&&std::all_of(outL.begin(),outL.end(),[](float v){return std::isfinite(v);});
 std::printf("{\"passed\":%s,\"rate_cases\":%u,\"invalid_prepare_rejected\":%s,\"device_access\":false}\n",pass?"true":"false",cases,rejected?"true":"false");return pass?0:1;
}
