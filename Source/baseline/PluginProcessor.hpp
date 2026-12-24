#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Controls.hpp"
#include "PluginTransport.hpp"
#include <memory>
#include <limits>
namespace lf_baseline {
class Processor final:public juce::AudioProcessor,private juce::Timer {
public:
 Processor();
 ~Processor()override{stopTimer();}
 const juce::String getName()const override{return "LostFound Research v15";}
 void prepareToPlay(double,int)override;
 void releaseResources()override{ready=false;}
 void reset()override;
 bool isBusesLayoutSupported(const BusesLayout&)const override;
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
 void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
 bool acceptsMidi()const override{return false;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return std::numeric_limits<double>::infinity();}
 bool hasEditor()const override{return true;}
 juce::AudioProcessorEditor* createEditor()override;
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return "Current";}
 void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock&)override;
 void setStateInformation(const void*,int)override;
 juce::AudioProcessorParameter*getBypassParameter()const override{return parameters[Bypass];}
 // Offline diagnostics; these access no devices and are not product controls.
 Snapshot snapshot()const noexcept{return controls.readForState();}
 bool restoreSnapshot(const Snapshot&s)noexcept{return controls.restore(s);}
 int failure()const noexcept{return fault.load();}
 std::uint64_t rejectedStates()const noexcept{return stateRejects.load();}
 const lf_research::Engine&engineForTest()const noexcept{return *engine;}
 const PluginTransport&transportForTest()const noexcept{return *transport;}
private:
 class ParameterValue;
 void render(juce::AudioBuffer<float>&,bool);
 static void native(const std::int32_t*,std::int32_t*,void*);
 void refresh()noexcept;
 void timerCallback()override;
 Controls controls;
 std::array<juce::AudioProcessorParameter*,ParameterCount>parameters{};
 std::unique_ptr<lf_research::Engine>engine;
 std::unique_ptr<PluginTransport>transport;
 Snapshot current{};std::uint64_t revision=~std::uint64_t(0);
 Snapshot lastNotified{};
 std::array<std::array<float,256>,2>scratchIn{},scratchOut{};
 std::array<std::array<float,8192>,2>dry{};unsigned dryAt=0;
 float inputSmooth=1,outputSmooth=0,bypassSmooth=0;
 bool ready=false;std::atomic<int>fault{0};std::atomic<std::uint64_t>stateRejects{0};
};
}
