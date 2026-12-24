#include <cstdlib>
#include <cstdint>
#include <new>
static void* volatile escaped;
extern "C" unsigned allocation_probe_C(){
 auto* a=static_cast<unsigned char*>(std::malloc(71));if(!a)return 0;escaped=a;a[0]=17;
 a=static_cast<unsigned char*>(std::realloc(a,139));if(!a)return 0;escaped=a;unsigned value=a[0];
 auto* b=static_cast<unsigned char*>(std::calloc(3,23));if(!b)return 0;escaped=b;value+=b[0];std::free(a);std::free(b);
 void* aligned=nullptr;if(posix_memalign(&aligned,64,128))return 0;escaped=aligned;std::free(aligned);
 auto* c=std::aligned_alloc(64,128);if(!c)return 0;escaped=c;std::free(c);return value;
}
extern "C" unsigned allocation_probe_CXX(){auto* p=new unsigned[32];escaped=p;p[0]=29;unsigned value=p[0];delete[] p;return value;}
