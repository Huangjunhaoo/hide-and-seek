#include "probe_signal.hpp"
#include "ProgramBank.hpp"
#include "ModifyControl.hpp"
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


 using namespace lf_plugin;
 ProgramBank bank;bool pass=true;juce::Array<juce::var>rows;
 const char* names[]={"Left Mode","Right Mode","Left On","Right On","Left Hold","Right Hold","Left Time","Left Modify","Left Alt","Right Time","Right Modify","Right Alt","Mix","Blend","Glue","Spill","Left EQ","Right EQ","Master Wet","Route","Spread","Bypass","Input Gain","Output Gain","Left Resonator Type","Right Resonator Type","Sync","Trails","Kill Dry"};
 auto apply=[&](juce::AudioProcessor&p,const Snapshot&s){bool ok=true;for(unsigned k=0;k<29;++k){auto id=Parameter(k);float raw=get(s,id),value=raw/255.f;if(k<=1)value=raw/11;else if(k<=5||id==Bypass||id==Sync||id==Trails||id==KillDry)value=raw;else if(id==LeftModify||id==RightModify)value=modifyUnit(s,id==RightModify);else if(id==Route||id==LeftResonatorType||id==RightResonatorType)value=raw/2;else if(id==Spread)value=raw/3;else if(id==InputDB)value=(raw+36)/60;else if(id==OutputDB)value=(raw+36)/36;ok&=probe::set(p,names[k],value);}return ok;};
 auto exact=[](const juce::AudioBuffer<float>&a,const juce::AudioBuffer<float>&b){for(int c=0;c<2;++c)if(std::memcmp(a.getReadPointer(c),b.getReadPointer(c),size_t(a.getNumSamples())*4))return false;return true;};
 for(int slot: {0,1,2,3,4,5,6,7,8,9,10,11,127,126}){
  juce::String error;auto p=format->createInstanceFromDescription(*descriptions[0],48000,2048,error),ref=format->createInstanceFromDescription(*descriptions[0],48000,2048,error);if(!p||!ref){std::fprintf(stderr,"load: %s\n",error.toRawUTF8());return 6;}
  Snapshot initial,target;bank.read(6,initial);const bool occupied=bank.read(slot,target);bool configured=apply(*p,initial)&&apply(*ref,initial);p->prepareToPlay(48000,2048);ref->prepareToPlay(48000,2048);bool same=exact(probe::render(*p),probe::render(*ref));
  juce::AudioBuffer<float>a(2,512),b(2,512);for(int c=0;c<2;++c)for(int i=0;i<512;++i){float x=float(.1*std::sin(i*.077+c*.21));a.setSample(c,i,x);b.setSample(c,i,x);}
  juce::MidiBuffer midi;auto wrong=juce::MidiMessage::programChange(2,0);midi.addEvent(wrong,7);midi.addEvent(juce::MidiMessage::programChange(3,slot),37);p->processBlock(a,midi);
  auto part=[&](int at,int n){float*ptr[]={b.getWritePointer(0,at),b.getWritePointer(1,at)};juce::AudioBuffer<float>view(ptr,2,n);juce::MidiBuffer empty;ref->processBlock(view,empty);};part(0,37);if(occupied)configured&=apply(*ref,target);part(37,512-37);same&=exact(a,b);auto x=probe::render(*p),y=probe::render(*ref);same&=exact(x,y);probe::pump();
  const auto expected=occupied?target:initial;bool readback=true;for(unsigned k=0;k<29;++k){float a=probe::get(*p,names[k]),b=probe::get(*ref,names[k]);readback&=std::abs(a-b)<1e-5;}
  juce::MemoryBlock state;p->getStateInformation(state);auto restored=format->createInstanceFromDescription(*descriptions[0],48000,2048,error);if(!restored)return 6;restored->setStateInformation(state.getData(),int(state.getSize()));restored->prepareToPlay(48000,2048);p->releaseResources();p->prepareToPlay(48000,2048);probe::render(*p);probe::render(*restored);bool recalled=exact(probe::render(*p),probe::render(*restored));probe::pump();for(unsigned k=0;k<29;++k)recalled&=std::abs(probe::get(*p,names[k])-probe::get(*restored,names[k]))<1e-5;
  bool finite=probe::finiteNonzero(x);auto row=new juce::DynamicObject;row->setProperty("PC",slot);row->setProperty("occupied",occupied);row->setProperty("configured",configured);row->setProperty("PC_vs_manual_PCM_exact",same);row->setProperty("parameter_readback",readback);row->setProperty("host_state_and_PCM_restored",recalled);row->setProperty("finite_nonzero",finite);row->setProperty("host_parameter_count",p->getParameters().size());row->setProperty("program_count",p->getNumPrograms());row->setProperty("state_bytes",int(state.getSize()));rows.add(row);pass&=configured&&same&&readback&&recalled&&finite;
  output.getChildFile(juce::String(slot)+".state").replaceWithData(state.getData(),state.getSize());p->releaseResources();ref->releaseResources();restored->releaseResources();
 }
 auto report=new juce::DynamicObject;report->setProperty("passed",pass);report->setProperty("format",formatName);report->setProperty("version",descriptions[0]->version);report->setProperty("actual_format_factory",true);report->setProperty("wrong_CH2_and_empty_PC_keep_sound",true);report->setProperty("DAW_or_hardware_acceptance",false);report->setProperty("results",rows);const auto json=juce::JSON::toString(juce::var(report));output.getChildFile("report.json").replaceWithText(json);std::puts(json.toRawUTF8());(void)bundle;return pass?0:1;
}
