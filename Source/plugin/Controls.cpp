#include "Controls.hpp"
#include <algorithm>
namespace lf_plugin {
unsigned mode(const lf_research::Panel& p,unsigned slot)noexcept{
 const unsigned family=(p.frame[9]>>(slot?4:0))&3u;
 const unsigned bank=slot?((p.frame[10]&8u)?6:0):((p.frame[10]&16u)?0:6);
 return bank+(family-1)*2+((p.hemisphere>>slot)&1u);
}
bool valid(const Snapshot&s)noexcept{
 const auto&p=s.panel;if(p.frame[0]!=196||p.frame[13]||p.hemisphere>3||p.frame[7]>8)return false;
 for(unsigned shift:{0u,2u,4u})if(((p.frame[9]>>shift)&3u)==0)return false;
 return std::isfinite(s.inputDB)&&s.inputDB>=-36&&s.inputDB<=24&&std::isfinite(s.outputDB)&&s.outputDB>=-36&&s.outputDB<=0&&!(s.flags&~(1u|rampStateMask))&&!s.reserved;
}
float get(const Snapshot&s,Parameter id)noexcept{
 if(id>=RampLeftTime&&id<=RampRightTime)return float((s.flags>>(1+unsigned(id-RampLeftTime)))&1u);
 if(id==RampEnabled)return (s.flags&64u)?0.f:1.f;
 if(id==RampBounce)return float((s.flags>>7)&1u);
 if(id==RampSweep)return float((s.flags>>8)&1u);
 if(id==RampPolarity)return float((s.flags>>9)&1u);
 if(id==RampSpeed)return float(((s.flags>>10)&127u)^64u);
 const auto&p=s.panel;switch(id){case LeftMode:return float(mode(p,0));case RightMode:return float(mode(p,1));case LeftOn:return (p.frame[11]&4)!=0;case RightOn:return(p.frame[11]&1)!=0;case LeftHold:return(p.frame[11]&8)!=0;case RightHold:return(p.frame[11]&2)!=0;
 case LeftTime:return p.frame[1];case LeftModify:return p.frame[4];case LeftAlt:return p.extended[0];case RightTime:return p.frame[3];case RightModify:return p.frame[6];case RightAlt:return p.extended[2];case Mix:return p.frame[2];case Blend:return p.frame[5];case Glue:return p.extended[4];case Spill:return p.extended[1];case LeftEQ:return p.extended[3];case RightEQ:return p.extended[5];case MasterWet:return p.frame[12];case Route:return float(((p.frame[9]>>2)&3)-1);
 case Spread:{unsigned which=(p.extended[6]>>2)&3;return(p.frame[10]&64)?0:which==1?1:which==3?3:2;}case KillDry:return(p.frame[11]&16u)!=0;case Bypass:return s.flags&1;case Sync:return(s.panel.frame[10]&4)!=0;case Trails:return(s.panel.frame[10]&2)==0;case InputDB:return s.inputDB;case OutputDB:return s.outputDB;case LeftResonatorType:return float(lf_research::resonatorType(p,0));case RightResonatorType:return float(lf_research::resonatorType(p,1));default:return 0;}
}
void set(Snapshot&s,Parameter id,float v)noexcept{
 if(!std::isfinite(v))return;
 auto flag=[&](unsigned mask,bool on){s.flags=(s.flags&~mask)|(on?mask:0u);};
 if(id>=RampLeftTime&&id<=RampRightTime){flag(1u<<(1+unsigned(id-RampLeftTime)),v>=.5f);return;}
 if(id==RampEnabled){flag(64u,v<.5f);return;}
 if(id==RampBounce||id==RampSweep||id==RampPolarity){flag(1u<<(7+unsigned(id-RampBounce)),v>=.5f);return;}
 if(id==RampSpeed){s.flags=(s.flags&~(127u<<10))|((unsigned(std::lround(std::clamp(v,0.f,127.f)))^64u)<<10);return;}
 auto&p=s.panel;const auto byte=uint8_t(std::lround(std::clamp(v,0.f,255.f)));auto bit=[&](unsigned mask){p.frame[11]=uint8_t((p.frame[11]&~mask)|(v>=.5f?mask:0));};
 switch(id){case LeftMode:case RightMode:p.selectMode(id==LeftMode?0:1,unsigned(std::lround(std::clamp(v,0.f,11.f))));break;case KillDry:bit(16);break;case LeftOn:bit(4);break;case RightOn:bit(1);break;case LeftHold:bit(8);break;case RightHold:bit(2);break;
 case LeftTime:p.frame[1]=byte;break;case LeftModify:p.setModify(0,byte);break;case LeftAlt:p.extended[0]=byte;break;case RightTime:p.frame[3]=byte;break;case RightModify:p.setModify(1,byte);break;case RightAlt:p.extended[2]=byte;break;case Mix:p.frame[2]=byte;break;case Blend:p.frame[5]=byte;break;case Glue:p.extended[4]=byte;break;case Spill:p.extended[1]=byte;break;case LeftEQ:p.extended[3]=byte;break;case RightEQ:p.extended[5]=byte;break;case MasterWet:p.frame[12]=byte;break;
 case Route:p.frame[9]=uint8_t((p.frame[9]&~12u)|((unsigned(std::lround(std::clamp(v,0.f,2.f)))+1)<<2));break;case Spread:p.setSpread(unsigned(std::lround(std::clamp(v,0.f,3.f))));break;case Bypass:flag(1u,v>=.5f);break;case InputDB:s.inputDB=std::clamp(v,-36.f,24.f);break;case OutputDB:s.outputDB=std::clamp(v,-36.f,0.f);break;
 case Sync:p.frame[10]=uint8_t((p.frame[10]&~4u)|(v>=.5f?4u:0u));break;case Trails:p.frame[10]=uint8_t((p.frame[10]&~2u)|(v>=.5f?0u:2u));break;
 case LeftResonatorType:case RightResonatorType:lf_research::setResonatorType(p,id==LeftResonatorType?0:1,unsigned(std::lround(std::clamp(v,0.f,2.f))));break;default:break;}
}
namespace {
void put32(uint8_t*p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
uint32_t get32(const uint8_t*p){uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(p[i])<<(8*i);return v;}
uint32_t crc(const uint8_t*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned b=0;b<8;++b)c=(c>>1)^(0xedb88320u&uint32_t(-int32_t(c&1)));}return~c;}
}
Encoded encode(const Snapshot&s)noexcept{
 Encoded out{};std::memcpy(out.data(),"LFR15P12",8);put32(out.data()+8,1);put32(out.data()+12,36);std::memcpy(out.data()+16,&s.panel,24);uint32_t in,outgain;std::memcpy(&in,&s.inputDB,4);std::memcpy(&outgain,&s.outputDB,4);put32(out.data()+40,in);put32(out.data()+44,outgain);put32(out.data()+48,s.flags);put32(out.data()+52,crc(out.data(),52));return out;
}
bool decode(const void*data,size_t n,Snapshot&s)noexcept{
 if(!data||n!=56)return false;const auto*p=static_cast<const uint8_t*>(data);if(std::memcmp(p,"LFR15P12",8)||get32(p+8)!=1||get32(p+12)!=36||get32(p+52)!=crc(p,52))return false;
 Snapshot candidate;std::memcpy(&candidate.panel,p+16,24);auto in=get32(p+40),out=get32(p+44);std::memcpy(&candidate.inputDB,&in,4);std::memcpy(&candidate.outputDB,&out,4);candidate.flags=get32(p+48);if(!valid(candidate))return false;s=candidate;return true;
}
}
