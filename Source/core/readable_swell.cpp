#include "readable_swell.hpp"
#include <algorithm>
#include <cmath>
namespace {
constexpr float chorus_step=.00006299999949987978f,voice_mix=.7070000171661377f;
constexpr float offsets[5]={.5f,0.f,-.33483999967575073f,-.4983069896697998f,-1.f};
float detect(SwellRmsState& s,float* history,float input) {
 const float square=input*input;s.sum=(square+s.sum)-history[s.index];history[s.index]=square;
 s.index=(s.index+1)%256;const float mean=std::fmax(s.sum*.00390625f,0.f);s.rms=std::sqrt(mean);return mean;
}
void envelope(SwellChannelState& s,float input,float mean,float attack,float rate) {
 if((std::fabs(input)>s.detector.rms*4.f && s.envelope>=1.f)||mean<.000001f)s.armed=0;
 const float increment=(attack>=.01f && s.armed==0)?-.003000000026077032f:rate;
 const float candidate=increment+s.envelope;
 if(candidate<=0.f) {s.envelope=0.f;s.armed=1;}
 else s.envelope=candidate<1.f?candidate:1.f;
 s.reported_envelope=s.envelope;
}
float chorus_read(const float* ring,float position,float excitation,unsigned channel) {
 if(position<0.f)position=position+32768.f;
 const int32_t integer=int32_t(position);const float fraction=position-std::trunc(position);
 const float a=ring[uint32_t(integer)&32767],b=ring[(uint32_t(integer)+1)&32767];
 const float sum=excitation+a;
 return (channel==0?(b-a)*fraction+sum:std::fma(fraction,b-a,sum))*voice_mix;
}
float pitch_read(const float* ring,uint32_t write,float phase) {
 const int32_t integer=int32_t(phase);const float fraction=phase-std::trunc(phase);
 const float a=ring[(write-uint32_t(integer))&8191],b=ring[(write-uint32_t(integer+1))&8191];
 return std::fma(b-a,fraction,a);
}
float soft_output(float x) {
 const float square=x*x;
 const float numerator=(square+27.f)*x;
 const float denominator=std::fma(square,9.f,27.f);
 return (numerator/denominator)*1.2100000381469727f;
}
bool buffers_valid(const SwellBuffers& b) {
 for(unsigned c=0;c<2;++c)if(!b.main[c]||!b.pitch[c]||!b.rms[c])return false;
 return b.main[0]!=b.main[1]&&b.pitch[0]!=b.pitch[1]&&b.rms[0]!=b.rms[1];
}
bool valid(const SwellState& s,const float* in,const SwellParameters& p) {
 if(!in||!std::isfinite(in[0])||!std::isfinite(in[1])||p.spread>1||p.hold>1)return false;
 for(float x:{p.feedback,p.attack_control,p.pitch_amount,p.freeze,p.feedback_transition})if(!(x>=0.f&&x<=1.f))return false;
 if(!std::isfinite(p.clock_rate)||p.clock_rate<0.f||p.clock_rate>1.f)return false;
 for(float x:{s.oscillator[0],s.oscillator[1],s.pitch_phase,s.pitch_path_fade,s.held_pitch_selection})if(!std::isfinite(x))return false;
 if(s.pitch_phase<0.f||s.pitch_phase>=8192.f||std::fabs(s.oscillator[0])>2.f||std::fabs(s.oscillator[1])>2.f||s.pitch_path_fade<0.f||s.pitch_path_fade>1.f||s.held_pitch_selection<0.f||s.held_pitch_selection>4.f)return false;
 for(const auto& c:s.channel) {
  if(c.detector.index>=256||c.armed>1||c.envelope<0.f||c.envelope>1.f)return false;
  for(float x:{c.detector.sum,c.detector.rms,c.envelope,c.reported_envelope,c.first_carry,c.second_carry,c.dc_previous_input,c.dc_output,c.pitch_feedback})if(!std::isfinite(x))return false;
 }
 return true;
}
}
void swell_mode_initialize(SwellState& s,const SwellBuffers& b) {
 const float retained_fade=s.pitch_path_fade,retained_selection=s.held_pitch_selection;
 const uint32_t armed[2]={s.channel[0].armed,s.channel[1].armed};s=SwellState{};
 s.pitch_path_fade=retained_fade;s.held_pitch_selection=retained_selection;
 for(unsigned c=0;c<2;++c){s.channel[c].armed=armed[c];std::fill_n(b.rms[c],256,0.f);}
}
void swell_reset(SwellState& s,const SwellBuffers& b) {
 s=SwellState{};
 for(unsigned c=0;c<2;++c){std::fill_n(b.main[c],32768,0.f);std::fill_n(b.pitch[c],8192,0.f);std::fill_n(b.rms[c],256,0.f);}
}
void swell_process(SwellState& s,const SwellBuffers& b,const float input[2],const SwellParameters& p,SwellFrame& result) {
 const float selected=float(int32_t(std::fmin(double(p.pitch_amount*4.f),4.)));
 const float pitch_step=offsets[uint32_t(selected)];
 if(p.attack_control<.01f){s.channel[0].armed=1;s.channel[1].armed=1;}
 s.oscillator[0]=std::fma(s.oscillator[1],chorus_step,s.oscillator[0]);
 s.oscillator[1]=std::fma(-s.oscillator[0],chorus_step,s.oscillator[1]);
 const float shifted_oscillator[2]={s.oscillator[0]+1.f,s.oscillator[p.spread]+1.f};
 const float chorus_offset[2]={std::fma(shifted_oscillator[0],361.5f,-725.f),std::fma(shifted_oscillator[1],361.5f,-725.f)};
 if(p.hold==0)s.held_pitch_selection=selected;
 const float fade_step=(p.hold&&s.held_pitch_selection!=selected)?.009999999776482582f:-.009999999776482582f;
 s.pitch_path_fade=std::fmax(std::fmin(s.pitch_path_fade+fade_step,1.f),0.f);
 const float scaled_feedback=p.feedback*.949999988079071f;
 result.feedback=std::fmin(std::fma(std::fmin(scaled_feedback,.5f)-scaled_feedback,p.feedback_transition,p.freeze+scaled_feedback),1.f);
 result.clock_report=p.clock_rate;
 float excite[2];
 for(unsigned c=0;c<2;++c){const float mean=detect(s.channel[c].detector,b.rms[c],input[c]);envelope(s.channel[c],input[c],mean,p.attack_control,p.clock_rate);}
 excite[0]=(input[0]*s.channel[0].envelope)*(1.f-p.freeze);
 excite[1]=((1.f-p.freeze)*input[1])*s.channel[1].envelope;
 const uint32_t write=p.write_index&32767;
 b.main[0][write]=excite[0];b.main[1][write]=excite[1];
 float chorus[2];
 for(unsigned c=0;c<2;++c)chorus[c]=chorus_read(b.main[c],float(write)+chorus_offset[c],excite[c],c);
 const uint32_t first_write=(write-725)&32767,first_tap=(first_write-10000)&32767,first_read=(first_tap-5000)&32767;
 float first[2];
 for(unsigned c=0;c<2;++c) {
  auto& channel=s.channel[c];b.main[c][first_write]=std::fma(channel.first_carry,result.feedback,chorus[c]);
  const float tail=b.main[c][first_read];channel.first_carry=tail;
  const float tap_sample=b.main[c][first_tap];float tap=c==0?tap_sample:tail;if(p.spread==0)tap=(tail+tap_sample)*voice_mix;
  first[c]=(chorus[c]+tap)*voice_mix;
 }
 const uint32_t pitch_write=p.write_index&8191;
 for(unsigned c=0;c<2;++c)b.pitch[c][pitch_write]=std::fma(p.freeze,first[c],std::fma(s.channel[c].pitch_feedback,.23000000417232513f,excite[c]));
 float phase=s.pitch_phase+pitch_step;
 if(phase>=8192.f)phase=phase-8192.f;
 if(phase<0.f)phase=phase+8192.f;s.pitch_phase=phase;
 const float first_u=float(8192-int32_t(phase))*.0001220703125f;
 const float first_weight=(1.f-first_u)*(first_u*4.f);
 const float opposite=phase<4096.f?phase+4096.f:phase-4096.f;
 const float second_u=float(8192-int32_t(opposite))*.0001220703125f;
 const float second_weight=(second_u*4.f)*(1.f-second_u);
 float pitched[2];
 for(unsigned c=0;c<2;++c) {
  const float first_head=pitch_read(b.pitch[c],pitch_write,phase)*first_weight;
  pitched[c]=std::fma(pitch_read(b.pitch[c],pitch_write,opposite),second_weight,first_head);
 }
 for(unsigned c=0;c<2;++c) {
  auto& channel=s.channel[c];
  const float old_input=channel.dc_previous_input;channel.dc_previous_input=pitched[c];
  channel.dc_output=std::fma(channel.dc_output,.9996799826622009f,-old_input)+pitched[c];
  channel.pitch_feedback=channel.dc_output;
 }
 float second_input[2];
 for(unsigned c=0;c<2;++c)second_input[c]=(excite[c]+pitched[c])*voice_mix;
 b.main[0][first_read]=second_input[0];b.main[1][first_read]=second_input[1];
 float second_chorus[2];
 for(unsigned c=0;c<2;++c)second_chorus[c]=chorus_read(b.main[c],float(first_read)+chorus_offset[c],second_input[c],c);
 const uint32_t second_write=(first_read-725)&32767,second_tap=(second_write-10000)&32767,second_read=(second_tap-5000)&32767;
 float second_sum[2];
 for(unsigned c=0;c<2;++c) {
  auto& channel=s.channel[c];
  b.main[c][second_write]=std::fma(1.f-p.freeze,second_chorus[c],result.feedback*channel.second_carry);
  const float tail=b.main[c][second_read];channel.second_carry=tail;
  const float tap_sample=b.main[c][second_tap];float tap=c==0?tap_sample:tail;if(p.spread==0)tap=(tail+tap_sample)*voice_mix;
  second_sum[c]=tap+second_chorus[c];
 }
 for(unsigned c=0;c<2;++c) {
  const float dry_path=(first[c]+pitched[c])*voice_mix;
  const float difference=std::fma(-second_sum[c],voice_mix,dry_path);
  const float mixed=std::fma(second_sum[c],voice_mix,s.pitch_path_fade*difference);
  result.output[c]=soft_output(mixed);
 }
}
extern "C" uint32_t readable_swell_state_size(){return sizeof(SwellState);}extern "C" uint32_t readable_swell_channel_size(){return sizeof(SwellChannelState);}extern "C" uint32_t readable_swell_parameters_size(){return sizeof(SwellParameters);}extern "C" uint32_t readable_swell_buffers_size(){return sizeof(SwellBuffers);}extern "C" uint32_t readable_swell_frame_size(){return sizeof(SwellFrame);}
extern "C" int readable_swell_reset(SwellState* s,const SwellBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;swell_reset(*s,*b);return 0;}
extern "C" int readable_swell_mode_initialize(SwellState* s,const SwellBuffers* b){if(!s||!b||!buffers_valid(*b))return -1;swell_mode_initialize(*s,*b);return 0;}
extern "C" int readable_swell_process(SwellState* s,const SwellBuffers* b,const float* in,const SwellParameters* p,SwellFrame* f){if(!s||!b||!p||!f||!buffers_valid(*b)||!valid(*s,in,*p))return -1;const float input[2]={in[0],in[1]};swell_process(*s,*b,input,*p,*f);return 0;}
extern "C" int readable_swell_process_block(SwellState* s,const SwellBuffers* b,const float* input,const SwellParameters* varying,const SwellParameters* constant,float* output,uint32_t frames){for(uint32_t n=0;n<frames;++n){if(!input||!output||(!varying&&!constant))return -1;SwellFrame f;int rc=readable_swell_process(s,b,input+2*n,varying?varying+n:constant,&f);if(rc)return rc;output[2*n]=f.output[0];output[2*n+1]=f.output[1];}return 0;}
