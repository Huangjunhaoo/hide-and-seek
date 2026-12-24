#include "PluginProcessor.hpp"
#include "FloatEnvironment.hpp"
#include "KnobEditor.hpp"
#include "ParameterDescriptions.hpp"
#include <algorithm>
#include <limits>
namespace lf_plugin {
namespace {
constexpr const char*ids[]={"left_mode","right_mode","left_on","right_on","left_hold","right_hold","left_time","left_modify","left_alt","right_time","right_modify","right_alt","mix","blend","glue","spill","left_eq","right_eq","master_wet","route","spread","bypass","input_db","output_db","left_resonator_type","right_resonator_type","sync","trails","kill_dry","ramp_enabled","ramp_left_time","ramp_left_modify","ramp_blend","ramp_right_modify","ramp_right_time","ramp_bounce","ramp_sweep","ramp_polarity","ramp_speed"};
constexpr const char*names[]={"Left Mode","Right Mode","Left On","Right On","Left Hold","Right Hold","Left Time","Left Modify","Left Alt","Right Time","Right Modify","Right Alt","Mix","Blend","Glue","Spill","Left EQ","Right EQ","Master Wet","Route","Spread","Bypass","Input Gain","Output Gain","Left Resonator Type","Right Resonator Type","Sync","Trails","Kill Dry","Ramp Enable","Ramp Left Time","Ramp Left Modify","Ramp Blend","Ramp Right Modify","Ramp Right Time","Ramp Bounce","Ramp Sweep","Ramp Polarity","Ramp Speed"};
static_assert(std::size(ids)==ParameterCount&&std::size(names)==ParameterCount);
constexpr const char*modes[]={"1A Slow-verb","1B Useful Ambience","2A Orchestral Swell","2B Pitch Repeater","3A Pinging Phaser","3B Spectral Modulator","4A Tape Echo","4B Grain Tumbler","5A Impulse Synthesizer","5B Sympathetic Resonator","6A Ensemble Expander","6B Gen Lite"};
juce::NormalisableRange<float>range(Parameter p){
 if(p<=RightMode)return {0,11,1};if(p<=RightHold||p==Bypass||p==Sync||p==Trails||p==KillDry||(p>=RampEnabled&&p<=RampPolarity))return {0,1,1};if(p==RampSpeed)return {0,127,1};
 if(p==LeftResonatorType||p==RightResonatorType)return {0,2,1};if(p==Route)return {0,2,1};if(p==Spread)return {0,3,1};if(p==LeftModify||p==RightModify)return {0,100,.1f};if(p==InputDB)return {-36,24,.1f};if(p==OutputDB)return {-36,0,.1f};return {0,255,1};
}
bool continuous(Parameter p){return(p>=LeftTime&&p<=MasterWet)||p==InputDB||p==OutputDB||p==RampSpeed;}
float approach(float a,float b)noexcept{return a+std::clamp(b-a,-.002f,.002f);}
float dryTarget(const Snapshot&s)noexcept{return get(s,KillDry)>=.5f?0.f:std::min(2.f*(1.f-std::min(float(double(s.panel.frame[2])*.004),1.f)),1.f);}
}
class Processor::ParameterValue final:public juce::RangedAudioParameter {
 Processor&owner;Controls&controls;Parameter id;const juce::NormalisableRange<float>limits;mutable std::atomic<float>lastValue;
 float normalized(const Snapshot&s)const noexcept{return(id==LeftModify||id==RightModify)?modifyUnit(s,id==RightModify):convertTo0to1(get(s,id));}
public:
 ParameterValue(Processor&o,Controls&c,Parameter p):RangedAudioParameter(juce::ParameterID(ids[p],1),names[p],juce::AudioProcessorParameterWithIDAttributes().withLabel((p==InputDB||p==OutputDB)?"dB":(continuous(p)?"%":"")).withMeta(p==LeftMode||p==RightMode||p==LeftModify||p==RightModify)),owner(o),controls(c),id(p),limits(range(p)),lastValue(0.f){}
 const juce::NormalisableRange<float>&getNormalisableRange()const override{return limits;}
 float getValue()const override{Snapshot s;if(controls.read(s)){const auto value=normalized(s);lastValue.store(value);return value;}return lastValue.load();}
 void setValue(float v)override{if(!std::isfinite(v))return;v=std::clamp(v,0.f,1.f);if(id==LeftModify||id==RightModify)controls.change([&](Snapshot&s){setModifyUnit(s,id==RightModify,v);});else controls.setParameter(id,convertFrom0to1(v));}
 float getDefaultValue()const override{return normalized(Snapshot{});}
 bool isDiscrete()const override{return id!=InputDB&&id!=OutputDB;}
 bool isBoolean()const override{return(id>=LeftOn&&id<=RightHold)||id==Bypass||id==Sync||id==Trails||id==KillDry||(id>=RampEnabled&&id<=RampBounce);}
 juce::String getText(float v,int max)const override{
  const float value=convertFrom0to1(v);juce::String text;
  if(id<=RightMode)text=modes[unsigned(value)];
  else if(id==Route){constexpr const char*t[]={"Left to Right","Parallel","Right to Left"};text=t[unsigned(value)];}
  else if(id==Spread){constexpr const char*t[]={"Off","Left","Both","Right"};text=t[unsigned(value)];}
  else if(id==LeftResonatorType||id==RightResonatorType){constexpr const char*t[]={"Hybrid","Clean","Clipped"};text=t[unsigned(value)];}
  else if(id==RampSweep)text=value>=.5f?"Top":"Bottom";
  else if(id==RampPolarity)text=value>=.5f?"Fall":"Rise";
  else if(id==InputDB||id==OutputDB)text=(value>0?"+":"")+juce::String(value,1)+" dB";
  else if(isBoolean())text=value>=.5f?"On":"Off";
  else {Snapshot state;if(controls.read(state))text=parameterDisplay(state,id,v,owner.synchronizedBPM());else text=juce::String(int(std::lround(100.f*v)))+"%";}
  return max>0?text.substring(0,max):text;
 }
 float getValueForText(const juce::String&t)const override{
  if(id==InputDB||id==OutputDB)return convertTo0to1(t.getFloatValue());
  if(id==RampSweep&&(t.equalsIgnoreCase("Top")||t.equalsIgnoreCase("Bottom")))return t.equalsIgnoreCase("Top")?1.f:0.f;
  if(id==RampPolarity&&(t.equalsIgnoreCase("Fall")||t.equalsIgnoreCase("Rise")))return t.equalsIgnoreCase("Fall")?1.f:0.f;
  Snapshot state;if(controls.read(state)){const float note=noteInput(state,id,t,owner.synchronizedBPM());if(note>=0)return note;}
  if(id<=RightMode){for(unsigned i=0;i<12;++i)if(t.equalsIgnoreCase(modes[i]))return convertTo0to1(float(i));}
  if(id==Route){const char*choices[]={"Left to Right","Parallel","Right to Left"};for(unsigned i=0;i<3;++i)if(t.equalsIgnoreCase(choices[i]))return convertTo0to1(float(i));}
  if(id==Spread){const char*choices[]={"Off","Left","Both","Right"};for(unsigned i=0;i<4;++i)if(t.equalsIgnoreCase(choices[i]))return convertTo0to1(float(i));}
  if(id==LeftResonatorType||id==RightResonatorType){const char*choices[]={"Hybrid","Clean","Clipped"};for(unsigned i=0;i<3;++i)if(t.equalsIgnoreCase(choices[i]))return convertTo0to1(float(i));}
  if(isBoolean()&&(t.equalsIgnoreCase("On")||t.equalsIgnoreCase("Off")))return t.equalsIgnoreCase("On")?1.f:0.f;
  return continuous(id)?std::clamp(t.getFloatValue()/100.f,0.f,1.f):convertTo0to1(t.getFloatValue());
 }
};
Processor::Processor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),engine(std::make_unique<lf_scheduled::Engine>()),transport(std::make_unique<ScheduledTransport>()){
 for(unsigned i=0;i<ParameterCount;++i){parameters[i]=new ParameterValue(*this,controls,Parameter(i));addParameter(parameters[i]);}
 startTimerHz(30);
}
void Processor::setCurrentProgram(int n){
 if(n<0||n>=128)return;Snapshot target,published;std::uint64_t token;
 // A newer explicit selection supersedes an earlier bounded-write retry.
 pendingProgramRequest.store(-1);
 ProgramGuard guard(programBusy,false);if(!guard){pendingProgramRequest.store(n);return;}
 if(!programs.read(n,target)){selectedProgram.store(n);++programSerial;++emptyProgramRequests;return;}
 if(!controls.tryChangeBounded([&](Snapshot&v){v=target;},published,token)){pendingProgramRequest.store(n);return;}
 selectedProgram.store(n);activeProgram.store(n);++programSerial;restartRamp();
}
bool Processor::saveProgram(int n,const juce::String&name){
 if(n<0||n>=128)return false;
 Snapshot captured;uint64_t selection;
 // Cancel at entry: a request queued while the capture guard is held is
 // newer than this save and must not be mistaken for an older deferred PC.
 const int previousPending=pendingProgramRequest.exchange(-1);
 {
  ProgramGuard guard(programBusy,true);
  captured=controls.readForState();selection=programSerial.load();
 }
 // Disk work remains on the caller, outside the program guard. A newer PC
 // arriving during this write keeps ownership of the current selection.
 if(!programs.save(n,name,captured)){
  ProgramGuard guard(programBusy,true);
  if(previousPending>=0&&programSerial.load()==selection){int empty=-1;pendingProgramRequest.compare_exchange_strong(empty,previousPending);}
  return false;
 }
 {
  ProgramGuard guard(programBusy,true);
  if(programSerial.load()==selection&&pendingProgramRequest.load()<0){selectedProgram.store(n);activeProgram.store(n);++programSerial;}
 }
 updateHostDisplay(ChangeDetails().withProgramChanged(true).withNonParameterStateChanged(true));return true;
}
void Processor::timerCallback(){
 if(++bankTimer>=30){bankTimer=0;programs.refresh();}
 Snapshot s;if(!controls.read(s))return;const auto programNotice=programSerial.load(),bankNotice=programs.revision();const bool programChanged=programNotice!=lastProgramNotice;if(programChanged||bankNotice!=lastBankNotice){lastProgramNotice=programNotice;lastBankNotice=bankNotice;updateHostDisplay(ChangeDetails().withProgramChanged(true).withNonParameterStateChanged(true));}
 const auto previous=lastNotified;lastNotified=s;
 // Coupled mode/MODIFY changes and state restores reach host controllers on
 // the message thread. No listener locks or host notifications in render.
 for(unsigned i=0;i<ParameterCount;++i)if(programChanged||get(s,Parameter(i))!=get(previous,Parameter(i)))parameters[i]->sendValueChangedMessageToListeners(parameters[i]->getValue());
}
bool Processor::isBusesLayoutSupported(const BusesLayout&layout)const{return(layout.getMainInputChannelSet()==juce::AudioChannelSet::stereo()||layout.getMainInputChannelSet()==juce::AudioChannelSet::mono())&&layout.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
void Processor::flushPanels()noexcept{
 // Every snapshot is delivered in order. In particular, Engine.apply may
 // perform two explicit foreground events for zero-MOD hemisphere history.
 // It must run only after all idle events of the prior audio block finish.
 while(panelCount){const auto p=panelQueue[panelRead];panelRead=(panelRead+1)%panelCapacity;--panelCount;engine->setTrailsConfiguration((p.frame[10]>>1)&1u);engine->apply(p);++panelsDelivered;}
}
void Processor::enqueuePanel(const lf_research::Panel&p)noexcept{
 if(panelCount==panelCapacity){++panelFallbacks;transport->drain();flushPanels();}
 panelQueue[panelWrite]=p;panelWrite=(panelWrite+1)%panelCapacity;++panelCount;++panelsQueued;
 panelMax=std::max(panelMax,panelCount);
}
lf_research::Panel Processor::effectivePanel(const Snapshot&s)noexcept{
 rampMotion.synchronize(s,hostBypassed,rampRestart.load(std::memory_order_relaxed));
 const auto modulated=rampMotion.effective(s);
 for(unsigned i=0;i<rampTargets.size();++i)rampDisplay[i].store(knobUnit(modulated,rampTargets[i]),std::memory_order_relaxed);
 rampDisplayMask.store(rampMotion.running?unsigned((s.flags&rampTargetsMask)>>1):0u,std::memory_order_release);
 auto panel=modulated.panel;const bool bypass=hostBypassed||(s.flags&1),allOff=(panel.frame[11]&5u)==0;
 if(bypass)panel.frame[11]=uint8_t(panel.frame[11]&~5u);
 if(bypass||allOff)panel.frame[11]|=16u; // tails contain wet only; dry is latency-aligned in the host.
 panel.frame[13]=get(s,Sync)>=.5f?1:0;
 return panel;
}
void Processor::publishSnapshot(const Snapshot&s,std::uint64_t token)noexcept{
 const auto panel=effectivePanel(s);
 if(!hasEnginePanel||std::memcmp(&panel,&lastEnginePanel,sizeof panel)){enqueuePanel(panel);lastEnginePanel=panel;hasEnginePanel=true;}
 current=s;revision=token;
}
void Processor::refresh()noexcept{
 Snapshot s;std::uint64_t token;
 if(controls.read(s,&token)){
  const auto panel=effectivePanel(s);
  if(token!=revision||!hasEnginePanel||std::memcmp(&panel,&lastEnginePanel,sizeof panel))publishSnapshot(s,token);
 }
 if(!engine->pending()){transport->drain();flushPanels();}
}
void Processor::resolveTempo()noexcept{
 double bpm=resolvedBPM.load();bool supplied=false;
 bool haveHostPhase=false;
 if(auto*head=getPlayHead())if(auto position=head->getPosition()){
  if(auto value=position->getBpm())if(tempoValid(*value)){bpm=*value;supplied=true;}
  if(position->getIsPlaying())if(auto ppq=position->getPpqPosition())if(std::isfinite(*ppq)){indicatorHostPPQ=*ppq;indicatorHostSeen=juce::Time::getMillisecondCounterHiRes();haveHostPhase=true;}
 }
 indicatorHostValid=haveHostPhase;
 if(!supplied&&juce::Time::getMillisecondCounterHiRes()-externalTempoSeen.load()<2000.)bpm=externalBPM.load();
 if(!tempoValid(bpm))bpm=120.;resolvedBPM=bpm;synchronizedPeriod=unsigned(std::clamp(std::round(31250.*60./bpm),100.,1048576.));
}
void Processor::prepareToPlay(double hostRate,int){
 FloatEnvironment environment;ready=false;fault=0;hostSampleRate=hostRate;processedFrames=0;midiTempo={};hasEnginePanel=false;hostBypassed=false;muteSmooth=outputMuted?0.f:1.f;resolveTempo();panelRead=panelWrite=panelCount=panelMax=0;panelsQueued=panelsDelivered=panelFallbacks=0;
 midiRead=midiWrite=midiCount=0;midiResetRequested=false;
 current=controls.readForState();revision=~std::uint64_t(0);rampMotion={};rampDisplayMask=0;
 if(!engine->reset()){fault=-2001;return;}transport->resetStream(true);refresh();
 if(!transport->prepare(hostRate,31250.,native,service,this)){fault=-2002;return;}
 const auto latency=int(std::ceil(transport->nominalLatencySamples()));if(latency>=int(dry[0].size())){fault=-2003;return;}setLatencySamples(latency);
 dry={};trimmedDry={};dryAt=0;dryMixSmooth=dryTarget(current);nativeDrySmooth=0;dryMixAlpha=1.f-std::pow(.997f,float(31250./hostRate));inputSmooth=std::pow(10.f,current.inputDB/20.f);outputSmooth=0;bypassSmooth=(current.flags&1)?1.f:0.f;ready=true;
}
void Processor::reset(){
 FloatEnvironment environment;if(!ready)return;
 midiRead=midiWrite=midiCount=0;midiResetRequested=false;
 panelRead=panelWrite=panelCount=panelMax=0;panelsQueued=panelsDelivered=panelFallbacks=0;
 hasEnginePanel=false;rampMotion={};rampDisplayMask=0;
 if(!engine->reset()){fault=-2001;ready=false;return;}
 revision=~std::uint64_t(0);transport->resetStream(true);refresh();dry={};trimmedDry={};dryAt=0;dryMixSmooth=dryTarget(current);nativeDrySmooth=0;fault=0;
 inputSmooth=std::pow(10.f,current.inputDB/20.f);outputSmooth=0;bypassSmooth=(current.flags&1)?1.f:0.f;
}
void Processor::native(const std::int32_t*in,std::int32_t*out,void*context){
 auto&p=*static_cast<Processor*>(context);p.refresh();p.flushPanels();if(get(p.current,Sync)>=.5f)p.engine->setSynchronizedPeriod(p.synchronizedPeriod);auto code=p.engine->process32(in,out);
 // Perform the first idle guard in this host callback. Remaining events are
 // retained and spread by the transport; a failed preview is never released.
 if(!code)code=p.engine->serviceIdle(1);
 if(code){p.fault=code;std::memset(out,0,256);}
 p.rampMotion.advance(p.current,32./31250.);
}
bool Processor::service(unsigned budget,std::int32_t*out,void*context){
 auto&p=*static_cast<Processor*>(context);const int code=p.engine->serviceIdle(budget);
 if(code){p.fault=code;std::memset(out,0,256);}
 if(p.engine->pending())return false;
 p.flushPanels();return true;
}
void Processor::settleForTest()noexcept{FloatEnvironment environment;transport->drain();flushPanels();}
bool Processor::commitMidi(MidiControl e,bool countAsMidi)noexcept{
 if(e.cc!=128)return commitMidiUnchecked(e,countAsMidi);
 ProgramGuard guard(programBusy,false);if(!guard){++midiContentions;return false;}
 return commitMidiUnchecked(e,countAsMidi);
}
void Processor::applyPendingProgram()noexcept{
 if(pendingProgramRequest.load()<0)return;
 ProgramGuard guard(programBusy,false);if(!guard)return;
 const int program=pendingProgramRequest.exchange(-1);
 if(program>=0&&!commitMidiUnchecked({128,uint8_t(program)},false)){
  int empty=-1;pendingProgramRequest.compare_exchange_strong(empty,program);
 }
}
bool Processor::commitMidiUnchecked(MidiControl e,bool countAsMidi)noexcept{
 if(e.cc==129){++clockMessages;return true;}
 Snapshot s,target;std::uint64_t token;const bool pc=e.cc==128;
 if(pc&&!programs.read(e.value,target)){selectedProgram.store(e.value);++programSerial;++emptyProgramRequests;if(countAsMidi)++midiAccepted;return true;}
 if(!controls.tryChangeBounded([&](Snapshot&v){if(pc)v=target;else applyResearchMidi(v,e);},s,token)){++midiContentions;return false;}
 if(countAsMidi)++midiAccepted;if(pc){selectedProgram.store(e.value);activeProgram.store(e.value);++programSerial;restartRamp();}
 if(ready){
  publishSnapshot(s,token);
  if(!engine->pending()){transport->drain();flushPanels();}
 }
 return true;
}
void Processor::deferMidi(MidiControl e)noexcept{
 if(midiCount==midiCapacity){++midiDropped;return;}
 deferredMidi[midiWrite]=e;midiWrite=(midiWrite+1)%midiCapacity;++midiCount;++midiDeferred;
}
void Processor::drainMidi(unsigned&budget)noexcept{
 while(midiCount&&budget){--budget;if(!commitMidi(deferredMidi[midiRead]))break;midiRead=(midiRead+1)%midiCapacity;--midiCount;}
}
void Processor::processMidi(juce::AudioBuffer<float>&b,juce::MidiBuffer&m,bool bypassed){
 FloatEnvironment environment;hostBypassed=bypassed;resolveTempo();
 if(midiResetRequested.exchange(false)){midiRead=midiWrite=midiCount=0;}
 applyPendingProgram();
 unsigned budget=midiEventBudget;drainMidi(budget);unsigned cursor=0,inspected=0,inputEvents=0;
 const unsigned frames=unsigned(b.getNumSamples());
 for(const auto metadata:m){
  if(inspected++==midiInspectBudget){++midiInspectionTruncations;break;}
  MidiControl event;
  if(metadata.numBytes==1&&metadata.data[0]==0xfa)observeIndicatorStart();
  if(!parseResearchMidi(metadata.data,metadata.numBytes,event)){++midiIgnored;continue;}
  if(inputEvents++>=midiEventBudget){++midiDropped;continue;}
  const unsigned position=std::max(cursor,unsigned(std::clamp(metadata.samplePosition,0,int(frames))));
  render(b,bypassed,cursor,position-cursor);cursor=position;
  if(event.cc==129){observeIndicatorClock(juce::Time::getMillisecondCounterHiRes()+1000.*position/hostSampleRate,false);const double bpm=midiTempo.tick(double(processedFrames+position),hostSampleRate);if(bpm>0)setExternalTempo(bpm,false);}
  if(midiCount||!budget)deferMidi(event);else{--budget;if(!commitMidi(event))deferMidi(event);}
 }
 m.clear();render(b,bypassed,cursor,frames-cursor);processedFrames+=frames;
}
void Processor::processBlock(juce::AudioBuffer<float>&b,juce::MidiBuffer&m){if(getTotalNumInputChannels()==1&&b.getNumChannels()==2)b.copyFrom(1,0,b,0,0,b.getNumSamples());processMidi(b,m,false);}
void Processor::processBlockBypassed(juce::AudioBuffer<float>&b,juce::MidiBuffer&m){if(getTotalNumInputChannels()==1&&b.getNumChannels()==2)b.copyFrom(1,0,b,0,0,b.getNumSamples());processMidi(b,m,true);}
void Processor::render(juce::AudioBuffer<float>&b,bool hostBypassed,unsigned start,unsigned frames){
 if(!ready||b.getNumChannels()!=2||fault.load()){b.clear();return;}
 refresh();const float inGain=std::pow(10.f,current.inputDB/20.f),outGain=std::pow(10.f,current.outputDB/20.f),bypassTarget=(hostBypassed||(current.flags&1)||(current.panel.frame[11]&5u)==0)?1.f:0.f;const bool trails=get(current,Trails)>=.5f;const float directDryTarget=dryTarget(current),bypassDry=(hostBypassed||(current.flags&1)||get(current,KillDry)<.5f)?1.f:0.f;
 auto*l=b.getWritePointer(0)+start;auto*r=b.getWritePointer(1)+start;
 for(unsigned offset=0;offset<frames;){const unsigned n=std::min(256u,frames-offset);
  for(unsigned j=0;j<n;++j){inputSmooth=approach(inputSmooth,inGain);scratchIn[0][j]=l[offset+j]*inputSmooth;scratchIn[1][j]=r[offset+j]*inputSmooth;}
  transport->process(scratchIn[0].data(),scratchIn[1].data(),scratchOut[0].data(),scratchOut[1].data(),n);
  const float nativeDryGate=std::clamp(engine->state().audio.shared.glue.output_controls.effect_gate,0.f,1.f);
  for(unsigned j=0;j<n;++j){const unsigned at=(dryAt+dry[0].size()-unsigned(getLatencySamples()))&(dry[0].size()-1);
   const float a=l[offset+j],c=r[offset+j],dl=dry[0][at],dr=dry[1][at],tdl=trimmedDry[0][at],tdr=trimmedDry[1][at];trimmedDry[0][dryAt]=std::isfinite(scratchIn[0][j])?scratchIn[0][j]:0.f;trimmedDry[1][dryAt]=std::isfinite(scratchIn[1][j])?scratchIn[1][j]:0.f;dry[0][dryAt]=std::isfinite(a)?a:0.f;dry[1][dryAt]=std::isfinite(c)?c:0.f;dryAt=(dryAt+1)&(dry[0].size()-1);
   outputSmooth=approach(outputSmooth,outGain);bypassSmooth=approach(bypassSmooth,bypassTarget);
   const float wetBypass=trails?1.f:(1.f-bypassSmooth);
   // The native digital dry branch is conditional on Glue/Modify. Preserve
   // that voiced bus and provide the missing clean through-path separately.
   dryMixSmooth+=(directDryTarget-dryMixSmooth)*dryMixAlpha;
   nativeDrySmooth=approach(nativeDrySmooth,nativeDryGate);
   const float cleanGain=dryMixSmooth*(1.f-nativeDrySmooth)*outputSmooth*(1.f-bypassSmooth);
   float left=scratchOut[0][j]*outputSmooth*wetBypass+dl*bypassSmooth*bypassDry+tdl*cleanGain,right=scratchOut[1][j]*outputSmooth*wetBypass+dr*bypassSmooth*bypassDry+tdr*cleanGain;
   muteSmooth=approach(muteSmooth,outputMuted?0.f:1.f);l[offset+j]=left*muteSmooth;r[offset+j]=right*muteSmooth;
  }offset+=n;
 }
 if(fault.load())b.clear();
}
juce::AudioProcessorEditor*Processor::createEditor(){return new KnobEditor(*this);}
bool Processor::restoreSnapshot(const Snapshot&s)noexcept{
 if(!valid(s))return false;pendingProgramRequest.store(-1);ProgramGuard guard(programBusy,true);
 if(!controls.restore(s))return false;midiResetRequested=true;restartRamp();return true;
}
void Processor::getStateInformation(juce::MemoryBlock&out){
 Snapshot s;int selected,active;{ProgramGuard guard(programBusy,true);s=controls.readForState();selected=selectedProgram.load();active=activeProgram.load();}
 auto wire=programState(s,selected,active);out.replaceAll(wire.data(),wire.size());
}
void Processor::setStateInformation(const void*data,int size){
 Snapshot s;int selected=0,active=-1;
 if(size<0||!readProgramState(data,size_t(size),s,selected,active)){++stateRejects;return;}
 pendingProgramRequest.store(-1);ProgramGuard guard(programBusy,true);
 if(!controls.restore(s)){++stateRejects;return;}
 selectedProgram.store(selected);activeProgram.store(active);++programSerial;midiResetRequested=true;restartRamp();
}
}
juce::AudioProcessor*JUCE_CALLTYPE createPluginFilter(){return new lf_plugin::Processor();}
