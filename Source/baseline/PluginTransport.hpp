#pragma once
#include "HostAdapter.hpp"
namespace lf_baseline {
// The immutable reference adapter has no stream-only reset. This wrapper uses
// its public FIR implementation and preserves its ordinary conversion policy.
class PluginTransport {
public:
 using Native=lf_research::HostAdapter::Native;
 bool prepare(double hostRate,double referenceRate,Native,void*) noexcept;
 void resetStream() noexcept;
 void process(const float*,const float*,float*,float*,std::size_t) noexcept;
 unsigned paddingLatency()const noexcept{return padding;}
 double nominalLatencySamples()const noexcept{return double(padding)+(sameRate?0.:127.5+127.5*host/reference);}
 std::uint64_t underflows()const noexcept{return underflow;}
 std::uint64_t overflows()const noexcept{return overflow;}
 std::uint64_t invalidInputs()const noexcept{return invalid;}
 std::uint64_t nativeBlocks()const noexcept{return blocks;}
private:
 static std::int32_t quantize(float) noexcept;
 void nativeSample(float,float) noexcept;
 void enqueue(float,float) noexcept;
 static constexpr unsigned capacity=8192;
 lf_research::RateConverter down,up;
 std::array<std::array<float,capacity>,2>fifo{};
 std::array<std::int32_t,64>input{},output{};
 unsigned read=0,write=0,available=0,nativeAt=0,padding=0;bool sameRate=true,ready=false;
 double host=48000,reference=48000;Native native=nullptr;void*context=nullptr;
 std::uint64_t underflow=0,overflow=0,invalid=0,blocks=0;
};
}
