#pragma once
#include "readable_control_receiver.hpp"
#include "foreground_protocol.hpp"
namespace lf_receiver_mailbox {
// Receiver raw word21 maps original0x2406E960: offset(u16),pending(u8),
// adjacent raw byte. A byte-valued mirror store writes a completeu32 word.
constexpr std::uint32_t mailbox_mirror_index=21;
// One serialized receiver event; both objects are borrowed,not re-owned.
// The mirror event also occurs on the first synchronization scan/no-copy call.
// No queue,HAL,thread synchronization,or other high-index owner mapping added.
lf_receiver::Result process(lf_receiver::State&,lf_foreground::State&,
                            const std::uint8_t chunk14[14]) noexcept;
}
extern "C" {
// Live aligned disjoint objects. Missing/alignment/range/overlap/receiver-domain
// rejection occurs before state/result mutation; no arbitrary pointer guarantee.
int lf_receiver_mailbox_process(lf_receiver::State*,lf_foreground::State*,
                               const std::uint8_t chunk14[14],lf_receiver::Result*) noexcept;
}
