#include "probe_signal.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <cstdio>
int main(int argc,char**argv){juce::ScopedJuceInitialiser_GUI init;if(argc!=4)return 2;
 const juce::String formatName(argv[1]),path(argv[2]);const juce::File output(argv[3]);output.createDirectory();
 std::unique_ptr<juce::AudioPluginFormat>format;CFBundleRef bundle=nullptr;
 if(formatName=="AU"){
  auto url=CFURLCreateFromFileSystemRepresentation(nullptr,reinterpret_cast<const UInt8*>(argv[2]),std::strlen(argv[2]),true);bundle=CFBundleCreate(nullptr,url);CFRelease(url);
  if(!bundle||!CFBundleLoadExecutable(bundle)){std::puts("{\"passed\":false,\"stage\":\"load_local_AU_bundle\"}");return 3;}
  const auto entries=static_cast<CFArrayRef>(CFBundleGetValueForInfoDictionaryKey(bundle,CFSTR("AudioComponents")));
  if(!entries||CFGetTypeID(entries)!=CFArrayGetTypeID()||CFArrayGetCount(entries)!=1)return 4;
  const auto item=static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(entries,0));
  auto text=[&](CFStringRef key){return static_cast<CFStringRef>(CFDictionaryGetValue(item,key));};
  auto code=[&](CFStringRef key){char value[8]{};auto t=text(key);if(!t||CFStringGetLength(t)!=4||!CFStringGetCString(t,value,8,kCFStringEncodingUTF8))return UInt32(0);return(UInt32(static_cast<unsigned char>(value[0]))<<24)|(UInt32(static_cast<unsigned char>(value[1]))<<16)|(UInt32(static_cast<unsigned char>(value[2]))<<8)|UInt32(static_cast<unsigned char>(value[3]));};
  const auto factoryName=text(CFSTR("factoryFunction"));if(!factoryName)return 4;
  const auto factory=reinterpret_cast<AudioComponentFactoryFunction>(CFBundleGetFunctionPointerForName(bundle,factoryName));
  AudioComponentDescription d{code(CFSTR("type")),code(CFSTR("subtype")),code(CFSTR("manufacturer")),kAudioComponentFlag_SandboxSafe,0};
  SInt32 version=0;const auto v=static_cast<CFNumberRef>(CFDictionaryGetValue(item,CFSTR("version")));if(!v||!CFNumberGetValue(v,kCFNumberSInt32Type,&version))return 4;
  if(!factory||!d.componentType||!d.componentSubType||!d.componentManufacturer||!AudioComponentRegister(&d,text(CFSTR("name")),UInt32(version),factory))return 4;
    format=std::make_unique<juce::AudioUnitPluginFormat>();
 }else if(formatName=="VST3")format=std::make_unique<juce::VST3PluginFormat>();else return 2;
 juce::OwnedArray<juce::PluginDescription>descriptions;format->findAllTypesForFile(descriptions,path);
 if(descriptions.size()!=1){std::printf("{\"passed\":false,\"stage\":\"actual_format_scan\",\"descriptions\":%d}\n",descriptions.size());return 5;}
 bool pass=true;juce::Array<juce::var>results;
 for(double rate:{44100.,48000.,96000.}){
  juce::String error;auto p=format->createInstanceFromDescription(*descriptions[0],rate,2048,error);
  if(!p){std::printf("{\"passed\":false,\"stage\":\"actual_format_instance\",\"error\":\"%s\"}\n",error.toRawUTF8());return 6;}
  p->prepareToPlay(rate,2048);const bool configured=probe::configure(*p);p->releaseResources();p->prepareToPlay(rate,2048);auto quiet=probe::render(*p,16384);const bool deadbandQuiet=probe::finiteZero(quiet);probe::write(quiet,output.getChildFile(juce::String(int(rate))+".deadband.f32"));
  juce::MemoryBlock saved;p->getStateInformation(saved);output.getChildFile(juce::String(int(rate))+".state").replaceWithData(saved.getData(),saved.getSize());
  const bool amounts=probe::audible(*p);p->releaseResources();p->prepareToPlay(rate,2048);auto audio=probe::render(*p);const bool written=probe::write(audio,output.getChildFile(juce::String(int(rate))+".f32"));const bool audioGood=probe::finiteNonzero(audio)&&written;
  const bool edited=probe::set(*p,"Left Modify",103.f/255.f);probe::flush(*p);const bool sibling=std::fabs(probe::get(*p,"Left Mode")-6.f/11.f)<1e-5;
  auto restored=format->createInstanceFromDescription(*descriptions[0],rate,2048,error);bool recalled=false;
  if(restored){restored->setStateInformation(saved.getData(),int(saved.getSize()));restored->prepareToPlay(rate,2048);probe::flush(*restored);recalled=std::fabs(probe::get(*restored,"Left Mode")-7.f/11.f)<1e-5&&std::fabs(probe::get(*restored,"Right Mode")-3.f/11.f)<1e-5&&std::fabs(probe::get(*restored,"Left Modify")-125.f/255.f)<1e-5;restored->releaseResources();}
  auto row=new juce::DynamicObject();row->setProperty("host_rate",rate);row->setProperty("configured",configured);row->setProperty("zero_amount_deadband_silence",deadbandQuiet);row->setProperty("nonzero_amount_phase",amounts);row->setProperty("finite_nonzero_audio",audioGood);row->setProperty("parameter_count",p->getParameters().size());row->setProperty("latency_samples",p->getLatencySamples());row->setProperty("tail_seconds",std::isinf(p->getTailLengthSeconds())?juce::var("infinity"):juce::var(p->getTailLengthSeconds()));row->setProperty("state_bytes",int(saved.getSize()));row->setProperty("modify_sibling_controller_updated",edited&&sibling);row->setProperty("mode_deadband_state_recalled",recalled);results.add(row);
  pass&=configured&&deadbandQuiet&&amounts&&audioGood&&edited&&sibling&&recalled;p->releaseResources();
 }
 auto report=new juce::DynamicObject();report->setProperty("passed",pass);report->setProperty("format",formatName);report->setProperty("plugin_name",descriptions[0]->name);report->setProperty("version",descriptions[0]->version);report->setProperty("unique_id",descriptions[0]->uniqueId);report->setProperty("registered_globally_on_disk",false);report->setProperty("device_access",false);report->setProperty("results",results);
 auto json=juce::JSON::toString(juce::var(report));output.getChildFile("report.json").replaceWithText(json);std::puts(json.toRawUTF8());
 // The component registration lives only for this probe process. Keep its
 // factory bundle loaded until process exit, after all AU instances die.
 (void)bundle;return pass?0:1;
}
