#pragma once
#include "Controls.hpp"
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
namespace lf_plugin {
class ProgramBank {
 struct Cell {
  std::atomic<uint64_t> sequence{0};std::atomic<bool> occupied{false};std::array<std::atomic<uint64_t>,5> words{};
  void publish(const Snapshot*state)noexcept{
   const auto prior=sequence.fetch_add(1);uint64_t data[5]{};if(state)std::memcpy(data,state,sizeof(*state));
   for(unsigned i=0;i<5;++i)words[i].store(data[i]);occupied.store(state!=nullptr);sequence.store(prior+2);
  }
  bool read(Snapshot&state)const noexcept{
   for(unsigned attempt=0;attempt<3;++attempt){const auto before=sequence.load();if((before&1u)||!occupied.load())continue;uint64_t data[5];for(unsigned i=0;i<5;++i)data[i]=words[i].load();if(sequence.load()==before){std::memcpy(&state,data,sizeof(state));return valid(state);}}
   return false;
  }
 };
 std::array<Cell,128> cells;std::array<juce::String,128> names;std::array<int64_t,128> modified{},sizes{};std::array<uint64_t,128> identifiers{};
 juce::File folder;mutable juce::CriticalSection metadata;std::atomic<uint64_t> generation{0};juce::String error;
 bool parse(const juce::File&file,Snapshot&state,juce::String&name)const{
  if(!file.existsAsFile()||file.getSize()>8192)return false;const auto value=juce::JSON::parse(file);if(value["format"].toString()!="LostFoundPreset1")return false;
  juce::MemoryBlock bytes;if(!bytes.fromBase64Encoding(value["native_state"].toString())||!decode(bytes.getData(),bytes.getSize(),state))return false;
  name=value["name"].toString().trim().substring(0,64);return true;
 }
public:
 ProgramBank(){const auto legacyRoot=juce::SystemStats::getEnvironmentVariable("LF_RESEARCH_PROGRAMS_DIR",{});const auto customRoot=juce::SystemStats::getEnvironmentVariable("HIDE_AND_SEEK_V2_PROGRAMS_DIR",legacyRoot);folder=customRoot.isEmpty()?juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support/Hide&Seek V2/Programs"):juce::File(customRoot);modified.fill(-1);sizes.fill(-1);refresh();}
 const juce::File& directory()const noexcept{return folder;}
 juce::File file(int pc)const{return folder.getChildFile(juce::String(pc).paddedLeft('0',3)+".lfpreset");}
 bool read(int pc,Snapshot&state)const noexcept{return pc>=0&&pc<128&&cells[unsigned(pc)].read(state);}
 bool has(int pc)const noexcept{Snapshot state;return read(pc,state);}
 uint64_t revision()const noexcept{return generation.load();}
 juce::String name(int pc)const{const juce::ScopedLock lock(metadata);return pc>=0&&pc<128?names[unsigned(pc)]:juce::String();}
 juce::String lastError()const{const juce::ScopedLock lock(metadata);return error;}
 void refresh(){
  const juce::ScopedLock lock(metadata);bool changed=false;
  for(int pc=0;pc<128;++pc){auto f=file(pc);const bool exists=f.existsAsFile();const int64_t time=exists?f.getLastModificationTime().toMilliseconds():0,bytes=exists?f.getSize():0;
   const uint64_t identifier=exists?f.getFileIdentifier():0;
   if(time==modified[unsigned(pc)]&&bytes==sizes[unsigned(pc)]&&identifier==identifiers[unsigned(pc)])continue;
   Snapshot state;juce::String label;const bool good=exists&&parse(f,state,label);cells[unsigned(pc)].publish(good?&state:nullptr);names[unsigned(pc)]=good?(label.isEmpty()?"Preset "+juce::String(pc).paddedLeft('0',3):label):juce::String();modified[unsigned(pc)]=time;sizes[unsigned(pc)]=bytes;identifiers[unsigned(pc)]=identifier;changed=true;
  }if(changed)++generation;
 }
 bool save(int pc,juce::String name,const Snapshot&state){
  if(pc<0||pc>=128||!valid(state))return false;const juce::ScopedLock lock(metadata);error.clear();
  if(!folder.createDirectory()){error="Could not create the preset folder.";return false;}
  const auto target=file(pc);if(target.existsAsFile()){const auto backups=folder.getChildFile("Backups");if(!backups.createDirectory()||!target.copyFileTo(backups.getChildFile(juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")+"-"+juce::Uuid().toString().substring(0,8)+"-"+target.getFileName()))){error="Could not back up the existing slot.";return false;}}
  name=name.trim().substring(0,64);if(name.isEmpty())name="Preset "+juce::String(pc).paddedLeft('0',3);const auto bytes=encode(state);juce::MemoryBlock payload(bytes.data(),bytes.size());auto obj=std::make_unique<juce::DynamicObject>();obj->setProperty("format","LostFoundPreset1");obj->setProperty("name",name);obj->setProperty("pc",pc);obj->setProperty("native_state",payload.toBase64Encoding());
  juce::TemporaryFile temp(target);if(!temp.getFile().replaceWithText(juce::JSON::toString(juce::var(obj.release())))||!temp.overwriteTargetFileWithTemporary()){error="Could not write this preset slot.";return false;}
  cells[unsigned(pc)].publish(&state);names[unsigned(pc)]=name;modified[unsigned(pc)]=target.getLastModificationTime().toMilliseconds();sizes[unsigned(pc)]=target.getSize();identifiers[unsigned(pc)]=target.getFileIdentifier();++generation;return true;
 }
};
inline uint32_t programCRC(const uint8_t*p,size_t size)noexcept{uint32_t c=~0u;while(size--){c^=*p++;for(unsigned bit=0;bit<8;++bit)c=(c>>1)^(0xedb88320u&uint32_t(-int32_t(c&1)));}return ~c;}
inline void programPut32(uint8_t*p,uint32_t v)noexcept{for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
inline uint32_t programGet32(const uint8_t*p)noexcept{uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(p[i])<<(8*i);return v;}
inline std::array<uint8_t,80> programState(const Snapshot&state,int selected,int active)noexcept{
 std::array<uint8_t,80> out{};std::memcpy(out.data(),"LFR15B17",8);programPut32(out.data()+8,1);programPut32(out.data()+12,unsigned(selected));programPut32(out.data()+16,uint32_t(active));const auto native=encode(state);std::memcpy(out.data()+20,native.data(),56);programPut32(out.data()+76,programCRC(out.data(),76));return out;
}
inline bool readProgramState(const void*data,size_t size,Snapshot&state,int&selected,int&active)noexcept{
 if(size==56){selected=0;active=-1;return decode(data,size,state);}if(!data||size!=80)return false;const auto*p=static_cast<const uint8_t*>(data);if(std::memcmp(p,"LFR15B17",8)||programGet32(p+8)!=1||programGet32(p+76)!=programCRC(p,76))return false;const auto a=programGet32(p+16),s=programGet32(p+12);if(s>=128||(a>=128&&a!=0xffffffffu)||!decode(p+20,56,state))return false;selected=int(s);active=a==0xffffffffu?-1:int(a);return true;
}
}
