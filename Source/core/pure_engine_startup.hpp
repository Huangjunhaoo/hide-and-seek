#pragma once
#include "pure_engine_foreground.hpp"
#include "startup_numerics.hpp"
namespace lf_engine {
// Persistent original numerical/foreign banks not otherwise consumed by the
// current kernel-owned subsets. No original RAM/pointer/heap image is stored.
struct StartupStorage {lf_startup::Numerics numeric;};
// Constructed,live,disjoint caller objects. BSS/.data numerical profile and
// 24 selective initializers only; no HAL,UART,DMA,IRQ or physical boot claim.
// TIME remains the actual0, including its known existing kernel guard gap.
// The ordinary instance constructor is not this initialization operation.
bool cold_owned_initialize(State&,StartupStorage&,lf_foreground::State&,
                          AudioMailboxBuffers&,lf_startup::MathProfile=lf_startup::MathProfile::reference_semantic) noexcept;
}
