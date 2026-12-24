#include "mode_transition.hpp"
#include <cmath>
#include <cstring>
#include <limits>

namespace lf::mode_transition {
void process(State& state, const Inputs& inputs, const Buffers& buffers,
             Initializer initialize, void* context, Frame& frame) noexcept {
    frame = {};
    for (std::uint32_t slot = 0; slot < 2; ++slot) {
        auto& s = state.slot[slot];
        if (s.request == 1 && inputs.mode_fade[slot] <= 0.0f) {
            if (s.current_mode != s.pending_mode && s.clearing == 0) {
                s.clearing = 1;
                s.clear_index = 0;
                frame.started_mask |= 1u << slot;
            }
            if (s.spread_actual != s.spread_target) {
                s.spread_actual = s.spread_target;
                s.request = 0;
                frame.spread_committed_mask |= 1u << slot;
            }
            if (state.route_actual != state.route_target) {
                state.route_actual = state.route_target;
                state.slot[0].request = state.slot[1].request = 0;
                frame.route_committed = 1;
            }
            if (state.common_flag_actual != state.common_flag_target) {
                state.common_flag_actual = state.common_flag_target;
                state.slot[0].request = state.slot[1].request = 0;
                frame.common_flag_committed = 1;
            }
        }
        if (s.clearing != 0) {
            const auto index = s.clear_index;
            const auto short_index = index & (short_words - 1);
            for (std::uint32_t channel = 0; channel < 2; ++channel) {
                std::memset(buffers.main[slot][channel] + 4 * index, 0, 4);
                std::memset(buffers.short_ring[slot][channel] + 4 * short_index, 0, 4);
            }
            frame.words_cleared[slot] = 4;
            if (index + 1 == main_words) {
                s.clear_index = 0;
                s.request = 0;
                s.clearing = 0;
                s.current_mode = s.pending_mode;
                frame.completed_mask |= 1u << slot;
                const auto event = frame.initializer_count++;
                frame.initializer_slot[event] = slot;
                frame.initializer_mode[event] = s.current_mode;
                initialize(slot, s.current_mode, context);
            } else {
                s.clear_index = index + 1;
            }
        }
    }
}
}
namespace {
bool valid(const lf::mode_transition::State& s, const lf::mode_transition::Inputs& in,
           const lf::mode_transition::Buffers& b) noexcept {
    if (s.route_actual > 2 || s.route_target > 2 ||
        s.common_flag_actual > 1 || s.common_flag_target > 1) return false;
    for (unsigned k = 0; k < 2; ++k) {
        const auto& slot = s.slot[k];
        if (slot.clearing > 255 || slot.clear_index >= 32768 ||
            slot.current_mode > 12 || slot.pending_mode > 12 ||
            !std::isfinite(in.mode_fade[k]) || !std::isfinite(slot.spread_actual) ||
            !std::isfinite(slot.spread_target) || slot.spread_actual < 0 ||
            slot.spread_actual > 1 || slot.spread_target < 0 || slot.spread_target > 1)
            return false;
    }
    std::uintptr_t begin[8], end[8];
    for (unsigned j = 0; j < 8; ++j) {
        const auto p = j < 4 ? b.main[j / 2][j % 2] : b.short_ring[(j - 4) / 2][(j - 4) % 2];
        const auto length = j < 4 ? 131072u : 32768u;
        begin[j] = reinterpret_cast<std::uintptr_t>(p);
        if (!p || begin[j] > std::numeric_limits<std::uintptr_t>::max() - length) return false;
        end[j] = begin[j] + length;
        for (unsigned i = 0; i < j; ++i)
            if (begin[j] < end[i] && begin[i] < end[j]) return false;
    }
    return true;
}
}
extern "C" int lf_mode_transition_process(lf::mode_transition::State* s,
    const lf::mode_transition::Inputs* in, const lf::mode_transition::Buffers* b,
    lf::mode_transition::Initializer init, void* context, lf::mode_transition::Frame* out) noexcept {
    if (!s || !in || !b || !init || !out) return -1;
    if (!valid(*s, *in, *b)) return -2;
    lf::mode_transition::process(*s, *in, *b, init, context, *out);
    return 0;
}
extern "C" std::size_t lf_mode_transition_state_size() noexcept { return sizeof(lf::mode_transition::State); }
extern "C" std::size_t lf_mode_transition_inputs_size() noexcept { return sizeof(lf::mode_transition::Inputs); }
extern "C" std::size_t lf_mode_transition_buffers_size() noexcept { return sizeof(lf::mode_transition::Buffers); }
extern "C" std::size_t lf_mode_transition_frame_size() noexcept { return sizeof(lf::mode_transition::Frame); }
