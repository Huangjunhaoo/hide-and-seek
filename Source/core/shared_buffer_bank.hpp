#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace lf_buffers {
constexpr std::size_t main_bytes = 131072;
constexpr std::size_t main_float_count = 32768;
constexpr std::size_t main_s16_count = 65536;
constexpr std::size_t short_float_count = 8192;
enum class MainFormat : std::uint32_t { float32 = 0, split_s16 = 1 };

// One logical ring, two correctly typed representations. Only the active view
// is authoritative. A format change copies its exact object representation;
// audio processing within one format does not copy the whole ring.
class alignas(16) MainRing {
public:
    float* floats() noexcept;
    std::int16_t* split_s16() noexcept;
    std::byte* bytes() noexcept;
    const std::byte* bytes() const noexcept;
    MainFormat format() const noexcept { return active_; }
private:
    alignas(16) std::array<float, main_float_count> float_view_{};
    alignas(16) std::array<std::int16_t, main_s16_count> s16_view_{};
    MainFormat active_ = MainFormat::float32;
};

struct alignas(16) Bank {
    MainRing main[2][2];
    alignas(16) std::array<float, short_float_count> short_ring[2][2]{};
};
// Pointers from the inactive representation must not be retained across a
// format change. Reacquire the current view when binding a leaf or clear worker.
// Short rings use float32 throughout Tape/Swell/Impulse and share their prefixes.
}

extern "C" {
std::size_t lf_shared_bank_bytes();
std::size_t lf_shared_bank_alignment();
int lf_shared_bank_construct(void* storage, std::size_t storage_bytes);
int lf_shared_bank_destroy(void* storage);
void* lf_shared_bank_main(void* storage, std::uint32_t slot, std::uint32_t channel, std::uint32_t format);
void* lf_shared_bank_main_bytes(void* storage, std::uint32_t slot, std::uint32_t channel);
void* lf_shared_bank_short(void* storage, std::uint32_t slot, std::uint32_t channel);
int lf_shared_bank_current_format(void* storage, std::uint32_t slot, std::uint32_t channel);
int lf_shared_bank_export_main(void* storage, std::uint32_t slot, std::uint32_t channel, void* output, std::size_t bytes);
int lf_shared_bank_import_main(void* storage, std::uint32_t slot, std::uint32_t channel, const void* input, std::size_t bytes);
}
