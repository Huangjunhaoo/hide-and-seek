#include "PluginProcessor.hpp"
#include "FloatEnvironment.hpp"
#include <algorithm>
#include <limits>
namespace lf_baseline {
namespace {
constexpr const char*ids[]={"left_mode","right_mode","left_on","right_on","left_hold","right_hold","left_time","left_modify","left_alt","right_time","right_modify","right_alt","mix","blend","glue","spill","left_eq","right_eq","master_wet","route","spread","bypass","input_db","output_db"};
constexpr const char*names[]={"Left Mode","Right Mode","Left On","Right On","Left Hold","Right Hold","Left Time","Left Modify","Left Alt","Right Time","Right Modify","Right Alt","Mix","Blend","Glue","Spill","Left EQ","Right EQ","Master Wet","Route","Spread","Bypass","Input Gain","Output Gain"};
constexpr const char*modes[]={"1A Slow-verb","1B Useful Ambience","2A Orchestral Swell","2B Pitch Repeater","3A Pinging Phaser","3B Spectral Modulator","4A Tape Echo","4B Grain Tumbler","5A Impulse Synthesizer","5B Sympathetic Resonator","6A Ensemble Expander","6B Gen Lite"};
juce::NormalisableRange<float>range(Parameter p){
 if(p<=RightMode)return {0,11,1};if(p<=RightHold||p==Bypass)return {0,1,1};
 if(p==Route)return {0,2,1};if(p==Spread)return {0,3,1};if(p==InputDB)return {-36,24,.1f};if(p==OutputDB)return {-36,0,.1f};return {0,255,1};
}
float approach(float a,float b)noexcept{return a+std::clamp(b-a,-.002f,.002f);}
}
class Processor::ParameterValue final:public juce::RangedAudioParameter {
 Controls&controls;Parameter id;const juce::NormalisableRange<float>limits;mutable std::atomic<float>lastValue;
public:
 ParameterValue(Controls&c,Parameter p):RangedAudioParameter(juce::ParameterID(ids[p],1),names[p],juce::AudioProcessorParameterWithIDAttributes().withLabel(p>=InputDB?"dB":"").withMeta(p==LeftMode||p==RightMode||p==LeftModify||p==RightModify)),controls(c),id(p),limits(range(p)),lastValue(limits.convertTo0to1(get(Snapshot{},p))){}
 const juce::NormalisableRange<float>&getNormalisableRange()const override{return limits;}
 float getValue()const override{Snapshot s;if(controls.read(s)){const auto value=convertTo0to1(get(s,id));lastValue.store(value);return value;}return lastValue.load();}
 void setValue(float v)override{if(std::isfinite(v))controls.setParameter(id,convertFrom0to1(std::clamp(v,0.f,1.f)));}
 float getDefaultValue()const override{return convertTo0to1(get(Snapshot{},id));}
 bool isDiscrete()const override{return id<InputDB;}
 bool isBoolean()const override{return(id>=LeftOn&&id<=RightHold)||id==Bypass;}
 juce::String getText(float v,int max)const override{
  const float value=convertFrom0to1(v);juce::String text;
  if(id<=RightMode)text=modes[unsigned(value)];
  else if(id==Route){constexpr const char*t[]={"Left to Right","Parallel","Right to Left"};text=t[unsigned(value)];}
  else if(id==Spread){constexpr const char*t[]={"Off","Left","Both","Right"};text=t[unsigned(value)];}
  else if(isBoolean())text=value>=.5f?"On":"Off";
  else text=juce::String(value,id>=InputDB?1:0);
  return max>0?text.substring(0,max):text;
 }
 float getValueForText(const juce::String&t)const override{
  if(id<=RightMode){for(unsigned i=0;i<12;++i)if(t.equalsIgnoreCase(modes[i]))return convertTo0to1(float(i));}
  if(id==Route){const char*choices[]={"Left to Right","Parallel","Right to Left"};for(unsigned i=0;i<3;++i)if(t.equalsIgnoreCase(choices[i]))return convertTo0to1(float(i));}
  if(id==Spread){const char*choices[]={"Off","Left","Both","Right"};for(unsigned i=0;i<4;++i)if(t.equalsIgnoreCase(choices[i]))return convertTo0to1(float(i));}
  if(isBoolean()&&(t.equalsIgnoreCase("On")||t.equalsIgnoreCase("Off")))return t.equalsIgnoreCase("On")?1.f:0.f;
  return convertTo0to1(t.getFloatValue());
 }
};
Processor::Processor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),engine(std::make_unique<lf_research::Engine>()),transport(std::make_unique<PluginTransport>()){
 for(unsigned i=0;i<ParameterCount;++i){parameters[i]=new ParameterValue(controls,Parameter(i));addParameter(parameters[i]);}
 startTimerHz(30);
}
void Processor::timerCallback(){
 Snapshot s;if(!controls.read(s))return;const auto previous=lastNotified;lastNotified=s;
 // Coupled mode/MODIFY changes and state restores reach host controllers on
 // the message thread. No listener locks or host notifications in render.
 for(unsigned i=0;i<ParameterCount;++i)if(get(s,Parameter(i))!=get(previous,Parameter(i)))parameters[i]->sendValueChangedMessageToListeners(parameters[i]->getValue());
}
bool Processor::isBusesLayoutSupported(const BusesLayout&layout)const{return layout.getMainInputChannelSet()==juce::AudioChannelSet::stereo()&&layout.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
void Processor::refresh()noexcept{
 Snapshot s;std::uint64_t token;if(controls.read(s,&token)&&token!=revision){if(std::memcmp(&s.panel,&current.panel,sizeof s.panel)||revision==~std::uint64_t(0))engine->apply(s.panel);current=s;revision=token;}
}
void Processor::prepareToPlay(double hostRate,int){
 FloatEnvironment environment;ready=false;fault=0;
 current=controls.readForState();revision=~std::uint64_t(0);
 if(!engine->reset()){fault=-2001;return;}refresh();
 if(!transport->prepare(hostRate,31250.,native,this)){fault=-2002;return;}
 const auto latency=int(std::ceil(transport->nominalLatencySamples()));if(latency>=int(dry[0].size())){fault=-2003;return;}setLatencySamples(latency);
 dry={};dryAt=0;inputSmooth=std::pow(10.f,current.inputDB/20.f);outputSmooth=0;bypassSmooth=(current.flags&1)?1.f:0.f;ready=true;
}
void Processor::reset(){
 FloatEnvironment environment;if(!ready)return;
 if(!engine->reset()){fault=-2001;ready=false;return;}
 revision=~std::uint64_t(0);refresh();transport->resetStream();dry={};dryAt=0;fault=0;
 inputSmooth=std::pow(10.f,current.inputDB/20.f);outputSmooth=0;bypassSmooth=(current.flags&1)?1.f:0.f;
}
void Processor::native(const std::int32_t*in,std::int32_t*out,void*context){
 auto&p=*static_cast<Processor*>(context);p.refresh();const auto code=p.engine->process32(in,out);if(code)p.fault=code;
}
void Processor::processBlock(juce::AudioBuffer<float>&b,juce::MidiBuffer&m){m.clear();render(b,false);}
void Processor::processBlockBypassed(juce::AudioBuffer<float>&b,juce::MidiBuffer&m){m.clear();render(b,true);}
void Processor::render(juce::AudioBuffer<float>&b,bool hostBypassed){
 FloatEnvironment environment;const unsigned frames=unsigned(b.getNumSamples());
 if(!ready||b.getNumChannels()!=2||fault.load()){b.clear();return;}
 refresh();const float inGain=std::pow(10.f,current.inputDB/20.f),outGain=std::pow(10.f,current.outputDB/20.f),bypassTarget=(hostBypassed||(current.flags&1))?1.f:0.f;
 auto*l=b.getWritePointer(0);auto*r=b.getWritePointer(1);
 for(unsigned offset=0;offset<frames;){const unsigned n=std::min(256u,frames-offset);
  for(unsigned j=0;j<n;++j){inputSmooth=approach(inputSmooth,inGain);scratchIn[0][j]=l[offset+j]*inputSmooth;scratchIn[1][j]=r[offset+j]*inputSmooth;}
  transport->process(scratchIn[0].data(),scratchIn[1].data(),scratchOut[0].data(),scratchOut[1].data(),n);
  for(unsigned j=0;j<n;++j){const unsigned at=(dryAt+dry[0].size()-unsigned(getLatencySamples()))&(dry[0].size()-1);
   const float a=l[offset+j],c=r[offset+j],dl=dry[0][at],dr=dry[1][at];dry[0][dryAt]=std::isfinite(a)?a:0.f;dry[1][dryAt]=std::isfinite(c)?c:0.f;dryAt=(dryAt+1)&(dry[0].size()-1);
   outputSmooth=approach(outputSmooth,outGain);bypassSmooth=approach(bypassSmooth,bypassTarget);
   l[offset+j]=scratchOut[0][j]*outputSmooth*(1.f-bypassSmooth)+dl*bypassSmooth;r[offset+j]=scratchOut[1][j]*outputSmooth*(1.f-bypassSmooth)+dr*bypassSmooth;
  }offset+=n;
 }
 if(fault.load())b.clear();
}
juce::AudioProcessorEditor*Processor::createEditor(){return new juce::GenericAudioProcessorEditor(*this);}
void Processor::getStateInformation(juce::MemoryBlock&out){auto wire=encode(controls.readForState());out.replaceAll(wire.data(),wire.size());}
void Processor::setStateInformation(const void*data,int size){Snapshot s;if(size<0||!decode(data,size_t(size),s)||!controls.restore(s))++stateRejects;}
}
juce::AudioProcessor*JUCE_CALLTYPE createBaselinePluginFilter(){return new lf_baseline::Processor();}
