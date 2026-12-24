#pragma once
#include "ResearchEngine.hpp"
#include <algorithm>
namespace lf_research {
// Exposes the existing two internal selectors. It does not assert how the
// upstream mainboard distributes the pedal's single public MIDI CC33.
inline unsigned resonatorType(const Panel& p, unsigned slot) noexcept {
    if (slot > 1) return 0;
    const auto raw = (p.extended[6] >> (slot ? 4 : 0)) & 3u;
    // Preserve the core's interpretation of old raw zero selectors as clipped.
    return raw == 1 ? 0 : raw == 2 ? 1 : 2;
}
inline void setResonatorType(Panel& p, unsigned slot, unsigned type) noexcept {
    if (slot > 1) return;
    const auto shift = slot ? 4u : 0u;
    p.extended[6] = std::uint8_t((p.extended[6] & ~(3u << shift)) |
                                ((std::min(type, 2u) + 1u) << shift));
}
}
