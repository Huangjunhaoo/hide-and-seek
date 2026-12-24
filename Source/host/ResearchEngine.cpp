#include "ResearchEngine.hpp"
#include <algorithm>
#include <cstring>
#include <new>
#include <type_traits>
namespace lf_research {
void Panel::selectMode(unsigned slot,unsigned mode) noexcept{
 if(slot>1||mode>11)return;const unsigned shift=slot?4:0;
 frame[9]=std::uint8_t((frame[9]&~(3u<<shift))|((1+(mode%6)/2)<<shift));
 if(slot)frame[10]=std::uint8_t((frame[10]&~8u)|(mode>=6?8u:0u));
 else frame[10]=std::uint8_t((frame[10]&~16u)|(mode<6?16u:0u));
 setModify(slot,mode&1?151:103);
}
void Panel::setModify(unsigned slot,std::uint8_t value) noexcept{
 if(slot>1)return;frame[slot?6:4]=value;
 if(value<=112)hemisphere=std::uint8_t(hemisphere&~(1u<<slot));
 else if(value>=138)hemisphere=std::uint8_t(hemisphere|(1u<<slot));
}
void Panel::setSpread(unsigned selection) noexcept{
 const unsigned selector=selection==1?1:selection==3?3:2;
 extended[6]=std::uint8_t((extended[6]&~12u)|(selector<<2));
 frame[10]=std::uint8_t((frame[10]&~64u)|(selection==0?64u:0u));
}
bool Engine::reset() noexcept{
 static_assert(std::is_trivially_destructible_v<lf_engine::State>);
 ::new(static_cast<void*>(&state_))lf_engine::State{};
 ::new(static_cast<void*>(&startup_))lf_engine::StartupStorage{};
 mailbox_={};io_={};frame_={};started=false;havePanel=false;failure_=0;blocks_=0;
 return lf_engine::cold_owned_initialize(state_,startup_,mailbox_,io_);
}
void Engine::receive(const std::uint8_t packet[14]) noexcept{
 lf_engine::receive_chunk(state_,mailbox_,packet);
}
void Engine::apply(const Panel& p) noexcept{
 {
  auto seed=p;bool needed=false;
  for(unsigned i=0;i<2;++i){const unsigned at=i?6:4;const bool desired=(p.hemisphere&(1u<<i))!=0,current=state_.lifecycle.controller.internal.hemisphere[i]!=0.f;if(desired!=current&&p.frame[at]>112&&p.frame[at]<138){seed.frame[at]=desired?138:112;needed=true;}}
  if(needed){
   // Preserve a saved/coalesced zero-amount mode choice with two explicit
   // idle control deliveries. No DSP/history field is imported.
   auto packet=seed.frame;for(unsigned i=0;i<9;++i){packet[7]=std::uint8_t(i);packet[8]=seed.extended[i];receive(packet.data());}
   if(foreground(0))return;started=true;packet=p.frame;packet[7]=0;packet[8]=p.extended[0];receive(packet.data());if(foreground(0))return;last_=p;havePanel=true;return;
  }
 }
 auto packet=p.frame;bool sent=false;
 for(unsigned i=0;i<9;++i)if(!havePanel||p.extended[i]!=last_.extended[i]){
  packet[7]=std::uint8_t(i);packet[8]=p.extended[i];receive(packet.data());sent=true;
 }
 // A normal repeated extended index also carries all front controls.
 if(!sent&&(!havePanel||p.frame!=last_.frame)){packet[7]=0;packet[8]=p.extended[0];receive(packet.data());}
 last_=p;havePanel=true;
}
int Engine::foreground(unsigned endpoint) noexcept{
 const int code=lf_engine::foreground_once(state_,mailbox_,io_,frame_);
 if(code){failure_=code;return code;}
 if(observer&&endpoint)observer(state_,io_,frame_,endpoint,observerContext);
 return 0;
}
int Engine::process32(const std::int32_t input[64],std::int32_t output[64]) noexcept{
 if(failure_){std::memset(output,0,256);return failure_;}
 if(!started){if(foreground(1)){std::memset(output,0,256);return failure_;}started=true;}
 const unsigned offset=unsigned(blocks_&1)*64;std::memcpy(io_.input+offset,input,256);
 if(offset)lf_foreground::post_full(mailbox_);else lf_foreground::post_half(mailbox_);
 if(foreground(2)||frame_.audio_frames!=32){if(!failure_)failure_=-1001;std::memset(output,0,256);return failure_;}
 std::memcpy(output,io_.output+offset,256);
 for(unsigned i=0;i<255;++i)if(foreground(i==254?3:0)){std::memset(output,0,256);return failure_;}
 ++blocks_;return 0;
}
}
