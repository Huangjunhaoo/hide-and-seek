#pragma once
#include "PluginProcessor.hpp"
#include "ParameterDescriptions.hpp"
#include "DesignStyle.hpp"
#include "RampPanel.hpp"
#include "BinaryData.h"
namespace lf_plugin {
class KnobEditor final:public juce::AudioProcessorEditor,private juce::Timer {
 struct Dial final:juce::Component {
  Processor&owner;Parameter id;juce::RangedAudioParameter&parameter;bool gain;
  juce::Slider slider;juce::Label title;
  bool dragging=false,updating=false;juce::String previousText,previousTip;
  std::unique_ptr<juce::ParameterAttachment>attachment;
  Dial(Processor&p,Parameter control,const juce::String&name):owner(p),id(control),parameter(p.parameter(control)),gain(control==InputDB||control==OutputDB){
   addAndMakeVisible(title);addAndMakeVisible(slider);title.setText(name,juce::dontSendNotification);title.setJustificationType(juce::Justification::centred);title.setFont(DesignStyle::font(15.f,true));
   slider.setName(parameter.getName(64));const auto&r=parameter.getNormalisableRange();slider.setRange(gain?r.start:0,gain?r.end:100,.1);slider.setSliderStyle(gain?juce::Slider::LinearHorizontal:juce::Slider::RotaryHorizontalVerticalDrag);if(!gain)slider.setRotaryParameters(juce::MathConstants<float>::pi*1.25f,juce::MathConstants<float>::pi*2.75f,true);slider.setTextBoxStyle(gain?juce::Slider::TextBoxRight:juce::Slider::TextBoxBelow,false,gain?104:94,gain?28:24);slider.setMouseDragSensitivity(230);slider.setDoubleClickReturnValue(true,gain?parameter.convertFrom0to1(parameter.getDefaultValue()):100.*parameter.getDefaultValue());
   slider.textFromValueFunction=[this](double value){return parameter.getText(gain?parameter.convertTo0to1(float(value)):float(value/100.),0);};
   slider.valueFromTextFunction=[this](const juce::String&text){const auto unit=parameter.getValueForText(text);return gain?double(parameter.convertFrom0to1(unit)):100.*unit;};
   attachment=std::make_unique<juce::ParameterAttachment>(parameter,[this](float raw){updating=true;slider.setValue(gain?double(raw):100.*parameter.convertTo0to1(raw),juce::dontSendNotification);updating=false;},nullptr);
   slider.onDragStart=[this]{dragging=true;attachment->beginGesture();};slider.onDragEnd=[this]{attachment->endGesture();dragging=false;};
   slider.onValueChange=[this]{if(updating)return;const auto raw=gain?float(slider.getValue()):parameter.convertFrom0to1(float(slider.getValue()/100.));if(dragging)attachment->setValueAsPartOfGesture(raw);else attachment->setValueAsCompleteGesture(raw);};
   attachment->sendInitialUpdate();
  }
  void resized()override{const bool small=gain||getHeight()<150;title.setFont(DesignStyle::font(small?18.f:20.5f));title.setJustificationType(gain?juce::Justification::centredLeft:juce::Justification::centred);title.setBounds(0,0,getWidth(),21);if(gain)slider.setBounds(0,25,getWidth(),38);else slider.setBounds(0,small?21:25,getWidth(),getHeight()-(small?21:25));}
  void updateContext(const Snapshot&state,double bpm){
   bool editing=false;for(auto*c:slider.getChildren())if(auto*l=dynamic_cast<juce::Label*>(c))editing|=l->isBeingEdited();
   const float displayed=owner.displayedKnobUnit(id);
   if(!gain&&!dragging&&!editing){updating=true;slider.setValue(100.*displayed,juce::dontSendNotification);updating=false;}
   const auto text=parameter.getText(gain?parameter.getValue():displayed,0);if(!editing&&text!=previousText){previousText=text;slider.updateText();}
   auto tip=parameterTooltip(state,id,parameter.getValue(),bpm);
   if(tip.isEmpty())tip=(id==InputDB||id==OutputDB)?"Gain":(id==MasterWet?"Wet":(id==LeftEQ||id==RightEQ?"EQ":parameter.getName(64)));
   if(tip!=previousTip){previousTip=tip;slider.setTooltip(tip);title.setTooltip(tip);}
  }
 };
 struct BeatButton final:juce::TextButton,private juce::Timer{
  Processor&owner;bool lit=false;
  explicit BeatButton(Processor&p):TextButton("SYNC"),owner(p){getProperties().set("beatLed",true);onStateChange=[this]{refresh();};startTimerHz(60);}
  ~BeatButton()override{stopTimer();}
  void refresh(){const bool next=getToggleState()&&owner.syncIndicatorLit();if(next!=lit){lit=next;getProperties().set("beatLit",lit);repaint();}}
  void timerCallback()override{refresh();}
 };
 DesignStyle style;juce::TooltipWindow tooltip{this,450};Processor&p;bool standalone;
 std::unique_ptr<juce::Drawable>logo;
 std::array<std::unique_ptr<Dial>,15>dials;
 std::array<juce::ComboBox,2>modes,types;
 std::array<juce::TextButton,2>enabled,holds;
 juce::ComboBox route,preset,spread;
 juce::TextButton io{"I/O"},rampMenu{"RAMP"},mute{"MUTE"},killDry{"KILL DRY"},trails{"TRAILS"},load{"LOAD"},save{"SAVE"};
 std::unique_ptr<RampPanel>rampPanel;
 std::unique_ptr<juce::CallOutBox>rampPopup;
 BeatButton sync;
 juce::TextEditor presetName;juce::String lastLoadedName;juce::Label routeLabel,spreadLabel;
 std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>>comboAttachments;
 std::vector<std::unique_ptr<juce::ButtonParameterAttachment>>buttonAttachments;
 std::function<void()>onIO;std::function<void(bool)>onMute;
 uint64_t bankRevision=~uint64_t(0),selectionRevision=~uint64_t(0);unsigned savedTicks=0;
 juce::Rectangle<int>leftBox,rightBox;
 void attach(juce::ComboBox&box,Parameter id){addAndMakeVisible(box);comboAttachments.push_back(std::make_unique<juce::ComboBoxParameterAttachment>(p.parameter(id),box,nullptr));}
 void attach(juce::TextButton&button,Parameter id){button.setClickingTogglesState(true);addAndMakeVisible(button);buttonAttachments.push_back(std::make_unique<juce::ButtonParameterAttachment>(p.parameter(id),button,nullptr));}
 int selected()const noexcept{return juce::jmax(0,preset.getSelectedId()-1);}
 void updateName(){lastLoadedName=p.hasProgram(selected())?p.getProgramName(selected()):juce::String();presetName.setText(lastLoadedName,false);}
 void refreshNames(){const int pc=selected();preset.clear(juce::dontSendNotification);for(int n=0;n<128;++n)preset.addItem("PC "+juce::String(n).paddedLeft('0',3)+(p.hasProgram(n)?"  "+p.getProgramName(n):juce::String()),n+1);preset.setSelectedId(pc+1,juce::dontSendNotification);bankRevision=p.programRevision();if(presetName.getText()==lastLoadedName)updateName();}
 void timerCallback()override{
  if(bankRevision!=p.programRevision())refreshNames();
  if(selectionRevision!=p.programSelectionRevision()){selectionRevision=p.programSelectionRevision();preset.setSelectedId(p.selectedProgramNumber()+1,juce::dontSendNotification);updateName();}
  const auto state=p.snapshot();for(unsigned slot=0;slot<2;++slot)types[slot].setVisible(mode(state.panel,slot)==9);
  for(auto&dial:dials)dial->updateContext(state,p.synchronizedBPM());
  if(!standalone)mute.setToggleState(p.isOutputMuted(),juce::dontSendNotification);
  if(savedTicks&&!--savedTicks)save.setButtonText("SAVE");
 }
public:
 static constexpr int preferredWidth=764,preferredHeight=532;
 explicit KnobEditor(Processor&processor,bool inStandalone=false):AudioProcessorEditor(processor),p(processor),standalone(inStandalone),sync(processor){
  setLookAndFeel(&style);tooltip.setLookAndFeel(&style);tooltip.setOpaque(false);
  for(int i=0;i<BinaryData::namedResourceListSize;++i)if(juce::String(BinaryData::originalFilenames[i]).contains("wordmark")){int size=0;if(auto*data=BinaryData::getNamedResource(BinaryData::namedResourceList[i],size))logo=juce::Drawable::createFromImageData(data,size);break;}
  constexpr const char*names[]={"1A Slow-verb","1B Useful Ambience","2A Orchestral Swell","2B Pitch Repeater","3A Pinging Phaser","3B Spectral Modulator","4A Tape Echo","4B Grain Tumbler","5A Impulse Synthesizer","5B Sympathetic Resonator","6A Ensemble Expander","6B Gen Lite"};
  for(unsigned slot=0;slot<2;++slot){
   for(int i=0;i<12;++i)modes[slot].addItem(names[i],i+1);types[slot].addItemList({"Hybrid","Clean","Clipped"},1);enabled[slot].setButtonText("ON");holds[slot].setButtonText("HOLD");
   attach(modes[slot],slot?RightMode:LeftMode);attach(types[slot],slot?RightResonatorType:LeftResonatorType);attach(enabled[slot],slot?RightOn:LeftOn);attach(holds[slot],slot?RightHold:LeftHold);
   modes[slot].setColour(juce::ComboBox::backgroundColourId,DesignStyle::ink());modes[slot].setColour(juce::ComboBox::textColourId,DesignStyle::paper());
   enabled[slot].setTooltip("On");holds[slot].setTooltip("Hold");
  }
  constexpr Parameter ids[]={LeftTime,LeftModify,LeftAlt,LeftEQ,RightTime,RightModify,RightAlt,RightEQ,Mix,Blend,Glue,Spill,MasterWet,InputDB,OutputDB};const char*labels[]={"TIME","MODIFY","ALT","EQ","TIME","MODIFY","ALT","EQ","MIX","BLEND","GLUE","SPILL","MASTER WET","IN GAIN","OUT GAIN"};
  for(unsigned i=0;i<15;++i){dials[i]=std::make_unique<Dial>(p,ids[i],labels[i]);addAndMakeVisible(*dials[i]);auto&slider=dials[i]->slider;slider.setLookAndFeel(&style);slider.setColour(juce::Slider::textBoxTextColourId,DesignStyle::ink());slider.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);slider.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);}
  route.addItemList({"Left to Right","Parallel","Right to Left"},1);attach(route,Route);spread.addItemList({"Off","Left","Both","Right"},1);attach(spread,Spread);attach(sync,Sync);attach(killDry,KillDry);attach(trails,Trails);killDry.setTooltip("Dry");
  for(auto*c:std::array<juce::Component*,9>{&preset,&presetName,&load,&save,&mute,&io,&rampMenu,&routeLabel,&spreadLabel})addAndMakeVisible(c);
  rampMenu.getProperties().set("menuEntry",true);rampMenu.setTooltip("Ramp");rampMenu.onClick=[this]{openRampMenu();};
  preset.setName("Preset PC slot");presetName.setName("Preset name");presetName.setFont(DesignStyle::font(19.f));presetName.setTextToShowWhenEmpty("Preset name",DesignStyle::ink().withAlpha(.45f));presetName.setInputRestrictions(64);preset.onChange=[this]{updateName();};
  for(auto*b:{&load,&save})b->getProperties().set("primary",true);
  preset.setColour(juce::ComboBox::backgroundColourId,DesignStyle::ink());preset.setColour(juce::ComboBox::textColourId,DesignStyle::paper());
  load.onClick=[this]{p.setCurrentProgram(selected());updateName();};save.onClick=[this]{if(p.saveProgram(selected(),presetName.getText())){refreshNames();presetName.setText(p.getProgramName(selected()),false);save.setButtonText("SAVED");savedTicks=30;}else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Preset",p.programError());};
  mute.setVisible(false);mute.setClickingTogglesState(true);mute.onClick=[this]{if(onMute)onMute(mute.getToggleState());else p.setOutputMuted(mute.getToggleState());};mute.setTooltip("Mute");
  io.getProperties().set("entry",true);io.onClick=[this]{tooltip.hideTip();if(onIO)onIO();else{juce::PopupMenu menu;menu.addSectionHeader("I/O");menu.addItem(1,"MUTE",true,p.isOutputMuted());menu.addItem(2,"Audio / MIDI: host",false);juce::Component::SafePointer<KnobEditor>safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&io),[safe](int result){if(safe&&result==1)safe->p.setOutputMuted(!safe->p.isOutputMuted());});}};io.setTooltip("Connections");
  sync.setTooltip("Sync");
  trails.setTooltip("Trails");
  routeLabel.setText("ROUTING",juce::dontSendNotification);spreadLabel.setText("SPREAD",juce::dontSendNotification);for(auto*l:{&routeLabel,&spreadLabel})l->setFont(DesignStyle::font(18.f));
  refreshNames();timerCallback();setSize(preferredWidth,preferredHeight);startTimerHz(30);
 }
 ~KnobEditor()override{stopTimer();rampPopup.reset();rampPanel.reset();tooltip.setLookAndFeel(nullptr);setLookAndFeel(nullptr);}
 void openRampMenu(){
  tooltip.hideTip();if(rampPopup&&rampPopup->isVisible()){rampPopup->dismiss();return;}
  rampPopup.reset();rampPanel=std::make_unique<RampPanel>(p);
  rampPopup=std::make_unique<juce::CallOutBox>(*rampPanel,getLocalArea(&rampMenu,rampMenu.getLocalBounds()),this);
  rampPopup->setLookAndFeel(&style);rampPopup->enterModalState(true,nullptr,false);
 }
 double displayedKnobForTest(unsigned index)const{return dials[index]->slider.getValue()/100.;}
 void setStandaloneCallbacks(std::function<void()>openIO,std::function<void(bool)>setMute){onIO=std::move(openIO);onMute=std::move(setMute);}
 void hideTooltip(){tooltip.hideTip();}
 void setMuteState(bool state){mute.setToggleState(state,juce::dontSendNotification);}
 juce::Rectangle<int>ioAnchor()const{return getLocalArea(&io,io.getLocalBounds());}
 void updateDisplayForTest(){timerCallback();}
 juce::var checkParameterDetails(){
  auto*d=new juce::DynamicObject;const bool isolated=juce::SystemStats::getEnvironmentVariable("LF_RESEARCH_PROGRAMS_DIR",{}).isNotEmpty();if(!isolated){d->setProperty("passed",false);return d;}
  modes[0].setSelectedId(1,juce::sendNotificationSync);modes[1].setSelectedId(7,juce::sendNotificationSync);p.parameter(Sync).setValueNotifyingHost(1.f);dials[4]->slider.setValue(49,juce::sendNotificationSync);timerCallback();
  const auto text=dials[4]->parameter.getText(dials[4]->parameter.getValue(),0),left=dials[0]->parameter.getText(dials[0]->parameter.getValue(),0);auto tip=dials[0]->slider.getTooltip();
  bool all=true;juce::Array<juce::var>rows;for(unsigned slot=0;slot<2;++slot)for(unsigned m=0;m<12;++m){auto state=p.snapshot();state.panel.selectMode(slot,m);for(unsigned role=0;role<3;++role){auto id=Parameter((slot?RightTime:LeftTime)+role);const auto t=parameterTooltip(state,id,.5f,p.synchronizedBPM());all&=t.isNotEmpty()&&!t.containsAnyOf(" \n\r\t%0123456789");rows.add(t);}}
  const auto syncBounds=sync.getBounds();sync.setToggleState(false,juce::sendNotificationSync);const bool offRestored=get(p.snapshot(),Sync)<.5f;sync.setToggleState(true,juce::sendNotificationSync);const bool noShift=sync.getBounds()==syncBounds;p.observeIndicatorStart();sync.refresh();
  const auto weighted=[](const juce::Font&f){const auto name=f.getTypefaceStyle();return name=="Medium"||name=="Demi Bold";};bool colour=true,weight=true;for(auto&dial:dials){weight&=weighted(dial->title.getFont());bool found=false;for(auto*c:dial->slider.getChildren())if(auto*l=dynamic_cast<juce::Label*>(c)){found=true;weight&=weighted(l->getFont());colour&=l->findColour(juce::Label::textColourId)==DesignStyle::ink();}colour&=found;}
  tooltip.displayTip(dials[0]->localPointToGlobal(juce::Point<int>{30,65}),tip);d->setProperty("passed",all&&colour&&weight&&offRestored&&noShift&&text.containsChar('/')&&left.containsChar('%')&&tip=="Size");d->setProperty("all_72_algorithm_role_tips_single_word",all);d->setProperty("window_width",getWidth());d->setProperty("window_height",getHeight());d->setProperty("time_readout",text);d->setProperty("non_timing_readout",left);d->setProperty("visible_tooltip",tip);d->setProperty("readouts_dark_green",colour);d->setProperty("dial_text_medium_or_semibold",weight);d->setProperty("Sync_LED_diameter_px",12.*getWidth()/1024.);d->setProperty("Sync_same_click_bounds",noShift);d->setProperty("Sync_off_button_restored",offRestored);d->setProperty("button_font_style",style.getTextButtonFont(enabled[0],34).getTypefaceStyle());d->setProperty("physical_mouse_acceptance",false);d->setProperty("tips",rows);return d;
 }
 void captureSyncOffForTest(const juce::File&file){if(juce::SystemStats::getEnvironmentVariable("LF_RESEARCH_PROGRAMS_DIR",{}).isEmpty())return;const bool on=sync.getToggleState();sync.setToggleState(false,juce::sendNotificationSync);timerCallback();auto out=file.createOutputStream();if(out){out->setPosition(0);out->truncate();juce::PNGImageFormat{}.writeImageToStream(createComponentSnapshot(getLocalBounds()),*out);}sync.setToggleState(on,juce::sendNotificationSync);timerCallback();sync.refresh();}
 bool valuesMatch()const{
  constexpr Parameter ids[]={LeftTime,LeftModify,LeftAlt,LeftEQ,RightTime,RightModify,RightAlt,RightEQ,Mix,Blend,Glue,Spill,MasterWet,InputDB,OutputDB};
  for(unsigned i=0;i<15;++i){const double value=dials[i]->gain?p.parameter(ids[i]).convertTo0to1(float(dials[i]->slider.getValue())):dials[i]->slider.getValue()/100.;if(std::abs(value-p.parameter(ids[i]).getValue())>.002)return false;}
  for(unsigned i=0;i<2;++i)if(modes[i].getSelectedId()!=1+int(get(p.snapshot(),i?RightMode:LeftMode)))return false;
  return true;
 }
 juce::var checkUserControls(){
  auto*d=new juce::DynamicObject;bool ok=juce::SystemStats::getEnvironmentVariable("LF_RESEARCH_PROGRAMS_DIR",{}).isNotEmpty();if(!ok){d->setProperty("passed",false);return d;}
  unsigned occupied=0;for(int n=0;n<128;++n)occupied+=p.hasProgram(n);ok&=occupied==0;
  modes[0].setSelectedId(10,juce::sendNotificationSync);modes[1].setSelectedId(10,juce::sendNotificationSync);
  constexpr double values[]={49,35,49,49,38,62,38,55,50,50,0,0,49,6,-12};for(unsigned i=0;i<15;++i)dials[i]->slider.setValue(values[i],juce::sendNotificationSync);
  bool pinned=true;for(unsigned slot=0;slot<2;++slot)for(int value=0;value<=100;++value){dials[slot*4+1]->slider.setValue(value,juce::sendNotificationSync);pinned&=mode(p.snapshot().panel,slot)==9;}
  dials[1]->slider.setValue(35,juce::sendNotificationSync);dials[5]->slider.setValue(62,juce::sendNotificationSync);spread.setSelectedId(3,juce::sendNotificationSync);p.parameter(KillDry).setValueNotifyingHost(1.f);
  p.parameter(Sync).setValueNotifyingHost(1.f);p.parameter(Trails).setValueNotifyingHost(1.f);
  const auto target=encode(p.snapshot());preset.setSelectedId(128,juce::sendNotificationSync);presetName.setText(juce::String::fromUTF8("我的音色 beta"),false);save.onClick();Snapshot saved;ProgramBank verify;const bool savedOK=verify.read(127,saved)&&encode(saved)==target&&verify.name(127)==juce::String::fromUTF8("我的音色 beta");ok&=savedOK&&pinned;
  dials[8]->slider.setValue(17,juce::sendNotificationSync);const bool edited=p.isProgramEdited();load.onClick();const bool loaded=encode(p.snapshot())==target;ok&=edited&&loaded;
  preset.setSelectedId(127,juce::sendNotificationSync);load.onClick();const bool emptyKept=encode(p.snapshot())==target;ok&=emptyKept;preset.setSelectedId(128,juce::sendNotificationSync);load.onClick();
  bool within=true;for(auto*c:getChildren())if(c!=&tooltip&&c->isVisible())within&=getLocalBounds().toFloat().expanded(.1f).contains(getLocalArea(c,c->getLocalBounds()).toFloat());d->setProperty("all_controls_within_compact_window",within);
  bool equal=true;for(unsigned i=9;i<13;++i)equal&=dials[i]->getLocalBounds()==dials[8]->getLocalBounds();
  d->setProperty("passed",ok&&equal&&within);d->setProperty("all_128_initially_empty",occupied==0);d->setProperty("rotary_controls_exercised",13);d->setProperty("gain_faders_exercised",2);d->setProperty("gain_readouts_dB",dials[13]->parameter.getText(dials[13]->parameter.getValue(),0).contains("dB")&&dials[14]->parameter.getText(dials[14]->parameter.getValue(),0).contains("dB"));d->setProperty("Kill_Dry_stored_in_preset",get(p.snapshot(),KillDry)>=.5f);d->setProperty("Modify_pinned",pinned);d->setProperty("lower_five_equal_size",equal);d->setProperty("Save_callback_saved_PC127",savedOK);d->setProperty("Unicode_name_preserved",savedOK);d->setProperty("edited_state_detected",edited);d->setProperty("Load_callback_restored_exact_native_state",loaded);d->setProperty("empty_PC126_kept_sound",emptyKept);d->setProperty("physical_mouse_or_DAW_acceptance",false);return d;
 }
 void paint(juce::Graphics&g)override{
  g.addTransform(juce::AffineTransform::scale(float(getWidth())/1024.f));g.fillAll(DesignStyle::paper());
  if(logo)logo->drawWithin(g,{28,18,210,48},juce::RectanglePlacement::centred,1.f);g.setColour(DesignStyle::ink());g.drawLine(251,25,251,59,1.5f);g.setFont(DesignStyle::font(26.f,true));g.drawText("Hide&Seek V2",272,25,400,40,juce::Justification::centredLeft);
  g.setColour(DesignStyle::ink().withAlpha(.17f));g.drawLine(28,87,996,87,1.3f);
  for(auto box:{leftBox,rightBox}){g.setColour(juce::Colour(0xffe4eadd));g.fillRoundedRectangle(box.toFloat(),5.f);}
  g.setColour(juce::Colour(0xffe8ece2));g.fillRoundedRectangle(19,488,986,218,5.f);
  g.setColour(DesignStyle::ink());g.setFont(DesignStyle::font(21.f,true));g.drawText("LEFT",leftBox.getX()+18,leftBox.getY()+16,70,31,juce::Justification::centredLeft);g.drawText("RIGHT",rightBox.getX()+18,rightBox.getY()+16,70,31,juce::Justification::centredLeft);
 }
 void resized()override{
  const int width=1024;io.setBounds(width-133,28,104,37);rampMenu.setBounds(752,28,112,37);
  preset.setBounds(28,112,165,37);load.setBounds(width-223,112,92,37);save.setBounds(width-113,112,84,37);presetName.setBounds(211,113,width-452,35);
  const int sw=(width-54)/2;leftBox={18,174,sw,294};rightBox={36+sw,174,sw,294};
  for(unsigned slot=0;slot<2;++slot){const auto box=slot?rightBox:leftBox;enabled[slot].setBounds(box.getX()+91,box.getY()+16,76,34);holds[slot].setBounds(box.getX()+180,box.getY()+16,78,34);types[slot].setBounds(box.getRight()-138,box.getY()+16,122,34);modes[slot].setBounds(box.getX()+18,box.getY()+62,box.getWidth()-36,37);const int cell=(box.getWidth()-16)/4;for(unsigned i=0;i<4;++i)dials[slot*4+i]->setBounds(box.getX()+8+int(i)*cell,box.getY()+116,cell,160);}
  routeLabel.setBounds(38,500,89,31);route.setBounds(132,500,187,31);spreadLabel.setBounds(347,500,80,31);spread.setBounds(430,500,182,31);killDry.setBounds(648,500,124,31);sync.setBounds(786,500,84,31);trails.setBounds(884,500,112,31);
  constexpr int cell=125;for(unsigned i=0;i<5;++i)dials[8+i]->setBounds(28+int(i)*cell,550,cell,146);
  dials[13]->setBounds(676,550,320,64);dials[14]->setBounds(676,623,320,64);
  const auto transform=juce::AffineTransform::scale(float(getWidth())/1024.f);for(auto*c:getChildren())if(c!=&tooltip&&c!=rampPopup.get())c->setTransform(transform);
 }
};
}
