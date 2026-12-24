#include "receiver_mailbox_bridge.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
static_assert(sizeof(lf_foreground::State)==8);
static_assert(offsetof(lf_foreground::State,pending)==2&&offsetof(lf_foreground::State,reserved)==3);
static_assert(offsetof(lf_foreground::State,capture_snapshot)==4);
namespace lf_receiver_mailbox {
lf_receiver::Result process(lf_receiver::State& receiver,lf_foreground::State& mailbox,
    const std::uint8_t chunk[14]) noexcept {
    const auto result=lf_receiver::process(receiver,chunk);
    if(result.mirror_index==mailbox_mirror_index){
        mailbox.offset_words=static_cast<std::uint16_t>(result.mirror_value);
        mailbox.pending=0;mailbox.reserved=0;
    }
    // capture_snapshot is original8804, outside the receiver's E90C..ED0C span.
    return result;
}
}
namespace {
struct Range{std::uintptr_t first,last;};
bool ranges(const void* const pointers[4],Range out[4]) noexcept {
    const std::size_t sizes[4]={sizeof(lf_receiver::State),sizeof(lf_foreground::State),14,sizeof(lf_receiver::Result)};
    const std::size_t aligns[4]={alignof(lf_receiver::State),alignof(lf_foreground::State),1,alignof(lf_receiver::Result)};
    for(unsigned i=0;i<4;++i){
        const auto first=reinterpret_cast<std::uintptr_t>(pointers[i]);
        if(!first||first%aligns[i]||first>std::numeric_limits<std::uintptr_t>::max()-sizes[i])return false;
        out[i]={first,first+sizes[i]};
        for(unsigned j=0;j<i;++j)if(out[i].first<out[j].last&&out[j].first<out[i].last)return false;
    }
    return true;
}
}
extern "C" int lf_receiver_mailbox_process(lf_receiver::State* r,lf_foreground::State* m,
    const std::uint8_t* chunk,lf_receiver::Result* out) noexcept {
    const void* objects[4]={r,m,chunk,out};Range spans[4];
    if(!ranges(objects,spans)||!lf_receiver::valid(*r))return -1;
    *out=lf_receiver_mailbox::process(*r,*m,chunk);return 0;
}
