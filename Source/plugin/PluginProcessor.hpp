#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Controls.hpp"
#include "PluginTransportScheduled.hpp"
#include "ScheduledEngine.hpp"
#include "ResearchMidi.hpp"
#include "ProgramBank.hpp"
#include "TempoSync.hpp"
#include "SyncIndicator.hpp"
#include "RampControl.hpp"
#include <memory>
#include <limits>
namespace lf_plugin {
class Processor final:public juce::AudioProcessor,private juce::Timer {
 // Only program metadata is serialized here. Audio makes one try and defers
 // on contention; it never waits for a state save or a UI program change.
 struct ProgramGuard {
  std::atomic_flag&busy;bool owns;
  ProgramGuard(std::atomic_flag&flag,bool mayWait):busy(flag),owns(!busy.test_and_set(std::memory_order_acquire)){
   while(mayWait&&!owns){juce::Thread::yield();owns=!busy.test_and_set(std::memory_order_acquire);}
  }
  ~ProgramGuard(){if(owns)busy.clear(std::memory_order_release);}
  explicit operator bool()const noexcept{return owns;}
  ProgramGuard(const ProgramGuard&)=delete;
  ProgramGuard&operator=(const ProgramGuard&)=delete;
 };
 std::atomic_flag programBusy=ATOMIC_FLAG_INIT;
public:
 Processor();
 ~Processor()override{stopTimer();}
 const juce::String getName()const override{return "Hide&Seek V2";}
 void prepareToPlay(double,int)override;
 void releaseResources()override{ready=false;rampDisplayMask.store(0,std::memory_order_release);}
 void reset()override;
 bool isBusesLayoutSupported(const BusesLayout&)const override;
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
 void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
 bool acceptsMidi()const override{return true;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return std::numeric_limits<double>::infinity();}
 bool hasEditor()const override{return true;}
 juce::AudioProcessorEditor* createEditor()override;
 int getNumPrograms()override{return 128;}
 int getCurrentProgram()override{return selectedProgram.load();}
 void setCurrentProgram(int n)override;
 const juce::String getProgramName(int n)override{auto name=programs.name(n);return name.isEmpty()?"Empty":name;}
 void changeProgramName(int n,const juce::String&name)override{Snapshot s;if(programs.read(n,s))programs.save(n,name,s);}
 bool saveProgram(int n,const juce::String&name);
 bool hasProgram(int n)const noexcept{return programs.has(n);}
 uint64_t programRevision()const noexcept{return programs.revision();}
 uint64_t programSelectionRevision()const noexcept{return programSerial.load();}
 int selectedProgramNumber()const noexcept{return selectedProgram.load();}
 juce::String programError()const{return programs.lastError();}
 bool isProgramEdited()const noexcept{Snapshot saved,current;if(!programs.read(activeProgram.load(),saved)||!controls.read(current))return false;return std::memcmp(&saved,&current,sizeof current)!=0;}
 juce::RangedAudioParameter&parameter(Parameter n)noexcept{return *static_cast<juce::RangedAudioParameter*>(parameters[unsigned(n)]);}
 const juce::File&programDirectory()const noexcept{return programs.directory();}
 void getStateInformation(juce::MemoryBlock&)override;
 void setStateInformation(const void*,int)override;
 juce::AudioProcessorParameter*getBypassParameter()const override{return parameters[Bypass];}
 // Offline diagnostics; these access no devices and are not product controls.
 Snapshot snapshot()const noexcept{return controls.readForState();}
 bool restoreSnapshot(const Snapshot&s)noexcept;
 void setExternalTempo(double bpm,bool timestamped=true)noexcept{if(tempoValid(bpm)){const auto now=juce::Time::getMillisecondCounterHiRes();if(!timestamped&&now-externalPreciseSeen.load()<2000.)return;if(timestamped)externalPreciseSeen=now;externalBPM.store(bpm);externalTempoSeen.store(now);}}
 double synchronizedBPM()const noexcept{return resolvedBPM.load();}
 void restartRamp()noexcept{rampRestart.fetch_add(1,std::memory_order_relaxed);}
 float displayedKnobUnit(Parameter id)const noexcept{
  const int target=rampTargetIndex(id);Snapshot s;
  if(target>=0&&controls.read(s)&&get(s,RampEnabled)>=.5f&&(s.flags&(1u<<(unsigned(target)+1)))&&(rampDisplayMask.load(std::memory_order_acquire)&(1u<<unsigned(target))))return rampDisplay[unsigned(target)].load(std::memory_order_relaxed);
  return parameters[unsigned(id)]->getValue();
 }
 bool rampIsRunning()const noexcept{return rampDisplayMask.load(std::memory_order_acquire)!=0;}
 // Indicator timing only. These caches never feed the audio algorithm.
 void observeIndicatorStart()noexcept{indicatorTicks=0;indicatorBeatMS=juce::Time::getMillisecondCounterHiRes();}
 void observeIndicatorClock(double milliseconds,bool precise)noexcept{
  const double now=juce::Time::getMillisecondCounterHiRes();if(!precise&&now-indicatorPreciseMS.load()<2000.)return;if(precise)indicatorPreciseMS=now;
  const auto tick=indicatorTicks.fetch_add(1);if(tick%24==0)indicatorBeatMS=milliseconds;
 }
 uint64_t indicatorObservedBeats()const noexcept{return(indicatorTicks.load()+23)/24;}
 bool syncIndicatorLit(double now=juce::Time::getMillisecondCounterHiRes())const noexcept{
  const double bpm=resolvedBPM.load(),seen=indicatorHostSeen.load();
  if(indicatorHostValid.load()&&now-seen<1000.)return beatLampAtPhase(indicatorHostPPQ.load()+std::max(0.,now-seen)*bpm/60000.,bpm);
  return beatLampAtTime(now,indicatorBeatMS.load(),bpm);
 }

