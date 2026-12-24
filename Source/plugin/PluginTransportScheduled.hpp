#pragma once
#include "HostAdapter.hpp"
namespace lf_plugin {
// The native preview remains private until its complete foreground sequence
// finishes. The original FIR, quantization and initial padding are retained.
class ScheduledTransport {
public:
 using Native=lf_research::HostAdapter::Native;
 using Service=bool(*)(unsigned,std::int32_t*,void*);
 bool prepare(double,double,Native,Service,void*) noexcept;
 void resetStream(bool coreAlreadyReset=false) noexcept;
 void drain() noexcept {finishPending(255);}
 void process(const float*,const float*,float*,float*,std::size_t) noexcept;
 unsigned paddingLatency()const noexcept{return padding;}
 double nominalLatencySamples()const noexcept{return double(padding)+(sameRate?0.:127.5+127.5*host/reference);}
 std::uint64_t underflows()const noexcept{return underflow;}
 std::uint64_t overflows()const noexcept{return overflow;}
 std::uint64_t invalidInputs()const noexcept{return invalid;}
 std::uint64_t nativeBlocks()const noexcept{return blocks;}
 std::uint64_t forcedDrains()const noexcept{return forced;}
 std::uint64_t protocolErrors()const noexcept{return protocol;}
 unsigned quota()const noexcept{return serviceQuota;}
 bool pending()const noexcept{return outputPending;}
private:
 static std::int32_t quantize(float) noexcept;
 void nativeSample(float,float) noexcept;
 void enqueue(float,float) noexcept;
 void finishPending(unsigned) noexcept;
 void release() noexcept;
 static constexpr unsigned capacity=8192;
 lf_research::RateConverter down,up;
 std::array<std::array<float,capacity>,2>fifo{};
 std::array<std::int32_t,64>input{},output{};
 unsigned read=0,write=0,available=0,nativeAt=0,padding=0,serviceQuota=255;
 bool sameRate=true,ready=false,outputPending=false;
 double host=48000,reference=48000;Native native=nullptr;Service service=nullptr;void*context=nullptr;
 std::uint64_t underflow=0,overflow=0,invalid=0,blocks=0,forced=0,protocol=0;
};
}
