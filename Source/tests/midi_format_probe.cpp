#include "probe_signal.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <cstdio>
#include <cstring>

int main(int argc,char**argv){
 juce::ScopedJuceInitialiser_GUI init;if(argc!=4)return 2;
 const juce::String formatName(argv[1]),path(argv[2]);const juce::File output(argv[3]);
 if(output.exists()||!output.createDirectory())return 8;
 std::unique_ptr<juce::AudioPluginFormat>format;CFBundleRef bundle=nullptr;
 if(formatName=="AU"){
  auto url=CFURLCreateFromFileSystemRepresentation(nullptr,reinterpret_cast<const UInt8*>(argv[2]),std::strlen(argv[2]),true);bundle=CFBundleCreate(nullptr,url);CFRelease(url);
  if(!bundle||!CFBundleLoadExecutable(bundle))return 3;
  const auto entries=static_cast<CFArrayRef>(CFBundleGetValueForInfoDictionaryKey(bundle,CFSTR("AudioComponents")));
  if(!entries||CFGetTypeID(entries)!=CFArrayGetTypeID()||CFArrayGetCount(entries)!=1)return 4;
  const auto item=static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(entries,0));
  auto text=[&](CFStringRef key){return static_cast<CFStringRef>(CFDictionaryGetValue(item,key));};
  auto code=[&](CFStringRef key){char value[8]{};auto t=text(key);if(!t||CFStringGetLength(t)!=4||!CFStringGetCString(t,value,8,kCFStringEncodingUTF8))return UInt32(0);return(UInt32(static_cast<unsigned char>(value[0]))<<24)|(UInt32(static_cast<unsigned char>(value[1]))<<16)|(UInt32(static_cast<unsigned char>(value[2]))<<8)|UInt32(static_cast<unsigned char>(value[3]));};
  auto factoryName=text(CFSTR("factoryFunction"));if(!factoryName)return 4;
  auto factory=reinterpret_cast<AudioComponentFactoryFunction>(CFBundleGetFunctionPointerForName(bundle,factoryName));
  AudioComponentDescription d{code(CFSTR("type")),code(CFSTR("subtype")),code(CFSTR("manufacturer")),kAudioComponentFlag_SandboxSafe,0};
  SInt32 version=0;auto v=static_cast<CFNumberRef>(CFDictionaryGetValue(item,CFSTR("version")));if(!v||!CFNumberGetValue(v,kCFNumberSInt32Type,&version))return 4;
  if(!factory||!AudioComponentRegister(&d,text(CFSTR("name")),UInt32(version),factory))return 4;
  format=std::make_unique<juce::AudioUnitPluginFormat>();
 }else if(formatName=="VST3")format=std::make_unique<juce::VST3PluginFormat>();else return 2;
 juce::OwnedArray<juce::PluginDescription>descriptions;format->findAllTypesForFile(descriptions,path);
 if(descriptions.size()!=1)return 5;

 bool pass=true;juce::Array<juce::var>rows;
 const auto parameterCounts=[](juce::AudioProcessor&p){unsigned dsp=0,bridge=0;for(auto*q:p.getParameters()){if(q->getName(128).startsWith("MIDI CC "))++bridge;else ++dsp;}return std::pair<unsigned,unsigned>{dsp,bridge};};
 const auto configure=[](juce::AudioProcessor&p){return probe::set(p,"Left Mode",9.f/11)&&probe::set(p,"Right Mode",9.f/11)&&probe::set(p,"Left Modify",200.f/255)&&probe::set(p,"Right Modify",200.f/255)&&probe::set(p,"Route",.5f)&&probe::set(p,"Mix",1.f)&&probe::set(p,"Glue",0.f)&&probe::set(p,"Right Resonator Type",1.f);};
 const auto equal=[](const juce::AudioBuffer<float>&a,const juce::AudioBuffer<float>&b){if(a.getNumSamples()!=b.getNumSamples())return false;for(int c=0;c<2;++c)if(std::memcmp(a.getReadPointer(c),b.getReadPointer(c),a.getNumSamples()*sizeof(float)))return false;return true;};
 const auto cc=[](juce::MidiBuffer&m,int sample,unsigned number,unsigned value,unsigned channel=3){const std::uint8_t data[]={std::uint8_t(0xb0+channel-1),std::uint8_t(number),std::uint8_t(value)};m.addEvent(data,3,sample);};
 for(unsigned modify:{96u,104u,112u})for(unsigned alt:{0u,41u,42u,82u,83u,127u}){
  juce::String error;auto p=format->createInstanceFromDescription(*descriptions[0],48000,2048,error),ref=format->createInstanceFromDescription(*descriptions[0],48000,2048,error);if(!p||!ref){std::fprintf(stderr,"load: %s\n",error.toRawUTF8());return 6;}
  const bool configured=configure(*p)&&configure(*ref);p->prepareToPlay(48000,2048);ref->prepareToPlay(48000,2048);
  auto warmA=probe::render(*p,65536),warmB=probe::render(*ref,65536);bool exact=equal(warmA,warmB);
  juce::AudioBuffer<float>a(2,2048),b(2,2048);for(int c=0;c<2;++c)for(int i=0;i<2048;++i){const float x=float(.13*std::sin(i*.077+c*.21));a.setSample(c,i,x);b.setSample(c,i,x);}
  juce::MidiBuffer midi;cc(midi,1,19,7,2);cc(midi,3,33,0);const std::uint8_t pc[]={0xc2,7};midi.addEvent(pc,2,5);cc(midi,63,19,modify);cc(midi,127,26,alt);p->processBlock(a,midi);
  const auto part=[&](int at,int count){float*ptr[]={b.getWritePointer(0,at),b.getWritePointer(1,at)};juce::AudioBuffer<float>view(ptr,2,count);juce::MidiBuffer empty;ref->processBlock(view,empty);};
  part(0,63);bool manual=probe::set(*ref,"Right Modify",float(modify*2)/255);part(63,64);manual&=probe::set(*ref,"Right Alt",float(alt*2)/255);part(127,2048-127);exact&=equal(a,b);
  auto followA=probe::render(*p,65536),followB=probe::render(*ref,65536);exact&=equal(followA,followB);probe::pump();
  const bool readback=std::fabs(probe::get(*p,"Right Modify")-float(modify*2)/255)<1e-5&&std::fabs(probe::get(*p,"Right Alt")-float(alt*2)/255)<1e-5&&std::fabs(probe::get(*p,"Right Mode")-9.f/11)<1e-5&&probe::get(*p,"Right Resonator Type")==1.f;
  juce::MemoryBlock state;p->getStateInformation(state);const auto stem=juce::String(modify)+"_"+juce::String(alt);const bool stateWritten=output.getChildFile(stem+".state").replaceWithData(state.getData(),state.getSize());
  auto restored=format->createInstanceFromDescription(*descriptions[0],48000,2048,error);if(!restored)return 6;restored->setStateInformation(state.getData(),int(state.getSize()));restored->prepareToPlay(48000,2048);p->releaseResources();p->prepareToPlay(48000,2048);probe::render(*p,65536);probe::render(*restored,65536);
  auto x=probe::render(*p,65536),y=probe::render(*restored,65536);probe::pump();const bool recalled=equal(x,y)&&std::fabs(probe::get(*restored,"Right Modify")-float(modify*2)/255)<1e-5&&std::fabs(probe::get(*restored,"Right Alt")-float(alt*2)/255)<1e-5;
  const bool midiExposed=p->acceptsMidi()&&!p->producesMidi();const bool finite=probe::finiteNonzero(a)&&probe::finiteNonzero(followA)&&probe::finiteNonzero(x);const bool written=probe::write(followA,output.getChildFile(stem+".f32"));
  auto row=new juce::DynamicObject();row->setProperty("CC19",int(modify));row->setProperty("CC26",int(alt));row->setProperty("configured",configured&&manual);row->setProperty("MIDI_input_only_exposed",midiExposed);row->setProperty("sample_timed_MIDI_vs_manual_PCM_exact",exact);row->setProperty("parameter_readback",readback);row->setProperty("state_and_PCM_recalled",recalled);row->setProperty("finite_nonzero",finite);row->setProperty("host_wrapped_state_bytes",int(state.getSize()));const auto counts=parameterCounts(*p);row->setProperty("total_host_parameter_count",p->getParameters().size());row->setProperty("DSP_parameter_count",int(counts.first));row->setProperty("JUCE_VST3_MIDI_bridge_parameter_count",int(counts.second));rows.add(row);
  pass&=configured&&manual&&midiExposed&&exact&&readback&&recalled&&finite&&written&&stateWritten&&counts.first==26&&counts.second==(formatName=="VST3"?2080u:0u);
  p->releaseResources();ref->releaseResources();restored->releaseResources();
 }
 auto report=new juce::DynamicObject();report->setProperty("passed",pass);report->setProperty("format",formatName);report->setProperty("version",descriptions[0]->version);report->setProperty("results",rows);report->setProperty("actual_format_factory",true);report->setProperty("warmup_frames",65536);report->setProperty("MIDI_channel",3);report->setProperty("event_offsets",juce::var(juce::Array<juce::var>{63,127}));report->setProperty("unsupported_CC33_PC_and_channel2_ignored_in_software_only",true);report->setProperty("DAW_or_hardware_or_listening_acceptance",false);report->setProperty("device_access",false);report->setProperty("registered_globally_on_disk",false);const auto json=juce::JSON::toString(juce::var(report));output.getChildFile("report.json").replaceWithText(json);std::puts(json.toRawUTF8());(void)bundle;return pass?0:1;
}
