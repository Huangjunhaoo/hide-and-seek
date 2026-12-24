#pragma once
#include <atomic>
struct MonitorStats {
 std::atomic<uint64_t> callbacks{0},frames{0},nonfiniteInput{0},nonfiniteOutput{0},overBudget{0},longGaps{0};
 std::atomic<double> inputPeak{0},outputPeak{0},maximumCPUPercent{0},maximumGapMs{0};int64_t previous=0;
 void reset()noexcept{callbacks=0;frames=0;nonfiniteInput=0;nonfiniteOutput=0;overBudget=0;longGaps=0;inputPeak=0;outputPeak=0;maximumCPUPercent=0;maximumGapMs=0;previous=0;}
 void record(int64_t began,const float*const*in,int inputs,float*const*out,int outputs,int n,double sampleRate)noexcept{
  double a=0,b=0;uint64_t badIn=0,badOut=0;for(int c=0;c<inputs;++c)if(in&&in[c])for(int i=0;i<n;++i){const double x=in[c][i];if(std::isfinite(x))a=std::max(a,std::abs(x));else ++badIn;}for(int c=0;c<outputs;++c)if(out&&out[c])for(int i=0;i<n;++i){const double x=out[c][i];if(std::isfinite(x))b=std::max(b,std::abs(x));else ++badOut;}
  inputPeak=a;outputPeak=b;nonfiniteInput.fetch_add(badIn,std::memory_order_relaxed);nonfiniteOutput.fetch_add(badOut,std::memory_order_relaxed);frames.fetch_add(unsigned(n),std::memory_order_relaxed);callbacks.fetch_add(1,std::memory_order_relaxed);
  const double budget=double(n)/sampleRate,elapsed=juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks()-began);const double cpu=100*elapsed/budget;if(cpu>maximumCPUPercent.load())maximumCPUPercent=cpu;if(elapsed>budget)++overBudget;
  if(previous){const double gap=juce::Time::highResolutionTicksToSeconds(began-previous);if(gap*1000>maximumGapMs.load())maximumGapMs=gap*1000;if(gap>budget*1.75)++longGaps;}previous=began;
 }
 void append(juce::DynamicObject&d)const{d.setProperty("callback_count",(juce::int64)callbacks.load());d.setProperty("processed_frames",(juce::int64)frames.load());d.setProperty("nonfinite_input_samples",(juce::int64)nonfiniteInput.load());d.setProperty("nonfinite_output_samples",(juce::int64)nonfiniteOutput.load());d.setProperty("callback_over_budget",(juce::int64)overBudget.load());d.setProperty("long_callback_gaps",(juce::int64)longGaps.load());d.setProperty("maximum_callback_CPU_percent",maximumCPUPercent.load());d.setProperty("maximum_callback_gap_ms",maximumGapMs.load());d.setProperty("input_peak",inputPeak.load());d.setProperty("output_peak",outputPeak.load());}
};
