#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <CoreFoundation/CoreFoundation.h>
#include <memory>
namespace probe {
constexpr unsigned count=65536;
inline void pump(){CFRunLoopRunInMode(kCFRunLoopDefaultMode,.065,false);}
inline bool set(juce::AudioProcessor&p,const char*name,float normalized){for(auto*param:p.getParameters())if(param->getName(128)==name){param->setValueNotifyingHost(normalized);return true;}return false;}
inline float get(juce::AudioProcessor&p,const char*name){for(auto*param:p.getParameters())if(param->getName(128)==name)return param->getValue();return -1;}
inline void flush(juce::AudioProcessor&p){juce::AudioBuffer<float>b(2,32);b.clear();juce::MidiBuffer m;p.processBlock(b,m);pump();}
inline bool configure(juce::AudioProcessor&p){
 bool good=set(p,"Left Mode",7.f/11.f)&&set(p,"Right Mode",3.f/11.f)&&set(p,"Left Modify",125.f/255.f)&&set(p,"Right Modify",125.f/255.f)&&set(p,"Left Time",84.f/255.f)&&set(p,"Right Time",147.f/255.f)&&set(p,"Left Alt",117.f/255.f)&&set(p,"Right Alt",209.f/255.f)&&set(p,"Mix",200.f/255.f)&&set(p,"Blend",113.f/255.f);
 flush(p);return good&&std::fabs(get(p,"Left Mode")-7.f/11.f)<1e-5&&std::fabs(get(p,"Right Mode")-3.f/11.f)<1e-5;
}
inline bool audible(juce::AudioProcessor&p){const bool ok=set(p,"Left Modify",180.f/255.f)&&set(p,"Right Modify",180.f/255.f);flush(p);return ok;}
inline juce::AudioBuffer<float>render(juce::AudioProcessor&p,unsigned frames=count){
 juce::AudioBuffer<float>b(2,frames);for(unsigned i=0;i<frames;++i){b.setSample(0,i,float(.21*std::sin(i*.077)+.02*std::cos(i*.31)));b.setSample(1,i,float(.13*std::cos(i*.033)));}
 unsigned at=0,k=0;juce::MidiBuffer midi;while(at<frames){constexpr unsigned sizes[]={1,7,31,32,33,257,2048};const unsigned n=std::min(sizes[k++%7],frames-at);float*ptr[]={b.getWritePointer(0,at),b.getWritePointer(1,at)};juce::AudioBuffer<float>part(ptr,2,int(n));p.processBlock(part,midi);at+=n;}return b;
}
inline bool write(const juce::AudioBuffer<float>&b,const juce::File&f){
 auto out=f.createOutputStream();if(!out||out->failedToOpen())return false;out->setPosition(0);out->truncate();for(int i=0;i<b.getNumSamples();++i)for(unsigned ch=0;ch<2;++ch)out->writeFloat(b.getSample(ch,i));return out->getStatus().wasOk();
}
inline bool finiteNonzero(const juce::AudioBuffer<float>&b){bool nonzero=false;for(unsigned ch=0;ch<2;++ch)for(int i=0;i<b.getNumSamples();++i){const float x=b.getSample(ch,i);if(!std::isfinite(x))return false;nonzero|=x!=0;}return nonzero;}
inline bool finiteZero(const juce::AudioBuffer<float>&b){for(unsigned ch=0;ch<2;++ch)for(int i=0;i<b.getNumSamples();++i)if(!std::isfinite(b.getSample(ch,i))||b.getSample(ch,i)!=0)return false;return true;}
}
