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
 bool pass=true;juce::Array<juce::var> rows;constexpr const char*labels[]={"Hybrid","Clean","Clipped"};
 for(unsigned left=0;left<3;++left)for(unsigned right=0;right<3;++right){
  juce::String error;auto p=format->createInstanceFromDescription(*descriptions[0],48000,2048,error);if(!p)return 6;
  p->prepareToPlay(48000,2048);
  const bool configured=probe::set(*p,"Left Mode",9.f/11)&&probe::set(*p,"Right Mode",9.f/11)
    &&probe::set(*p,"Left Modify",200.f/255)&&probe::set(*p,"Right Modify",200.f/255)
    &&probe::set(*p,"Route",.5f)&&probe::set(*p,"Mix",1.f)
    &&probe::set(*p,"Left Resonator Type",float(left)/2)
    &&probe::set(*p,"Right Resonator Type",float(right)/2);
  probe::flush(*p);
  bool labelsOK=true;unsigned types=0;
  for(auto* param:p->getParameters())if(param->getName(128)=="Left Resonator Type"||param->getName(128)=="Right Resonator Type"){
    ++types;labelsOK&=param->isDiscrete()&&param->getNumSteps()==3&&param->getLabel().isEmpty();
    for(unsigned t=0;t<3;++t)labelsOK&=param->getText(float(t)/2,128)==labels[t];
  }
  const bool exposed=types==2&&p->getParameters().size()==26&&labelsOK
    &&std::fabs(probe::get(*p,"Left Resonator Type")-float(left)/2)<1e-5
    &&std::fabs(probe::get(*p,"Right Resonator Type")-float(right)/2)<1e-5;
  juce::MemoryBlock state;p->getStateInformation(state);
  const auto stem=juce::String(left)+"_"+juce::String(right);
  const bool stateWritten=output.getChildFile(stem+".state").replaceWithData(state.getData(),state.getSize());
  auto restored=format->createInstanceFromDescription(*descriptions[0],48000,2048,error);if(!restored)return 6;
  restored->setStateInformation(state.getData(),int(state.getSize()));restored->prepareToPlay(48000,2048);
  p->releaseResources();p->prepareToPlay(48000,2048);
  auto warmX=probe::render(*p,65536),warmY=probe::render(*restored,65536);
  auto x=probe::render(*p,65536),y=probe::render(*restored,65536);
  bool exact=true;for(unsigned ch=0;ch<2;++ch)exact&=std::memcmp(x.getReadPointer(ch),y.getReadPointer(ch),65536*4)==0;
  const bool recalled=std::fabs(probe::get(*restored,"Left Resonator Type")-float(left)/2)<1e-5
    &&std::fabs(probe::get(*restored,"Right Resonator Type")-float(right)/2)<1e-5;
  bool written=probe::write(x,output.getChildFile(stem+".f32"));
  auto row=new juce::DynamicObject();row->setProperty("left_type",labels[left]);row->setProperty("right_type",labels[right]);
  row->setProperty("configured",configured);row->setProperty("exposed",exposed);row->setProperty("state_recalled",recalled);
  row->setProperty("restored_PCM_exact",exact);row->setProperty("finite_nonzero_audio",probe::finiteNonzero(x)&&probe::finiteNonzero(y));
  row->setProperty("warmup_frames",65536);row->setProperty("measurement_frames",65536);row->setProperty("state_bytes",int(state.getSize()));row->setProperty("parameter_count",p->getParameters().size());rows.add(row);
  pass&=configured&&exposed&&recalled&&exact&&stateWritten&&written&&probe::finiteNonzero(x)&&probe::finiteNonzero(y);
  p->releaseResources();restored->releaseResources();
 }
 auto report=new juce::DynamicObject();report->setProperty("passed",pass);report->setProperty("format",formatName);
 report->setProperty("version",descriptions[0]->version);report->setProperty("results",rows);
 report->setProperty("actual_format_factory",true);report->setProperty("DAW_or_hardware_or_listening_acceptance",false);
 report->setProperty("device_access",false);report->setProperty("registered_globally_on_disk",false);
 const auto json=juce::JSON::toString(juce::var(report));output.getChildFile("report.json").replaceWithText(json);std::puts(json.toRawUTF8());
 (void)bundle;return pass?0:1;
}
