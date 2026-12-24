#include "readable_impulse.hpp"
#include <cmath>
#include <cstring>
#include <climits>
static_assert(sizeof(ImpulseVoice)==124&&sizeof(ImpulseState)==580&&sizeof(ImpulseParameters)==40&&sizeof(ImpulseFrame)==32);
namespace {
float root(float x,const ImpulseMath& math){return math.sqrt_fn?math.sqrt_fn(x):std::sqrt(x);}
float ramp(float& value,float step){value=value+step;if(value<=0.f)value=0.f;else if(value>=1.f)value=1.f;return value;}
float shaped(float& value,float step,float maximum){float x=ramp(value,step);if(x==0.f)return 0.f;if(x==1.f)return maximum;return ((x*x)*maximum)*std::fma(-x,2.f,3.f);}
void detector_step(ImpulseRms& d,float* ring,float input,const ImpulseMath& math){
 float square=input*input;d.sum=(square+d.sum)-ring[d.index];ring[d.index]=square;
 d.rms=root(std::fmax(d.inverse_length*d.sum,0.f),math);d.index=(d.index+1)%d.length;
 if(d.average>d.rms*1.1f)d.falling=1.f;if(d.average<d.rms)d.falling=0.f;
 d.average=std::fma(d.rms-d.average,.001f,d.average);
}
float glide_step(ImpulseGlide& g,float target,float factor){
 float difference=target-g.current;
 if(std::fabs(difference)<=0.f){g.current=target;g.target=target;g.previous_target=target;g.step=0.f;return target;}
 if(g.previous_target!=target){g.previous_target=target;g.target=target;g.step=factor*difference;}
 float value=g.step+g.current;g.current=value;
 if((g.step>0.f&&value>g.target)||(g.step<0.f&&value<g.target))g.current=g.target;
 return g.current;
}
float nonlinear(float h[3],float previous,float amount){float value=previous+h[0];float old=h[1];h[1]=value;float product=(value<0.f?-amount:amount)*value;h[0]=-product;return product+old;}
float limit_gain(ImpulseLimiter& e,float input,const ImpulseMath& math){
 float delta=std::fma(input,input,-e.energy);e.energy=std::fma(delta,.001f,e.energy);float level=root(e.energy,math);float goal=1.f;
 if(e.threshold<level)goal=std::fma(e.slope,level-e.threshold,e.threshold)/level;
 float coefficient=e.gain>goal?.005f:.001f;e.gain=std::fma(goal-e.gain,coefficient,e.gain);return e.gain;
}
int32_t q31(float x){float scaled=std::ldexp(x,31);if(std::isnan(scaled))return 0;if(scaled>=2147483648.f)return INT32_MAX;if(scaled< -2147483648.f)return INT32_MIN;return static_cast<int32_t>(scaled);}
void write_split(int16_t* ring,uint32_t i,float x){uint32_t word=static_cast<uint32_t>(q31(x));ring[i]=static_cast<int16_t>(word);ring[i+32768]=static_cast<int16_t>(word>>16);}
float read_split(const int16_t* ring,uint32_t i){uint32_t word=static_cast<uint16_t>(ring[i])|(static_cast<uint32_t>(static_cast<uint16_t>(ring[i+32768]))<<16);int32_t signed_word;std::memcpy(&signed_word,&word,4);return static_cast<float>(signed_word);}
float interpolate6(const int16_t* ring,uint32_t i,float x){
 float y0=read_split(ring,i),yp3=read_split(ring,(i+3)&32767),ym1=read_split(ring,(i-1)&32767),ym2=read_split(ring,(i-2)&32767),yp1=read_split(ring,(i+1)&32767),yp2=read_split(ring,(i+2)&32767);
 float fifth=std::fma(-y0,10.f,yp3);fifth=std::fma(ym1,5.f,fifth);fifth=std::fma(yp1,10.f,fifth);fifth=fifth-ym2;fifth=std::fma(-yp2,5.f,fifth);fifth=fifth*.008333333767950535f;
 float fourth=yp2+ym2;fourth=std::fma(y0,6.f,fourth);fourth=std::fma(-ym1,4.f,fourth);fourth=std::fma(-yp1,4.f,fourth);
 float third=std::fma(y0,3.f,yp2);third=third-ym1;third=std::fma(-yp1,3.f,third);
 float value=fifth*x;value=std::fma(fourth,.0416666679084301f,value);value=value*x;value=std::fma(third,.1666666716337204f,value);value=value*x;
 float second=yp1+ym1;second=std::fma(-y0,2.f,second);value=std::fma(second,.5f,value);value=value*x;value=std::fma(yp1-ym1,.5f,value);value=std::fma(value,x,y0);return value*0x1p-31f;
}
bool buffers_valid(const ImpulseBuffers* b){return b&&b->delay[0]&&b->delay[1]&&b->rms[0]&&b->rms[1]&&b->diffusion[0]&&b->diffusion[1];}
bool parameters_valid(const ImpulseParameters* p){if(!p)return false;const float* v=&p->texture;for(unsigned i=0;i<9;++i)if(!std::isfinite(v[i]))return false;return p->texture>=0&&p->texture<=1&&p->attack_release_amount>=0&&p->attack_release_amount<=1&&p->portamento_amount>=0&&p->portamento_amount<=1&&p->inverse_attack_release>=0&&p->inverse_attack_release<=1&&p->inverse_portamento>=0&&p->inverse_portamento<=1&&p->common_slew>=0&&p->common_slew<=1&&p->freeze_mix>=0&&p->freeze_mix<=1&&p->analysis_enable>=0&&p->analysis_enable<=1&&p->input_level>=0&&p->input_level<=50&&p->spread<=1;}
bool valid(const ImpulseState* s,const ImpulseBuffers* b,const ImpulseAnalysis* a,const float* input,const ImpulseParameters* p){
 if(!s||!buffers_valid(b)||!a||!input||!parameters_valid(p)||!std::isfinite(input[0])||!std::isfinite(input[1]))return false;
 for(auto& d:s->detector)if(d.length!=2048||d.index>=2048)return false;
 for(unsigned i=0;i<4;++i)if(!std::isfinite(a->activity[i])||!std::isfinite(a->target_delay[i])||a->target_delay[i]<0||a->target_delay[i]>32767||!std::isfinite(s->voice[i].delay.current)||std::fabs(s->voice[i].delay.current)>32767)return false;
 return true;
}
}
void impulse_mode8_initialize_owned(ImpulseState& s,const ImpulseBuffers& b){
 for(auto& v:s.voice){v.input_fade=0;v.excitation_ramp[0]=v.excitation_ramp[1]=0;v.observed_delay=1;v.observed_target=1024;
  for(unsigned ch=0;ch<2;++ch){v.nonlinear_history[ch][0]=v.nonlinear_history[ch][1]=0;v.mode_filter[ch][0]=v.mode_filter[ch][1]=0;v.limiter[ch]={.95f,1.f,1.f,1.f,0.f};}}
 s.diffusion_motion[0]=0;s.diffusion_motion[1]=1;
 for(unsigned ch=0;ch<2;++ch){s.output_dc[ch][0]=s.output_dc[ch][1]=0;float average=s.detector[ch].average;s.detector[ch]={};s.detector[ch].average=average;std::memset(b.rms[ch],0,2048*sizeof(float));}
}
void impulse_reset(ImpulseState& s,const ImpulseBuffers& b){s={};for(unsigned ch=0;ch<2;++ch){std::memset(b.delay[ch],0,65536*sizeof(int16_t));std::memset(b.diffusion[ch],0,1024*sizeof(float));}impulse_mode8_initialize_owned(s,b);}
void impulse_process(ImpulseState& s,const ImpulseBuffers& b,ImpulseAnalysis& analysis,uint32_t write_index,const float input[2],const ImpulseParameters& p,ImpulseFrame& out,const ImpulseMath& math){
 out={};if(p.analysis_enable==0.f){for(float& gate:analysis.activity)gate=0.f;out.activity_cleared=1;}
 for(unsigned ch=0;ch<2;++ch){detector_step(s.detector[ch],b.rms[ch],input[ch],math);out.rms[ch]=s.detector[ch].rms;}
 s.selected_ar=p.attack_release_amount>=.01f?p.inverse_attack_release:.01f;out.selected_ar=s.selected_ar;
 float attack_step=s.detector[0].falling==1.f?std::fmin(p.common_slew,p.inverse_attack_release)*(p.freeze_mix-1.f):s.selected_ar;
 float glide_factor=p.portamento_amount<.01f?1.f:p.inverse_portamento*4.f;out.portamento_factor=glide_factor;
 float texture_square=(p.texture*p.texture)*.2f;float inverse=1.f-p.texture;float shaped_texture=std::fma(-inverse,inverse*inverse,1.f);float maximum=std::fma(shaped_texture,.8f,.2f);
 float injection=std::fma(-p.input_level,.02f,1.f);float motion=std::fma(s.diffusion_motion[1],.00003f,s.diffusion_motion[0]);s.diffusion_motion[0]=motion;s.diffusion_motion[1]=std::fma(-motion,.00003f,s.diffusion_motion[1]);
 float sum[2]{};uint32_t index=write_index&32767;
 for(unsigned j=0;j<4;++j){ImpulseVoice& v=s.voice[j];bool active=analysis.activity[j]==1.f;float step=active?attack_step:-p.common_slew;float coefficient[2]={shaped(v.excitation_ramp[0],step,maximum),shaped(v.excitation_ramp[1],step,maximum)};
  v.observed_target=analysis.target_delay[j];float delay=glide_step(v.delay,analysis.target_delay[j],glide_factor);v.observed_delay=delay;float inputfade=ramp(v.input_fade,active?.01f:-.01f);
  float excitation[2]={inputfade==0.f?0.f:inputfade==1.f?input[0]:input[0]*inputfade,inputfade==0.f?0.f:inputfade==1.f?input[1]:input[1]*inputfade};
  for(unsigned ch=0;ch<2;++ch){float shaped_feedback=nonlinear(v.nonlinear_history[ch],v.feedback_sample[ch],texture_square);float gain=limit_gain(v.limiter[ch],shaped_feedback,math);if(coefficient[ch]!=0.f)excitation[ch]=std::fma(injection*shaped_feedback,gain,excitation[ch]);}
  float delay_fraction=(1.f-delay)+std::trunc(delay);uint32_t read_index=(index-static_cast<int32_t>(delay))&32767;
  for(unsigned ch=0;ch<2;++ch){float write=std::fma(1.f-p.freeze_mix,excitation[ch],p.freeze_mix*v.feedback_sample[ch]);write_split(b.delay[ch],index,write);v.feedback_sample[ch]=interpolate6(b.delay[ch],read_index,delay_fraction);}
  for(unsigned ch=0;ch<2;++ch){float old=v.mode_filter[ch][0];float integrated=std::fma(old,coefficient[ch],v.mode_filter[ch][1]);v.mode_filter[ch][1]=integrated;sum[ch]=sum[ch]+integrated;v.mode_filter[ch][0]=std::fma(v.feedback_sample[ch]-(integrated+old),coefficient[ch],old);}
  index=(index-8192)&32767;
 }
 float delay[2]={std::fma(motion+1.f,511.f,2.f),std::fma(s.diffusion_motion[p.spread]+1.f,511.f,2.f)};
 float dc[2];for(unsigned ch=0;ch<2;++ch){float previous=s.output_dc[ch][0];s.output_dc[ch][0]=sum[ch];dc[ch]=sum[ch]+std::fma(s.output_dc[ch][1],.9996799826622009f,-previous);s.output_dc[ch][1]=dc[ch];}
 uint32_t short_index=write_index&1023;
 for(unsigned ch=0;ch<2;++ch){uint32_t read=(short_index-static_cast<int32_t>(delay[ch]))&1023;float a=b.diffusion[ch][read],next=b.diffusion[ch][(read+1)&1023];b.diffusion[ch][short_index]=dc[ch];out.output[ch]=std::fma(a-next,delay[ch]-std::trunc(delay[ch]),next+dc[ch])*.04453543573617935f;}
}
uint32_t impulse_frontend_process(ImpulseFrontendState& s,const ImpulseFrontendFilter& f,float* ring,float input){
 if(s.ready==1)return 0;s.lowpass=std::fma(input-s.lowpass,.1674034595489502f,s.lowpass);float value=s.lowpass;
 for(unsigned i=0;i<f.stages;++i){float previous=s.memory1[i],previous2=s.memory2[i];float feedback=std::fma(f.feedback1[i],previous,previous2*f.feedback2[i]);float numerator=std::fma(previous,2.f,previous2);value=value+feedback;s.observed_stage[i]=value;s.memory1[i]=value;s.memory2[i]=previous;value=(value+numerator)*f.gain[i];}
 uint32_t emitted=0;float phase=s.resample_phase;
 if(phase<1.f){float h0=s.input_history[0],h1=s.input_history[1],h2=s.input_history[2],h3=s.input_history[3];float cubic=std::fma(h0,-.5f,h1*1.5f);cubic=std::fma(h3,.5f,cubic);cubic=std::fma(-h2,1.5f,cubic);float quadratic=std::fma(h2,2.f,h0);quadratic=std::fma(-h1,2.5f,quadratic);quadratic=std::fma(-h3,.5f,quadratic);float linear=std::fma(h0,-.5f,h2*.5f);float x=0.f;
  do{float previous_phase=phase;float result=std::fma(cubic,x,quadratic);phase=phase+6.9264068603515625f;result=std::fma(result,x,linear);result=std::fma(result,x,h1);ring[s.write_index]=result;s.write_index=(s.write_index+1)&4095;x=x+6.9264068603515625f;++emitted;if(!(previous_phase< -5.9264068603515625f))break;}while(true);
 }
 s.input_history[0]=s.input_history[1];s.input_history[1]=s.input_history[2];s.input_history[2]=s.input_history[3];s.input_history[3]=value;s.resample_phase=phase-1.f;s.ready=1;return emitted;
}
extern "C" {
#define SIZE_API(name,type) uint32_t readable_impulse_##name(){return sizeof(type);}
SIZE_API(state_size,ImpulseState) SIZE_API(voice_size,ImpulseVoice) SIZE_API(parameters_size,ImpulseParameters) SIZE_API(buffers_size,ImpulseBuffers) SIZE_API(frame_size,ImpulseFrame) SIZE_API(analysis_size,ImpulseAnalysis) SIZE_API(frontend_state_size,ImpulseFrontendState) SIZE_API(frontend_filter_size,ImpulseFrontendFilter)
int readable_impulse_reset(ImpulseState* s,const ImpulseBuffers* b){if(!s||!buffers_valid(b))return -1;impulse_reset(*s,*b);return 0;}
int readable_impulse_mode8_initialize_owned(ImpulseState* s,const ImpulseBuffers* b){if(!s||!buffers_valid(b))return -1;impulse_mode8_initialize_owned(*s,*b);return 0;}
int readable_impulse_process(ImpulseState* s,const ImpulseBuffers* b,ImpulseAnalysis* a,uint32_t index,const float* input,const ImpulseParameters* p,ImpulseFrame* out,const ImpulseMath* math){if(!out||!valid(s,b,a,input,p))return -1;impulse_process(*s,*b,*a,index,input,*p,*out,math?*math:ImpulseMath{});return 0;}
int readable_impulse_process_block(ImpulseState* s,const ImpulseBuffers* b,ImpulseAnalysis* a,uint32_t first,const float* input,const ImpulseParameters* each,const ImpulseParameters* constant,float* output,uint32_t frames,const ImpulseMath* math){if(!frames)return 0;if(!s||!b||!a||!input||!output||(!each&&!constant))return -1;for(uint32_t n=0;n<frames;++n){float pair[2]={input[2*n],input[2*n+1]};ImpulseFrame out;int code=readable_impulse_process(s,b,a+n,first+n,pair,each?each+n:constant,&out,math);if(code)return code;output[2*n]=out.output[0];output[2*n+1]=out.output[1];}return 0;}
int readable_impulse_frontend_process(ImpulseFrontendState* s,const ImpulseFrontendFilter* f,float* ring,float input,uint32_t* emitted){if(!s||!f||!ring||!emitted||f->stages>32||s->write_index>=4096||!std::isfinite(input)||!std::isfinite(s->resample_phase)||s->resample_phase< -7.f||s->resample_phase>7.f)return -1;*emitted=impulse_frontend_process(*s,*f,ring,input);return 0;}
}
