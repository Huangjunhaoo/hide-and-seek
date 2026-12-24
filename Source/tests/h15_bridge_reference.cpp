#include "ResearchEngine.hpp"
#include "HostAdapter.hpp"
#include <array>
#include <memory>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cmath>
#include <algorithm>
void native(const int32_t*in,int32_t*out,void*e){static_cast<lf_research::Engine*>(e)->process32(in,out);}
int main(int argc,char**argv){if(argc!=2)return 2;std::filesystem::path output=argv[1];std::filesystem::create_directories(output);bool pass=true;
 for(double rate:{44100.,48000.,96000.}){
  auto e=std::make_unique<lf_research::Engine>();auto t=std::make_unique<lf_research::HostAdapter>();lf_research::Panel p;p.selectMode(0,7);p.selectMode(1,3);p.setModify(0,180);p.setModify(1,180);p.frame[1]=84;p.frame[3]=147;p.extended[0]=117;p.extended[2]=209;p.frame[2]=200;p.frame[5]=113;
  pass&=e->reset();e->apply(p);pass&=t->prepare(rate,31250.,native,e.get());
  std::array<std::array<float,2048>,2>in{},out{};std::ofstream file(output/(std::to_string(int(rate))+".f32"),std::ios::binary);float smooth=0;volatile float outputDB=-12;const float target=std::pow(10.f,float(outputDB)/20.f);
  unsigned at=0,k=0;while(at<65536){constexpr unsigned sizes[]={1,7,31,32,33,257,2048};const auto n=std::min(sizes[k++%7],65536-at);
   for(unsigned i=0;i<n;++i){const auto j=at+i;in[0][i]=float(.21*std::sin(j*.077)+.02*std::cos(j*.31));in[1][i]=float(.13*std::cos(j*.033));}
   t->process(in[0].data(),in[1].data(),out[0].data(),out[1].data(),n);
   for(unsigned i=0;i<n;++i){smooth+=std::clamp(target-smooth,-.002f,.002f);const float pair[]={out[0][i]*smooth,out[1][i]*smooth};file.write(reinterpret_cast<const char*>(pair),8);}at+=n;
  }pass&=file.good()&&!e->failure()&&!t->underflows()&&!t->overflows();
 }
 std::printf("{\"passed\":%s,\"reference\":\"immutable_H15_Engine_HostAdapter_no_plugin_controls_or_transport\",\"host_rates\":3,\"frames_per_rate\":65536,\"declared_host_input_dB\":0,\"declared_host_output_dB\":-12,\"old_player_input_default_18_dB_not_used\":true,\"device_access\":false}\n",pass?"true":"false");return pass?0:1;
}
