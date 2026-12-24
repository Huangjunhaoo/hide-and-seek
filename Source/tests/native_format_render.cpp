#include "probe_signal.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <cstdio>
#include <cstring>

int main(int argc,char**argv){
 juce::ScopedJuceInitialiser_GUI init;if(argc!=4)return 2;
 const juce::String formatName(argv[1]),path(argv[2]);const auto spec=juce::JSON::parse(juce::File(argv[3]));const juce::File output(spec["output"].toString());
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


 juce::String error;auto p=format->createInstanceFromDescription(*descriptions[0],48000,512,error);if(!p){std::fprintf(stderr,"load %s\n",error.toRawUTF8());return 6;}
 juce::MemoryBlock native;if(!juce::File(spec["native_state"].toString()).loadFileAsData(native)||native.getSize()!=56)return 10;
 juce::MemoryBlock wrapper;p->getStateInformation(wrapper);
 auto replaceNative=[&](juce::MemoryBlock&wire,const juce::MemoryBlock&data)->bool{
  if(formatName=="AU"){
   auto bytes=CFDataCreate(nullptr,static_cast<const UInt8*>(wire.getData()),CFIndex(wire.getSize()));auto plist=CFPropertyListCreateWithData(nullptr,bytes,kCFPropertyListMutableContainersAndLeaves,nullptr,nullptr);CFRelease(bytes);if(!plist||CFGetTypeID(plist)!=CFDictionaryGetTypeID())return false;
   auto dict=static_cast<CFMutableDictionaryRef>(const_cast<void*>(plist));auto payload=CFDataCreate(nullptr,static_cast<const UInt8*>(data.getData()),CFIndex(data.getSize()));CFDictionarySetValue(dict,CFSTR("jucePluginState"),payload);CFDictionaryRemoveValue(dict,CFSTR("data"));CFRelease(payload);auto encoded=CFPropertyListCreateData(nullptr,plist,kCFPropertyListBinaryFormat_v1_0,0,nullptr);CFRelease(plist);if(!encoded)return false;wire.replaceAll(CFDataGetBytePtr(encoded),size_t(CFDataGetLength(encoded)));CFRelease(encoded);return true;
  }
  auto xml=juce::AudioProcessor::getXmlFromBinary(wire.getData(),int(wire.getSize()));if(!xml)return false;auto component=xml->getChildByName("IComponent");if(!component)return false;component->deleteAllTextElements();component->addTextElement(data.toBase64Encoding());if(auto controller=xml->getChildByName("IEditController"))controller->deleteAllTextElements();juce::AudioProcessor::copyXmlToBinary(*xml,wire);return true;
 };
 if(!replaceNative(wrapper,native))return 11;p->setStateInformation(wrapper.getData(),int(wrapper.getSize()));probe::pump();
 auto nativeMatches=[&]()->bool{
  juce::MemoryBlock state,decoded;p->getStateInformation(state);
  if(formatName=="AU"){
   auto data=CFDataCreate(nullptr,static_cast<const UInt8*>(state.getData()),CFIndex(state.getSize()));auto plist=CFPropertyListCreateWithData(nullptr,data,kCFPropertyListImmutable,nullptr,nullptr);CFRelease(data);if(!plist)return false;auto raw=static_cast<CFDataRef>(CFDictionaryGetValue(static_cast<CFDictionaryRef>(plist),CFSTR("jucePluginState")));if(raw)decoded.replaceAll(CFDataGetBytePtr(raw),size_t(CFDataGetLength(raw)));CFRelease(plist);
  }else{auto xml=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));if(!xml||!xml->getChildByName("IComponent"))return false;decoded.fromBase64Encoding(xml->getChildByName("IComponent")->getAllSubText());}
  const auto*bytes=static_cast<const uint8_t*>(decoded.getData());if(decoded.getSize()>=80&&!std::memcmp(bytes,"LFR15B17",8))return !std::memcmp(bytes+20,native.getData(),56);return decoded.getSize()>=56&&!std::memcmp(bytes,native.getData(),56);
 };
 const bool exactBefore=nativeMatches();if(!exactBefore)return 12;
 juce::AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<juce::AudioFormatReader>reader(fm.createReaderFor(juce::File(spec["input"].toString())));if(!reader||reader->sampleRate!=48000)return 9;const int sourceFrames=int(reader->lengthInSamples),frames=sourceFrames+int(spec["tail_frames"]);juce::AudioBuffer<float>audio(2,frames);audio.clear();reader->read(&audio,0,sourceFrames,0,true,true);if(reader->numChannels==1)audio.copyFrom(1,0,audio,0,0,sourceFrames);p->prepareToPlay(48000,512);juce::MidiBuffer midi;
 for(int at=0;at<frames;){const int n=std::min(512,frames-at);float*ptr[]={audio.getWritePointer(0,at),audio.getWritePointer(1,at)};juce::AudioBuffer<float>part(ptr,2,n);p->processBlock(part,midi);at+=n;}
 probe::pump();const bool exactAfter=nativeMatches(),finite=probe::finiteNonzero(audio);const bool rawWritten=probe::write(audio,output.getChildFile("output.f32"));double peak=0;for(int c=0;c<2;++c)for(int i=0;i<frames;++i)peak=std::max(peak,std::abs(double(audio.getSample(c,i))));juce::MemoryBlock final;p->getStateInformation(final);output.getChildFile("final.state").replaceWithData(final.getData(),final.getSize());
 auto result=new juce::DynamicObject;const bool pass=exactBefore&&exactAfter&&finite&&rawWritten;result->setProperty("passed",pass);result->setProperty("format",formatName);result->setProperty("version",descriptions[0]->version);result->setProperty("native_state_before_and_after_exact",exactBefore&&exactAfter);result->setProperty("frames",frames);result->setProperty("latency",p->getLatencySamples());result->setProperty("peak",peak);result->setProperty("finite_nonzero",finite);result->setProperty("actual_format_factory",true);result->setProperty("audio_device_opened",false);result->setProperty("DAW_or_hardware_acceptance",false);const auto json=juce::JSON::toString(juce::var(result));output.getChildFile("report.json").replaceWithText(json);std::puts(json.toRawUTF8());p->releaseResources();(void)bundle;return pass?0:1;
}
