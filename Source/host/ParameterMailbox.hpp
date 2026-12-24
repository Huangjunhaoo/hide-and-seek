#pragma once
#include "ResearchEngine.hpp"
#include <atomic>
#include <cstring>
namespace lf_research {
struct PanelMailbox {
 static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
 static_assert(sizeof(Panel)<=24);
 std::atomic<std::uint64_t> revision{0};std::atomic<std::uint64_t> words[3]{};
 void publish(const Panel& p)noexcept{std::uint64_t raw[3]{};std::memcpy(raw,&p,sizeof(p));revision.fetch_add(1);for(unsigned i=0;i<3;++i)words[i].store(raw[i]);revision.fetch_add(1);}
 bool read(Panel& p,std::uint64_t& version)const noexcept{for(unsigned attempt=0;attempt<3;++attempt){const auto a=revision.load();if(a&1)continue;std::uint64_t raw[3];for(unsigned i=0;i<3;++i)raw[i]=words[i].load();const auto b=revision.load();if(a==b){std::memcpy(&p,raw,sizeof(p));version=b;return true;}}return false;}
};
}
