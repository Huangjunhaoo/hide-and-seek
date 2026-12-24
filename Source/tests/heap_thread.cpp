#include "heap_thread.hpp"
#include <atomic>
#include <cstdlib>
#include <pthread.h>
namespace {
std::atomic<bool> enabled{false};std::atomic<pthread_t> owner{nullptr};std::atomic<std::uint64_t> counts[6]{};
void hit(unsigned i){if(enabled.load(std::memory_order_relaxed)&&pthread_self()==owner.load(std::memory_order_relaxed))counts[i].fetch_add(1,std::memory_order_relaxed);}
extern "C" void* observed_malloc(std::size_t n){hit(0);return std::malloc(n);}
extern "C" void* observed_calloc(std::size_t n,std::size_t z){hit(1);return std::calloc(n,z);}
extern "C" void* observed_realloc(void* p,std::size_t n){hit(2);return std::realloc(p,n);}
extern "C" void observed_free(void* p){hit(3);std::free(p);}
extern "C" int observed_posix_memalign(void**p,std::size_t a,std::size_t n){hit(4);return posix_memalign(p,a,n);}
extern "C" void* observed_aligned_alloc(std::size_t a,std::size_t n){hit(5);return std::aligned_alloc(a,n);}
struct Binding{const void* replacement;const void* original;};
__attribute__((used,section("__DATA,__interpose,interposing")))static const Binding bindings[]={
 {(const void*)&observed_malloc,(const void*)&malloc},{(const void*)&observed_calloc,(const void*)&calloc},{(const void*)&observed_realloc,(const void*)&realloc},{(const void*)&observed_free,(const void*)&free},{(const void*)&observed_posix_memalign,(const void*)&posix_memalign},{(const void*)&observed_aligned_alloc,(const void*)&aligned_alloc}};
}
extern "C" void host_heap_begin(){enabled=false;owner=pthread_self();for(auto& c:counts)c=0;enabled=true;}
extern "C" void host_heap_end(HostHeapCounts* result){enabled=false;if(result)for(unsigned i=0;i<6;++i)result->v[i]=counts[i].load();}
