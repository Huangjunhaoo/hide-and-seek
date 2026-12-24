#pragma once
#include <cstdint>
struct HostHeapCounts{std::uint64_t v[6]{};};
extern "C" void host_heap_begin();
extern "C" void host_heap_end(HostHeapCounts*);
