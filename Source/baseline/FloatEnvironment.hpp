#pragma once
#include <cstdint>
namespace lf_baseline {
// Preserve the caller's FP environment; the core was qualified with IEEE
// rounding and gradual underflow, rather than an arbitrary host's FPCR.
class FloatEnvironment {
#if defined(__aarch64__)
 std::uint64_t control=0,status=0;
public:
 FloatEnvironment()noexcept{
  asm volatile("mrs %0, fpcr":"=r"(control));asm volatile("mrs %0, fpsr":"=r"(status));
  const auto ieee=control&~((std::uint64_t(3)<<22)|(std::uint64_t(1)<<24)|(std::uint64_t(1)<<25)|(std::uint64_t(1)<<19)|(std::uint64_t(31)<<8)|(std::uint64_t(1)<<15));
  asm volatile("msr fpcr, %0\n\tisb"::"r"(ieee):"memory");
 }
 ~FloatEnvironment(){asm volatile("msr fpcr, %0\n\tmsr fpsr, %1\n\tisb"::"r"(control),"r"(status):"memory");}
#else
#error This research build is qualified for Apple Silicon arm64 only.
#endif
 FloatEnvironment(const FloatEnvironment&)=delete;
 FloatEnvironment&operator=(const FloatEnvironment&)=delete;
};
}
