#pragma once
#include "ResearchEngine.hpp"
#include "ResonatorTypeControl.hpp"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>
namespace lf_plugin {
enum Parameter : unsigned { LeftMode,RightMode,LeftOn,RightOn,LeftHold,RightHold,
 LeftTime,LeftModify,LeftAlt,RightTime,RightModify,RightAlt,Mix,Blend,Glue,Spill,LeftEQ,RightEQ,MasterWet,Route,Spread,Bypass,InputDB,OutputDB,LeftResonatorType,RightResonatorType,Sync,Trails,KillDry,
 RampEnabled,RampLeftTime,RampLeftModify,RampBlend,RampRightModify,RampRightTime,RampBounce,RampSweep,RampPolarity,RampSpeed,ParameterCount };
// Append-only host IDs; the existing 40-byte snapshot and preset envelope stay intact.
inline constexpr uint32_t rampTargetsMask=0x3eu, rampStateMask=0x1fffeu;
struct Snapshot {lf_research::Panel panel{};float inputDB=0.f,outputDB=-12.f;uint32_t flags=0,reserved=0;};
static_assert(sizeof(Snapshot)==40&&sizeof(lf_research::Panel)==24&&std::is_trivially_copyable_v<Snapshot>);
bool valid(const Snapshot&) noexcept;
unsigned mode(const lf_research::Panel&,unsigned slot) noexcept;
float get(const Snapshot&,Parameter) noexcept;
void set(Snapshot&,Parameter,float) noexcept;
using Encoded=std::array<uint8_t,56>;
Encoded encode(const Snapshot&) noexcept;
bool decode(const void*,size_t,Snapshot&) noexcept;
// Writers publish a whole, coherent immutable snapshot. Payload words are
// atomic too, so stale readers never race with a reused pool slot. The audio
// reader has three attempts and can retain its previous valid snapshot.
class Controls {
 static constexpr unsigned slots=64,words=5;
 struct Slot {std::array<std::atomic<uint64_t>,words> data{};std::atomic<unsigned> owner{0},readers{0};};
 mutable std::array<Slot,slots> pool{};
 std::atomic<uint64_t> descriptor{0};
 std::atomic<uint64_t> publicationRetries{0};
 static_assert(std::atomic<uint64_t>::is_always_lock_free);
 void write(unsigned k,const Snapshot& s) noexcept {uint64_t data[words];std::memcpy(data,&s,sizeof s);for(unsigned w=0;w<words;++w)pool[k].data[w].store(data[w]);}
public:
 Controls() noexcept {write(0,Snapshot{});pool[0].owner.store(2);}
 bool read(Snapshot& s,uint64_t* version=nullptr)const noexcept {
  for(unsigned attempt=0;attempt<3;++attempt){const auto d=descriptor.load();const auto k=unsigned(d&(slots-1));pool[k].readers.fetch_add(1);
   if(descriptor.load()==d){uint64_t data[words];for(unsigned w=0;w<words;++w)data[w]=pool[k].data[w].load();pool[k].readers.fetch_sub(1);std::memcpy(&s,data,sizeof s);if(version)*version=d;return true;}
   pool[k].readers.fetch_sub(1);
  }return false;
 }
 Snapshot readForState()const noexcept {Snapshot s;while(!read(s)){}return s;}
 std::uint64_t retries()const noexcept{return publicationRetries.load();}
 // Audio MIDI uses a fixed publication budget. Failure leaves state untouched
 // and is reported to the caller; it never enters the general writer loop.
 template<class Change>bool tryChangeBounded(Change mutate,Snapshot& published,std::uint64_t& token) noexcept {
  for(unsigned attempt=0;attempt<3;++attempt){
   Snapshot s;std::uint64_t previous;if(!read(s,&previous))continue;mutate(s);
   for(unsigned offset=1;offset<=slots;++offset){
    const auto k=unsigned((previous+offset)&(slots-1));unsigned free=0;
    if(pool[k].readers.load()!=0||!pool[k].owner.compare_exchange_strong(free,1))continue;
    if(pool[k].readers.load()!=0){pool[k].owner.store(0);continue;}
    write(k,s);pool[k].owner.store(2);const auto next=((previous&~uint64_t(slots-1))+slots)|k;auto expected=previous;
    if(descriptor.compare_exchange_strong(expected,next)){
     pool[unsigned(previous&(slots-1))].owner.store(0);published=s;token=next;return true;
    }
    pool[k].owner.store(0);break;
   }
  }
  return false;
 }
 template<class Change>bool change(Change mutate) noexcept {
  // CAS writers retry against the latest complete state, so concurrent
  // disjoint edits merge rather than being silently discarded. Writers are
  // not wait-free; only the audio snapshot reader has a fixed attempt bound.
  // 64 slots leave free reclamation capacity for the tested eight writers.
  std::uint64_t attempts=0;
  for(;;){++attempts;Snapshot s;uint64_t previous;if(!read(s,&previous))continue;mutate(s);
   for(unsigned offset=1;offset<=slots;++offset){const auto k=unsigned((previous+offset)&(slots-1));unsigned free=0;
    if(pool[k].readers.load()!=0||!pool[k].owner.compare_exchange_strong(free,1))continue;
    if(pool[k].readers.load()!=0){pool[k].owner.store(0);continue;}
    write(k,s);pool[k].owner.store(2);const auto next=((previous&~uint64_t(slots-1))+slots)|k;auto expected=previous;
    if(descriptor.compare_exchange_strong(expected,next)){pool[unsigned(previous&(slots-1))].owner.store(0);publicationRetries.fetch_add(attempts-1);return true;}
    pool[k].owner.store(0);break;
   }
  }
 }
 bool setParameter(Parameter p,float v)noexcept{return std::isfinite(v)&&change([&](Snapshot&s){set(s,p,v);});}
 bool restore(const Snapshot& s)noexcept{if(!valid(s))return false;return change([&](Snapshot& out){out=s;});}
};
}
