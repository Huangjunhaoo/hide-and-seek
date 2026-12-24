#include "Controls.hpp"
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
#include <limits>
using namespace lf_plugin;
int main(){bool pass=true;unsigned pairs=0,corrupt=0;Snapshot s;
 for(unsigned l=0;l<12;++l)for(unsigned r=0;r<12;++r){set(s,LeftMode,float(l));set(s,RightMode,float(r));set(s,LeftModify,125);set(s,RightModify,125);s.panel.extended[7]=uint8_t(l*13);s.panel.extended[8]=uint8_t(r*17);auto wire=encode(s);Snapshot back;pass&=decode(wire.data(),wire.size(),back)&&std::memcmp(&s,&back,sizeof s)==0&&mode(back.panel,0)==l&&mode(back.panel,1)==r;++pairs;
  for(size_t i=0;i<wire.size();++i){auto bad=wire;bad[i]^=1;Snapshot unchanged=back;pass&=!decode(bad.data(),bad.size(),back)&&std::memcmp(&unchanged,&back,sizeof back)==0;++corrupt;}
 }
 for(unsigned k=0;k<ParameterCount;++k){set(s,Parameter(k),std::numeric_limits<float>::quiet_NaN());pass&=valid(s);}Controls c;c.restore(Snapshot{});std::atomic<bool>go{false};std::atomic<unsigned>done{0},bad{0};std::vector<std::thread> threads;
 for(unsigned t=0;t<8;++t)threads.emplace_back([&,t]{while(!go.load()){}for(unsigned i=0;i<10000;++i)c.change([&](Snapshot& x){const auto v=uint8_t(i+t);x.panel.frame[1]=v;x.panel.frame[3]=uint8_t(255-v);x.panel.extended[7]=uint8_t(v^90);x.panel.extended[8]=uint8_t(v^37);});++done;});
 c.change([](Snapshot&x){x.panel.frame[1]=0;x.panel.frame[3]=255;x.panel.extended[7]=90;x.panel.extended[8]=37;});go=true;unsigned reads=0;
 while(done.load()!=8){Snapshot x;if(c.read(x)){++reads;bad+=x.panel.frame[3]!=uint8_t(255-x.panel.frame[1])||x.panel.extended[7]!=uint8_t(x.panel.frame[1]^90)||x.panel.extended[8]!=uint8_t(x.panel.frame[1]^37);}}
 for(auto&t:threads)t.join();pass&=!bad&&reads>0;
 // Disjoint concurrent host updates must merge into the latest snapshot.
 std::thread a([&]{for(unsigned i=0;i<10000;++i)c.setParameter(LeftTime,float(i%256));});std::thread b([&]{for(unsigned i=0;i<10000;++i)c.setParameter(RightTime,float((i+11)%256));});a.join();b.join();auto final=c.readForState();const bool merged=get(final,LeftTime)==float(9999%256)&&get(final,RightTime)==float((9999+11)%256);pass&=merged;
 auto invalid=final;invalid.panel.frame[0]=0;pass&=!c.restore(invalid);Snapshot decoded;auto payload=encode(final);pass&=!decode(payload.data(),0,decoded)&&!decode(nullptr,56,decoded);
 std::printf("{\"passed\":%s,\"mode_deadband_pairs\":%u,\"single_bit_corruptions_rejected\":%u,\"writers\":8,\"whole_snapshot_mutations\":80000,\"coherent_reader_snapshots\":%u,\"incoherent_snapshots\":%u,\"disjoint_updates_merged\":%s,\"publication_retries\":%llu,\"writer_wait_free\":false,\"device_access\":false}\n",pass?"true":"false",pairs,corrupt,reads,bad.load(),merged?"true":"false",(unsigned long long)c.retries());return pass?0:1;
}