 void setOutputMuted(bool value)noexcept{outputMuted.store(value);}
 bool isOutputMuted()const noexcept{return outputMuted.load();}
 int failure()const noexcept{return fault.load();}
 std::uint64_t rejectedStates()const noexcept{return stateRejects.load();}
 unsigned queuedPanelsForTest()const noexcept{return panelCount;}
 unsigned maximumQueuedPanelsForTest()const noexcept{return panelMax;}
 std::uint64_t panelQueueFallbacksForTest()const noexcept{return panelFallbacks;}
 std::uint64_t panelsQueuedForTest()const noexcept{return panelsQueued;}
 std::uint64_t panelsDeliveredForTest()const noexcept{return panelsDelivered;}
 const lf_scheduled::Engine&engineForTest()const noexcept{return *engine;}
 const ScheduledTransport&transportForTest()const noexcept{return *transport;}
 void settleForTest()noexcept;
 struct MidiStats{std::uint64_t accepted,ignored,deferred,dropped,contentions,inspectionTruncations;};
 uint64_t midiClockTicks()const noexcept{return clockMessages.load();}
 MidiStats midiStats()const noexcept{return{midiAccepted.load(),midiIgnored.load(),midiDeferred.load(),midiDropped.load(),midiContentions.load(),midiInspectionTruncations.load()};}
 unsigned pendingMidiEventsForTest()const noexcept{return midiCount;}
private:
 class ParameterValue;
 void render(juce::AudioBuffer<float>&,bool,unsigned offset,unsigned frames);
 void processMidi(juce::AudioBuffer<float>&,juce::MidiBuffer&,bool);
 bool commitMidi(MidiControl,bool countAsMidi=true)noexcept;
 bool commitMidiUnchecked(MidiControl,bool countAsMidi)noexcept;
 void applyPendingProgram()noexcept;
 void deferMidi(MidiControl)noexcept;
 void drainMidi(unsigned&budget)noexcept;
 static void native(const std::int32_t*,std::int32_t*,void*);
 static bool service(unsigned,std::int32_t*,void*);
 void refresh()noexcept;
 lf_research::Panel effectivePanel(const Snapshot&)noexcept;
 void publishSnapshot(const Snapshot&,std::uint64_t)noexcept;
 void resolveTempo()noexcept;
 void flushPanels()noexcept;
 void enqueuePanel(const lf_research::Panel&)noexcept;
 void timerCallback()override;
 Controls controls;ProgramBank programs;std::atomic<int>selectedProgram{0},activeProgram{-1},pendingProgramRequest{-1};std::atomic<uint64_t>programSerial{0},emptyProgramRequests{0};unsigned bankTimer=0;uint64_t lastProgramNotice=~uint64_t(0),lastBankNotice=~uint64_t(0);
 RampMotion rampMotion;std::atomic<uint64_t>rampRestart{0};
 std::array<std::atomic<float>,5>rampDisplay{};std::atomic<unsigned>rampDisplayMask{0};
 std::array<juce::AudioProcessorParameter*,ParameterCount>parameters{};
 std::unique_ptr<lf_scheduled::Engine>engine;
 std::unique_ptr<ScheduledTransport>transport;
 std::atomic<double>externalBPM{120.},externalTempoSeen{-1e9},externalPreciseSeen{-1e9},resolvedBPM{120.};
 std::atomic<uint64_t>indicatorTicks{0};std::atomic<double>indicatorBeatMS{juce::Time::getMillisecondCounterHiRes()},indicatorPreciseMS{-1e9},indicatorHostPPQ{0},indicatorHostSeen{-1e9};std::atomic<bool>indicatorHostValid{false};
 MidiTempoWindow midiTempo;double hostSampleRate=48000.;uint64_t processedFrames=0;unsigned synchronizedPeriod=15625;
 std::atomic<bool>outputMuted{false};float muteSmooth=1.f;bool hostBypassed=false;
 lf_research::Panel lastEnginePanel{};bool hasEnginePanel=false;
 Snapshot current{};std::uint64_t revision=~std::uint64_t(0);
 Snapshot lastNotified{};
 static constexpr unsigned panelCapacity=256;
 std::array<lf_research::Panel,panelCapacity>panelQueue{};
 unsigned panelRead=0,panelWrite=0,panelCount=0,panelMax=0;
 std::uint64_t panelsQueued=0,panelsDelivered=0,panelFallbacks=0;
 std::array<std::array<float,256>,2>scratchIn{},scratchOut{};
 std::array<std::array<float,8192>,2>dry{},trimmedDry{};unsigned dryAt=0;
 float inputSmooth=1,outputSmooth=0,bypassSmooth=0,dryMixSmooth=0,dryMixAlpha=.002f,nativeDrySmooth=0;
 bool ready=false;std::atomic<int>fault{0};std::atomic<std::uint64_t>stateRejects{0};
 static constexpr unsigned midiCapacity=256,midiEventBudget=64,midiInspectBudget=512;
 std::array<MidiControl,midiCapacity> deferredMidi{};unsigned midiRead=0,midiWrite=0,midiCount=0;
 std::atomic<std::uint64_t>clockMessages{0},midiAccepted{0},midiIgnored{0},midiDeferred{0},midiDropped{0},midiContentions{0};
 std::atomic<std::uint64_t>midiInspectionTruncations{0};std::atomic<bool>midiResetRequested{false};
};
}
