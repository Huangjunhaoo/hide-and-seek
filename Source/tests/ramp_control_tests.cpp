#include "RampControl.hpp"
#include "ResearchMidi.hpp"
#include <cstdio>
#include <cstdlib>
using namespace lf_plugin;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(){
 Snapshot old;CHECK(get(old,RampEnabled)==1&&get(old,RampSpeed)==64);auto oldWire=encode(old);Snapshot read;CHECK(decode(oldWire.data(),oldWire.size(),read)&&read.flags==0);
 for(unsigned speed=0;speed<128;++speed){auto s=old;set(s,RampSpeed,float(speed));set(s,RampLeftTime,1);set(s,RampBounce,1);const auto flags=s.flags;set(s,Bypass,1);CHECK((s.flags&~1u)==flags);set(s,Bypass,0);CHECK(s.flags==flags);auto wire=encode(s);CHECK(decode(wire.data(),wire.size(),read)&&read.flags==s.flags&&get(read,RampSpeed)==speed);}
 auto bad=old;bad.flags=1u<<17;CHECK(!valid(bad));
 for(unsigned algorithm=0;algorithm<12;++algorithm)for(unsigned top=0;top<2;++top)for(unsigned fall=0;fall<2;++fall){
  Snapshot s;s.panel.selectMode(0,algorithm);s.panel.selectMode(1,algorithm);s.panel.frame[11]|=5;setKnobUnit(s,LeftTime,.6f);setKnobUnit(s,RightTime,.4f);setKnobUnit(s,LeftModify,.7f);setKnobUnit(s,RightModify,.5f);setKnobUnit(s,Blend,.8f);
  for(unsigned i=0;i<5;++i)set(s,Parameter(RampLeftTime+i),1);set(s,RampSweep,float(top));set(s,RampPolarity,float(fall));
  RampMotion motion;motion.synchronize(s,false,0);const auto before=encode(s);auto first=motion.effective(s);CHECK(mode(first.panel,0)==algorithm&&mode(first.panel,1)==algorithm);
  motion.advance(s,RampMotion::travelSeconds(get(s,RampSpeed)));auto last=motion.effective(s);
  const double lo=top?knobUnit(s,LeftTime):0,hi=top?1:knobUnit(s,LeftTime);CHECK(std::abs(knobUnit(first,LeftTime)-(fall?hi:lo))<.005);CHECK(std::abs(knobUnit(last,LeftTime)-(fall?lo:hi))<.005);
  for(unsigned n=0;n<200;++n){motion.phase=double(n)/199.;auto result=motion.effective(s);CHECK(mode(result.panel,0)==algorithm&&mode(result.panel,1)==algorithm);CHECK(encode(s)==before);CHECK(knobUnit(result,LeftTime)>=lo-.005&&knobUnit(result,LeftTime)<=hi+.005);}
  set(s,RampBounce,1);motion.synchronize(s,false,0);motion.advance(s,RampMotion::travelSeconds(get(s,RampSpeed))*2);CHECK(std::abs(motion.phase)<1e-10);
  motion.advance(s,.12);const auto phase=motion.phase;set(s,RampSpeed,100);motion.synchronize(s,false,0);CHECK(motion.phase==phase);motion.synchronize(s,false,1);CHECK(motion.phase==0);
  set(s,RampEnabled,0);motion.synchronize(s,false,1);CHECK(!motion.running&&encode(motion.effective(s))==encode(s));
 }
 Snapshot midi;
 for(unsigned c=61;c<=68;++c){const uint8_t data[]={0xb2,uint8_t(c),127};MidiControl e;CHECK(parseResearchMidi(data,3,e));applyResearchMidi(midi,e);}
 CHECK((midi.flags&rampTargetsMask)==rampTargetsMask&&get(midi,RampBounce)==1&&get(midi,RampSweep)==1&&get(midi,RampPolarity)==0);
 const uint8_t wrong[]={0xb1,61,127};MidiControl e;CHECK(!parseResearchMidi(wrong,3,e));applyResearchMidi(midi,{52,0});CHECK(get(midi,RampEnabled)==0);applyResearchMidi(midi,{52,127});CHECK(get(midi,RampEnabled)==1);
 std::printf("{\"passed\":true,\"checks\":%u,\"all_12_algorithm_selections_pinned\":true,\"base_knob_endpoints_unchanged\":true,\"device_access\":false}\n",checks);
}
