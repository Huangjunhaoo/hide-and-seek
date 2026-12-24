#pragma once
namespace lf_live {
struct Plan {bool valid=false,live=false,miso=false;int first=0,count=0;};
inline Plan plan(int source,int selection) noexcept {
 if(source==1)return {true,false,false,0,0};
 if(source==2&&selection>=1&&selection<=16)return {true,true,false,(selection-1)*2,2};
 if(source==3&&selection>=1&&selection<=32)return {true,true,true,selection-1,1};
 return {};
}
inline bool fits(const Plan&p,int deviceInputs,int outputPair,int deviceOutputs) noexcept {
 return p.valid&&outputPair>=1&&outputPair<=16&&outputPair*2<=deviceOutputs&&(!p.live||(p.first>=0&&p.first+p.count<=deviceInputs));
}
inline bool pedalReturnLoop(const Plan&p,int outputPair) noexcept {
 return p.live&&outputPair==5&&p.first<=9&&p.first+p.count>8;
}
inline void read(const float*const* input,int channels,int at,bool miso,float&left,float&right) noexcept {
 left=channels>0&&input&&input[0]?input[0][at]:0.f;
 right=miso?left:(channels>1&&input&&input[1]?input[1][at]:left);
}
}
