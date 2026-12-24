#include "PluginTransportScheduled.hpp"
#include "FloatEnvironment.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include <cmath>
#include <limits>
void passthrough(const std::int32_t*a,std::int32_t*b,void*){std::memcpy(b,a,256);}
bool finished(unsigned,std::int32_t*,void*){return true;}
int main(){lf_plugin::FloatEnvironment environment;bool pass=true;unsigned cases=0;std::uint64_t compared=0;
 for(double h:{16000.,31250.,44100.,48000.,88200.,96000.,192000.}){
  auto reference=std::make_unique<lf_research::HostAdapter>();auto plugin=std::make_unique<lf_plugin::ScheduledTransport>();
  pass&=reference->prepare(h,31250.,passthrough,nullptr)&&plugin->prepare(h,31250.,passthrough,finished,nullptr);
  constexpr unsigned count=32771;std::vector<float>a(count),b(count),x(count),y(count),u(count),v(count);
  for(unsigned i=0;i<count;++i){a[i]=float(.4*std::sin(i*.029)+.08*std::cos(i*.319));b[i]=float(.33*std::cos(i*.047));}
  a[16]=std::numeric_limits<float>::quiet_NaN();b[38]=std::numeric_limits<float>::infinity();a[29]=2;b[96]=-2;
  reference->process(a.data(),b.data(),x.data(),y.data(),count);
  unsigned at=0,k=0;while(at<count){constexpr unsigned sizes[]={1,7,31,32,33,257,2048,8193};auto n=std::min(sizes[k++%8],count-at);plugin->process(a.data()+at,b.data()+at,u.data()+at,v.data()+at,n);at+=n;}
  pass&=std::memcmp(x.data(),u.data(),count*4)==0&&std::memcmp(y.data(),v.data(),count*4)==0&&reference->nativeBlocks()==plugin->nativeBlocks()&&reference->invalidInputs()==2&&plugin->invalidInputs()==2&&plugin->underflows()==0&&plugin->overflows()==0&&reference->nominalLatencySamples()==plugin->nominalLatencySamples();compared+=2*count;++cases;
  // Reset stream clears histories while preserving FIR coefficient tables.
  plugin->resetStream();reference->prepare(h,31250.,passthrough,nullptr);
  std::copy(a.begin(),a.end(),u.begin());std::copy(b.begin(),b.end(),v.begin());
  reference->process(a.data(),b.data(),x.data(),y.data(),count);plugin->process(u.data(),v.data(),u.data(),v.data(),count);
  pass&=std::memcmp(x.data(),u.data(),count*4)==0&&std::memcmp(y.data(),v.data(),count*4)==0&&plugin->nativeBlocks()==reference->nativeBlocks()&&plugin->underflows()==0&&plugin->overflows()==0;compared+=2*count;++cases;
 }
 auto bad=std::make_unique<lf_plugin::ScheduledTransport>();pass&=!bad->prepare(0,31250,passthrough,finished,nullptr)&&!bad->prepare(48000,31250,nullptr,finished,nullptr);
 std::printf("{\"passed\":%s,\"cases\":%u,\"host_rates\":7,\"compared_float_samples\":%llu,\"reference\":\"immutable_v15_HostAdapter\",\"reset_and_inplace\":true,\"device_access\":false}\n",pass?"true":"false",cases,(unsigned long long)compared);return pass?0:1;
}
