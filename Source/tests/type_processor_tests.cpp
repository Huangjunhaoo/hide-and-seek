#include "PluginProcessor.hpp"
#include "../baseline/PluginProcessor.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
bool pass=true;
unsigned checks=0;
unsigned failed[512]{};
void check_impl(bool v,unsigned line){++checks;pass&=v;if(!v&&line<512)++failed[line];}
#define check(value) check_impl((value),__LINE__)
constexpr const char* labels[]={"Hybrid","Clean","Clipped"};
constexpr const char* originalIDs[]={"left_mode","right_mode","left_on","right_on","left_hold","right_hold","left_time","left_modify","left_alt","right_time","right_modify","right_alt","mix","blend","glue","spill","left_eq","right_eq","master_wet","route","spread","bypass","input_db","output_db"};
constexpr float blend[]={.1f,0.f,1.f};
void render(juce::AudioProcessor&p,juce::AudioBuffer<float>& b){
    juce::MidiBuffer midi;
    constexpr unsigned sizes[]={1,7,31,32,33,127,257};
    unsigned at=0,k=0;
    while(at<unsigned(b.getNumSamples())){
        const auto n=std::min(sizes[k++%7],unsigned(b.getNumSamples())-at);
        float* ptr[]={b.getWritePointer(0,int(at)),b.getWritePointer(1,int(at))};
        juce::AudioBuffer<float> part(ptr,2,int(n));p.processBlock(part,midi);at+=n;
    }
}
}
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    auto p=std::make_unique<lf_plugin::Processor>();
    auto previous=std::make_unique<lf_baseline::Processor>();
    check(p->getParameters().size()==26&&previous->getParameters().size()==24);
    for(unsigned i=0;i<24;++i){
        auto* now=dynamic_cast<juce::AudioProcessorParameterWithID*>(p->getParameters()[int(i)]);
        auto* old=dynamic_cast<juce::AudioProcessorParameterWithID*>(previous->getParameters()[int(i)]);
        check(now&&old&&now->paramID==originalIDs[i]&&old->paramID==originalIDs[i]);
        check(now->getDefaultValue()==old->getDefaultValue()&&now->getNumSteps()==old->getNumSteps()
              &&now->isDiscrete()==old->isDiscrete()&&now->getLabel()==old->getLabel());
    }
    for(unsigned i=24;i<26;++i){
        auto* param=p->getParameters()[int(i)];
        check(param->isDiscrete()&&!param->isBoolean()&&param->getNumSteps()==3&&param->getLabel().isEmpty());
        for(unsigned t=0;t<3;++t){
            check(param->getText(float(t)/2,128)==labels[t]);
            check(param->getValueForText(labels[t])==float(t)/2);
        }
    }
    unsigned legacyStates=0,neighborChecks=0;
    for(unsigned options=0;options<256;++options){
        lf_baseline::Snapshot old;old.panel.extended[6]=std::uint8_t(options);
        auto wire=lf_baseline::encode(old);lf_plugin::Snapshot s;
        check(lf_plugin::decode(wire.data(),wire.size(),s));
        check(lf_plugin::encode(s)==wire);++legacyStates;
        for(unsigned slot=0;slot<2;++slot)for(unsigned type=0;type<3;++type){
            auto next=s;const unsigned shift=slot?4:0,mask=3u<<shift;
            lf_plugin::set(next,slot?lf_plugin::RightResonatorType:lf_plugin::LeftResonatorType,float(type));
            check((next.panel.extended[6]&~mask)==(options&~mask));
            check(((next.panel.extended[6]>>shift)&3u)==type+1);
            next.panel.extended[6]=s.panel.extended[6];
            check(std::memcmp(&next,&s,sizeof s)==0);++neighborChecks;
        }
    }
    unsigned pairs=0,audioWords=0,stateChecks=0,pendingSwitches=0,quietZeroPairs=0,hotNonzeroPairs=0;
    for(unsigned level=0;level<2;++level)for(unsigned left=0;left<3;++left)for(unsigned right=0;right<3;++right){
        lf_plugin::Snapshot s;
        lf_plugin::set(s,lf_plugin::LeftMode,9);lf_plugin::set(s,lf_plugin::RightMode,9);
        lf_plugin::set(s,lf_plugin::LeftModify,200);lf_plugin::set(s,lf_plugin::RightModify,200);
        lf_plugin::set(s,lf_plugin::Route,1);lf_plugin::set(s,lf_plugin::Mix,255);
        lf_plugin::set(s,lf_plugin::InputDB,0);lf_plugin::set(s,lf_plugin::OutputDB,0);
        lf_plugin::set(s,lf_plugin::LeftResonatorType,float(left));
        lf_plugin::set(s,lf_plugin::RightResonatorType,float(right));
        auto a=std::make_unique<lf_plugin::Processor>();
        auto b=std::make_unique<lf_baseline::Processor>();
        auto c=std::make_unique<lf_plugin::Processor>();
        check(a->restoreSnapshot(s));
        juce::MemoryBlock wire;a->getStateInformation(wire);
        check(wire.getSize()==56);
        b->setStateInformation(wire.getData(),int(wire.getSize()));
        c->setStateInformation(wire.getData(),int(wire.getSize()));
        const auto restored=c->snapshot();check(std::memcmp(&restored,&s,sizeof s)==0);
        a->prepareToPlay(48000,257);b->prepareToPlay(48000,257);c->prepareToPlay(48000,257);
        unsigned warmed=0;
        while(warmed<131072){
            const auto& transition=a->engineForTest().state().lifecycle.transition;
            if(transition.slot[0].current_mode==9&&transition.slot[1].current_mode==9)break;
            juce::AudioBuffer<float> aw(2,256);aw.clear();juce::AudioBuffer<float> bw(aw),cw(aw);
            render(*a,aw);render(*b,bw);render(*c,cw);warmed+=256;
            for(unsigned ch=0;ch<2;++ch){check(std::memcmp(aw.getReadPointer(ch),bw.getReadPointer(ch),1024)==0);check(std::memcmp(aw.getReadPointer(ch),cw.getReadPointer(ch),1024)==0);}
        }
        const auto& committed=a->engineForTest().state().lifecycle.transition;
        check(committed.slot[0].current_mode==9&&committed.slot[1].current_mode==9);
        std::printf("warmup_frames level=%u left=%u right=%u frames=%u committed=%u,%u\n",level,left,right,warmed,committed.slot[0].current_mode,committed.slot[1].current_mode);
        constexpr int count=65536;
        juce::AudioBuffer<float>x(2,count);
        for(int i=0;i<count;++i){
            x.setSample(0,i,float((level?20.:1.)*(.01*std::sin(i*.0288)+.003*std::sin(i*.0576))));
            x.setSample(1,i,float((level?20.:1.)*.008*std::cos(i*.0344)));
        }
        juce::AudioBuffer<float> y(x),z(x);render(*a,x);render(*b,y);render(*c,z);
        a->settleForTest();c->settleForTest();
        bool nonzero=false;
        for(unsigned ch=0;ch<2;++ch){
            check(std::memcmp(x.getReadPointer(ch),y.getReadPointer(ch),count*4)==0);
            check(std::memcmp(x.getReadPointer(ch),z.getReadPointer(ch),count*4)==0);
            for(int i=0;i<count;++i){const float v=x.getSample(ch,i);check(std::isfinite(v));nonzero|=v!=0;}
        }
        const auto& tr=a->engineForTest().state().lifecycle.transition;
        if(!nonzero)std::printf("mode_progress level=%u modes=%u,%u pending=%u,%u clear=%u,%u index=%u,%u\n",level,tr.slot[0].current_mode,tr.slot[1].current_mode,tr.slot[0].pending_mode,tr.slot[1].pending_mode,tr.slot[0].clearing,tr.slot[1].clearing,tr.slot[0].clear_index,tr.slot[1].clear_index);
        if(!nonzero||a->failure()||b->failure()||c->failure())std::printf("audio_gate left=%u right=%u nonzero=%d failures=%d,%d,%d\n",left,right,int(nonzero),a->failure(),b->failure(),c->failure());
        if(level==0&&!nonzero)++quietZeroPairs;if(level==1&&nonzero)++hotNonzeroPairs;
        check((level==0||nonzero)&&a->failure()==0&&b->failure()==0&&c->failure()==0);
        const auto& targets=a->engineForTest().state().last_control.control.targets;
        check(targets.slot[0].clip_blend==blend[left]&&targets.slot[1].clip_blend==blend[right]);
        check(std::memcmp(&a->engineForTest().state(),&c->engineForTest().state(),sizeof(lf_engine::State))==0);
        audioWords+=count*2;stateChecks+=2;++pairs;
        // Change a TYPE during an incomplete native idle sequence. Settling
        // must deliver both selectors without resetting or importing DSP RAM.
        juce::AudioBuffer<float> small(2,33);small.clear();juce::MidiBuffer m;a->processBlock(small,m);
        const auto blocksBefore=a->engineForTest().blocks();
        const unsigned next=(left+1)%3;
        a->getParameters()[lf_plugin::LeftResonatorType]->setValueNotifyingHost(float(next)/2);
        a->processBlock(small,m);a->settleForTest();
        const auto& changed=a->engineForTest().state().last_control.control.targets;
        check(changed.slot[0].clip_blend==blend[next]&&changed.slot[1].clip_blend==blend[right]);
        check(a->failure()==0&&a->engineForTest().blocks()>=blocksBefore);
        check(a->transportForTest().underflows()==0&&a->transportForTest().overflows()==0);
        ++pendingSwitches;
    }
    std::printf("{\"passed\":%s,\"checks\":%u,\"legacy_packed_selector_states\":%u,\"isolated_bitfield_edits\":%u,\"actual_processor_pair_level_cases\":%u,\"TYPE_pairs_per_level\":9,\"input_levels\":2,\"compared_float_samples_per_reference\":%u,\"state_checks\":%u,\"live_pending_TYPE_changes\":%u,\"quiet_zero_pairs\":%u,\"higher_level_nonzero_pairs\":%u,\"audio_or_MIDI_device_access\":false,\"physical_acceptance\":false}\n",
                pass?"true":"false",checks,legacyStates,neighborChecks,pairs,audioWords,stateChecks,pendingSwitches,quietZeroPairs,hotNonzeroPairs);
    for(unsigned line=0;line<512;++line)if(failed[line])std::printf("failure_line=%u count=%u\n",line,failed[line]);
    return pass?0:1;
}
