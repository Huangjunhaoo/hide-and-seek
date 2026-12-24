#include "ParameterMailbox.hpp"
#include <atomic>
#include <cstdio>
#include <memory>
#include <thread>
int main(){bool pass=true;unsigned restored=0;
 for(unsigned left=0;left<12;++left){const unsigned right=11-left;auto e=std::make_unique<lf_research::Engine>();lf_research::Panel p;p.selectMode(0,left);p.selectMode(1,right);p.setModify(0,125);p.setModify(1,125);p.extended[4]=64;
  pass&=e->reset();e->apply(p);std::int32_t in[64]{},out[64];for(unsigned i=0;i<256;++i)pass&=e->process32(in,out)==0;const auto& state=e->state();const auto& t=state.lifecycle.transition;const bool exact=t.slot[0].current_mode==left&&t.slot[1].current_mode==right&&state.last_control.control.targets.slot[0].modify==0&&state.last_control.control.targets.slot[1].modify==0&&state.last_control.control.mix.shared_gate_target==1;pass&=exact;restored+=exact;
  p.hemisphere^=3;e->apply(p);for(unsigned i=0;i<256;++i)pass&=e->process32(in,out)==0;pass&=t.slot[0].current_mode==(left^1)&&t.slot[1].current_mode==(right^1)&&state.last_control.control.targets.slot[0].modify==0&&state.last_control.control.targets.slot[1].modify==0;
 }
 lf_research::PanelMailbox mailbox;lf_research::Panel initial;initial.frame[1]=0;initial.frame[3]=255;initial.extended[0]=90;initial.hemisphere=0;mailbox.publish(initial);std::atomic<bool> done{false};std::atomic<unsigned> bad{0};
 std::thread writer([&]{for(unsigned i=0;i<200000;++i){lf_research::Panel p;const auto v=std::uint8_t(i);p.frame[1]=v;p.frame[3]=std::uint8_t(255-v);p.extended[0]=std::uint8_t(v^90);p.hemisphere=std::uint8_t(v&3);mailbox.publish(p);}done=true;});
 unsigned reads=0;do{lf_research::Panel p;std::uint64_t revision;if(mailbox.read(p,revision)){++reads;bad+=p.frame[3]!=std::uint8_t(255-p.frame[1])||p.extended[0]!=std::uint8_t(p.frame[1]^90)||p.hemisphere!=(p.frame[1]&3);}}while(!done.load());writer.join();pass&=!bad&&reads>0;
 std::printf("{\"passed\":%s,\"zero_amount_mode_pairs_restored\":%u,\"concurrent_snapshots_read\":%u,\"incoherent_snapshots\":%u,\"device_access\":false}\n",pass?"true":"false",restored,reads,bad.load());return pass?0:1;
}
