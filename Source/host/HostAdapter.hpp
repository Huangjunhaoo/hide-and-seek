#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace lf_research {
// Causal, rate-aware FIR. Coefficients are prepared before audio starts.
// Clock coordinates do not establish a physical pedal sampling frequency.
class RateConverter {
public:
 static constexpr unsigned taps=256,phases=1024;
 bool prepare(double sourceRate,double destinationRate) noexcept;
 void reset() noexcept{position=inputs=0;head=0;history={};}
 template<class Emit>void push(float left,float right,Emit emit) noexcept{
  history[0][head]=left;history[1][head]=right;const auto index=inputs++;
  while(position/outTicks<=index){
   const auto rem=position%outTicks;const double phase=double(rem)*phases/double(outTicks);
   const unsigned p=unsigned(phase);const float alpha=float(phase-p);float out[2]{};
   for(unsigned j=0;j<taps;++j){
    const float a=coeff[p*taps+j],b=coeff[(p+1)*taps+j];const float c=a+alpha*(b-a);
    const unsigned at=(head-j)&(taps-1);out[0]+=history[0][at]*c;out[1]+=history[1][at]*c;
   }
   emit(out[0],out[1]);position+=inTicks;
  }
  head=(head+1)&(taps-1);
 }
private:
 std::array<float,(phases+1)*taps>coeff{};
 std::array<std::array<float,taps>,2>history{};
 std::uint64_t inTicks=1,outTicks=1,position=0,inputs=0;unsigned head=0;
};
class HostAdapter {
public:
 using Native=void(*)(const std::int32_t*,std::int32_t*,void*);
 bool prepare(double hostRate,double referenceRate,Native,void*) noexcept;
 void process(const float* left,const float* right,float* outLeft,float* outRight,std::size_t frames) noexcept;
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
 RateConverter down,up;
 std::array<std::array<float,capacity>,2>fifo{};
 std::array<std::int32_t,64>input{},output{};
 unsigned read=0,write=0,available=0,nativeAt=0,padding=0;bool sameRate=true,ready=false;
 double host=48000,reference=48000;Native native=nullptr;void* context=nullptr;
 std::uint64_t underflow=0,overflow=0,invalid=0,blocks=0;
};
}
