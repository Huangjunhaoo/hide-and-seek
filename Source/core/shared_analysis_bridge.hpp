#pragma once
#include "readable_shared_analysis.hpp"
#include <cstring>
namespace lf_analysis {
// The last-bin right-neighbor load aliases the shared uint32 capture counter
// at original0x24008800. It is a raw-bit view, never float(counter).
// Callers updating the frontend counter must also update this shared view.
inline void set_capture_counter_alias(State& state,std::uint32_t counter) noexcept {
    static_assert(sizeof(counter)==sizeof(state.magnitude[256]));
    std::memcpy(&state.magnitude[256],&counter,sizeof(counter));
}
}
