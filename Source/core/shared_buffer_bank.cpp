#include "shared_buffer_bank.hpp"
#include <cstring>
#include <new>

namespace lf_buffers {
float* MainRing::floats() noexcept {
    if (active_ != MainFormat::float32) {
        std::memcpy(float_view_.data(), s16_view_.data(), main_bytes);
        active_ = MainFormat::float32;
    }
    return float_view_.data();
}
std::int16_t* MainRing::split_s16() noexcept {
    if (active_ != MainFormat::split_s16) {
        std::memcpy(s16_view_.data(), float_view_.data(), main_bytes);
        active_ = MainFormat::split_s16;
    }
    return s16_view_.data();
}
std::byte* MainRing::bytes() noexcept {
    return active_ == MainFormat::float32
        ? reinterpret_cast<std::byte*>(float_view_.data())
        : reinterpret_cast<std::byte*>(s16_view_.data());
}
const std::byte* MainRing::bytes() const noexcept {
    return active_ == MainFormat::float32
        ? reinterpret_cast<const std::byte*>(float_view_.data())
        : reinterpret_cast<const std::byte*>(s16_view_.data());
}
}

namespace {
bool aligned(const void* pointer) noexcept {
    return pointer && reinterpret_cast<std::uintptr_t>(pointer) % alignof(lf_buffers::Bank) == 0;
}
bool valid(const void* pointer, std::uint32_t slot, std::uint32_t channel) noexcept {
    return aligned(pointer) && slot < 2 && channel < 2;
}
lf_buffers::Bank& bank(void* pointer) noexcept { return *static_cast<lf_buffers::Bank*>(pointer); }
}

extern "C" {
std::size_t lf_shared_bank_bytes() { return sizeof(lf_buffers::Bank); }
std::size_t lf_shared_bank_alignment() { return alignof(lf_buffers::Bank); }
int lf_shared_bank_construct(void* storage, std::size_t bytes) {
    if (!aligned(storage) || bytes < sizeof(lf_buffers::Bank)) return -1;
    ::new (storage) lf_buffers::Bank{};
    return 0;
}
int lf_shared_bank_destroy(void* storage) {
    if (!aligned(storage)) return -1;
    bank(storage).~Bank();
    return 0;
}
void* lf_shared_bank_main(void* storage, std::uint32_t slot, std::uint32_t channel, std::uint32_t format) {
    if (!valid(storage, slot, channel) || format > 1) return nullptr;
    auto& ring = bank(storage).main[slot][channel];
    return format == 0 ? static_cast<void*>(ring.floats()) : static_cast<void*>(ring.split_s16());
}
void* lf_shared_bank_main_bytes(void* storage, std::uint32_t slot, std::uint32_t channel) {
    return valid(storage, slot, channel) ? bank(storage).main[slot][channel].bytes() : nullptr;
}
void* lf_shared_bank_short(void* storage, std::uint32_t slot, std::uint32_t channel) {
    return valid(storage, slot, channel) ? bank(storage).short_ring[slot][channel].data() : nullptr;
}
int lf_shared_bank_current_format(void* storage, std::uint32_t slot, std::uint32_t channel) {
    return valid(storage, slot, channel) ? static_cast<int>(bank(storage).main[slot][channel].format()) : -1;
}
int lf_shared_bank_export_main(void* storage, std::uint32_t slot, std::uint32_t channel, void* output, std::size_t bytes) {
    if (!valid(storage, slot, channel) || !output || bytes != lf_buffers::main_bytes) return -1;
    std::memmove(output, bank(storage).main[slot][channel].bytes(), bytes);
    return 0;
}
int lf_shared_bank_import_main(void* storage, std::uint32_t slot, std::uint32_t channel, const void* input, std::size_t bytes) {
    if (!valid(storage, slot, channel) || !input || bytes != lf_buffers::main_bytes) return -1;
    std::memmove(bank(storage).main[slot][channel].bytes(), input, bytes);
    return 0;
}
}
