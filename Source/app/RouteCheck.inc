 void routeCheck(){
  constexpr int count=48000*3;std::array<AudioBuffer<float>,3> rendered;
  auto initial=processor.snapshot();initial.panel.selectMode(0,0);initial.panel.selectMode(1,10);initial.panel.setModify(1,64);initial.panel.frame[11]=1;initial.panel.frame[2]=254;initial.panel.frame[3]=128;initial.panel.frame[5]=254;initial.panel.frame[9]=uint8_t((initial.panel.frame[9]&~12u)|8u);initial.panel.extended[2]=128;initial.panel.extended[4]=0;initial.panel.setSpread(2);initial.inputDB=0;initial.outputDB=-12;initial.flags=0;
  AudioBuffer<float> input(2,count);for(int i=0;i<count;++i){const float t=float(i)/48000.f;input.setSample(0,i,.04f*std::sin(2.f*3.14159265358979323846f*220.f*t)+.008f*std::sin(2.f*3.14159265358979323846f*331.f*t));input.setSample(1,i,-.03f*std::cos(2.f*3.14159265358979323846f*419.f*t));}
  bool ok=true;constexpr int chunks[]={1,7,31,32,33,257,511,512};
  for(unsigned pass=0;pass<3;++pass){
   ok&=processor.restoreSnapshot(initial);prepare(48000,512);liveForAudio=true;misoForAudio=pass!=0;muted=false;
   rendered[pass].setSize(2,count);unsigned block=0;
   for(int at=0;at<count;){const int n=jmin(chunks[block++%8],count-at);const float* in[]={input.getReadPointer(0,at),pass==0?input.getReadPointer(0,at):input.getReadPointer(1,at)};float*out[]={rendered[pass].getWritePointer(0,at),rendered[pass].getWritePointer(1,at)};AudioIODeviceCallbackContext context{};audioDeviceIOCallbackWithContext(in,pass==1?1:2,out,2,n,context);at+=n;}
   ok&=processor.failure()==0;
  }
  double maximumDifference=0,stereoDifference=0,peak[2]={};bool finite=true;
  for(int c=0;c<2;++c)for(int i=0;i<count;++i){const float a=rendered[0].getSample(c,i);for(unsigned pass=1;pass<3;++pass)maximumDifference=std::max(maximumDifference,std::abs(double(a)-rendered[pass].getSample(c,i)));finite&=std::isfinite(a);peak[c]=std::max(peak[c],std::abs(double(a)));if(c==0)stereoDifference=std::max(stereoDifference,std::abs(double(a)-rendered[0].getSample(1,i)));}
  const auto mono2=lf_live::plan(3,2),stereo12=lf_live::plan(2,1),mono30=lf_live::plan(3,30),mono31=lf_live::plan(3,31);
  ok&=mono2.first==1&&mono2.count==1&&stereo12.first==0&&stereo12.count==2&&lf_live::fits(mono30,30,1,32)&&!lf_live::fits(mono31,30,1,32)&&!lf_live::plan(3,0).valid&&lf_live::pedalReturnLoop(lf_live::plan(3,9),5)&&lf_live::pedalReturnLoop(lf_live::plan(3,10),5)&&lf_live::pedalReturnLoop(lf_live::plan(2,5),5)&&!lf_live::pedalReturnLoop(mono2,1);
  float a=1,b=1;lf_live::read(nullptr,0,0,true,a,b);ok&=a==0&&b==0;
  auto result=makeResult(ok&&finite&&maximumDifference==0&&stereoDifference>1e-7&&peak[0]>0&&peak[1]>0&&!audioEverOpened&&!midiEverOpened);
  result->setProperty("actual_standalone_callback_exercised",true);result->setProperty("MISO_matches_duplicated_stereo_max_difference",maximumDifference);result->setProperty("stereo_output_left_right_max_difference",stereoDifference);result->setProperty("left_peak",peak[0]);result->setProperty("right_peak",peak[1]);result->setProperty("all_finite",finite);result->setProperty("frames_per_case",count);result->setProperty("cases",3);result->setProperty("input2_selection_and_invalid_channel_guards",ok);
  options.routingCheck.getParentDirectory().createDirectory();const bool written=options.routingCheck.replaceWithText(JSON::toString(var(result.get())));if(!written||!bool(result->getProperty("passed")))JUCEApplication::getInstance()->setApplicationReturnValue(1);JUCEApplication::getInstance()->systemRequestedQuit();
 }
