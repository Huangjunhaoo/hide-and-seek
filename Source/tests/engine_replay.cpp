#include "ResearchEngine.hpp"
#include "rack_map.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <memory>
static CC_SHA256_CTX hashes[7];static unsigned endpoints=0;static std::ofstream frames;
static void observe(const lf_engine::State& s,const lf_engine::AudioMailboxBuffers&,const lf_engine::ForegroundFrame& f,unsigned,void*){
 CC_SHA256_Update(&hashes[0],&s.audio,sizeof(s.audio));
 for(const auto& m:mapped_rows){const void* p=nullptr;if(m.kind==1)p=reinterpret_cast<const unsigned char*>(s.audio.control.slot[m.slot].time_stage)+m.offset;else if(m.kind==2)p=reinterpret_cast<const unsigned char*>(&s.rack)+m.offset;else p=static_cast<const unsigned char*>(lf_kernel_rack_component(const_cast<lf_rack::State*>(&s.rack),m.slot,m.mode))+m.offset;CC_SHA256_Update(&hashes[1],p,m.bytes);}
 CC_SHA256_Update(&hashes[2],&s.analysis,sizeof(s.analysis));CC_SHA256_Update(&hashes[3],&s.analysis_workspace,sizeof(s.analysis_workspace));CC_SHA256_Update(&hashes[4],s.capture_ring,sizeof(s.capture_ring));CC_SHA256_Update(&hashes[5],&s.spectral_workspace,sizeof(s.spectral_workspace));frames.write(reinterpret_cast<const char*>(&f),sizeof(f));++endpoints;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;std::filesystem::path scope=argv[1],out=argv[2];std::filesystem::create_directories(out);auto engine=std::make_unique<lf_research::Engine>();if(!engine->reset())return 3;engine->setObserver(observe,nullptr);for(auto& h:hashes)CC_SHA256_Init(&h);frames.open(out/"Frame172.bin",std::ios::binary);std::ofstream pcm(out/"PCM64.bin",std::ios::binary);std::ifstream journal(scope/"event_journal.bin",std::ios::binary);unsigned blocks=0;
 for(;;){std::uint32_t op=0,n=0;journal.read(reinterpret_cast<char*>(&op),4);if(journal.eof())break;journal.read(reinterpret_cast<char*>(&n),4);std::byte raw[260];if(n>260)return 4;journal.read(reinterpret_cast<char*>(raw),n);if(!journal)return 5;
  if(op==0&&n==14){engine->receive(reinterpret_cast<const std::uint8_t*>(raw));continue;}
  if(op!=1||n!=260)return 6;std::uint32_t offset;std::memcpy(&offset,raw,4);if(offset!=64*(blocks%2))return 7;std::int32_t in[64],result[64];std::memcpy(in,raw+4,256);if(engine->process32(in,result))return 8;pcm.write(reinterpret_cast<const char*>(result),256);CC_SHA256_Update(&hashes[6],result,256);++blocks;
 }
 std::ofstream final(out/"final_engine1276496.bin",std::ios::binary);final.write(reinterpret_cast<const char*>(&engine->state()),sizeof(lf_engine::State));const char* names[]={"AFO","RackMapped","Analysis","Workspace","Capture","SpectralWorkspace","PCMnew"};std::printf("{\"passed\":true,\"blocks\":%u,\"endpoints\":%u,\"digests\":{",blocks,endpoints);for(unsigned j=0;j<7;++j){unsigned char bytes[32];CC_SHA256_Final(bytes,&hashes[j]);std::printf("%s\"%s\":\"",j?",":"",names[j]);for(auto b:bytes)std::printf("%02x",b);std::printf("\"");}std::printf("}}\n");return 0;
}
