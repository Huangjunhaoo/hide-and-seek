#pragma once
#include "PluginProcessor.hpp"
#include "DesignStyle.hpp"
namespace lf_plugin {
class RampPanel final:public juce::Component {
 DesignStyle style;Processor&owner;
 juce::Label title,targetsLabel,sweepLabel,polarityLabel,speedLabel;
 juce::TextButton enable{"ENABLE"},bounce{"BOUNCE"},restart{"RESTART"};
 std::array<juce::TextButton,5>targets;
 juce::ComboBox sweep,polarity;juce::Slider speed;
 std::vector<std::unique_ptr<juce::ButtonParameterAttachment>>buttons;
 std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>>choices;
 std::unique_ptr<juce::SliderParameterAttachment>speedAttachment;
 void button(juce::TextButton&b,Parameter id){addAndMakeVisible(b);b.setClickingTogglesState(true);buttons.push_back(std::make_unique<juce::ButtonParameterAttachment>(owner.parameter(id),b,nullptr));}
 void label(juce::Label&l,const char*text){addAndMakeVisible(l);l.setText(text,juce::dontSendNotification);l.setFont(DesignStyle::font(13.f));}
public:
 explicit RampPanel(Processor&p):owner(p){
  setLookAndFeel(&style);setSize(416,242);
  label(title,"RAMP");title.setFont(DesignStyle::font(18.f,true));label(targetsLabel,"TARGETS");label(sweepLabel,"SWEEP");label(polarityLabel,"POLARITY");label(speedLabel,"SPEED");
  button(enable,RampEnabled);button(bounce,RampBounce);addAndMakeVisible(restart);restart.onClick=[this]{owner.restartRamp();};
  constexpr const char*names[]={"L TIME","L MODIFY","BLEND","R MODIFY","R TIME"};
  for(unsigned i=0;i<5;++i){targets[i].setButtonText(names[i]);button(targets[i],Parameter(RampLeftTime+i));targets[i].setTooltip("Target");}
  sweep.addItemList({"Bottom","Top"},1);polarity.addItemList({"Rise","Fall"},1);
  for(auto*box:{&sweep,&polarity})addAndMakeVisible(box);
  choices.push_back(std::make_unique<juce::ComboBoxParameterAttachment>(owner.parameter(RampSweep),sweep,nullptr));choices.push_back(std::make_unique<juce::ComboBoxParameterAttachment>(owner.parameter(RampPolarity),polarity,nullptr));
  speed.setSliderStyle(juce::Slider::LinearHorizontal);speed.setTextBoxStyle(juce::Slider::TextBoxRight,false,58,28);speed.setRange(0,127,1);speed.setDoubleClickReturnValue(true,64);speed.textFromValueFunction=[](double v){return juce::String(int(std::lround(v*100./127.)))+"%";};speed.valueFromTextFunction=[](const juce::String&s){return s.getDoubleValue()*127./100.;};speed.setColour(juce::Slider::textBoxTextColourId,DesignStyle::ink());speed.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);speed.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);addAndMakeVisible(speed);speedAttachment=std::make_unique<juce::SliderParameterAttachment>(owner.parameter(RampSpeed),speed,nullptr);
  enable.setTooltip("Enable");bounce.setTooltip("Bounce");restart.setTooltip("Restart");sweep.setTooltip("Range");polarity.setTooltip("Direction");speed.setTooltip("Speed");
 }
 ~RampPanel()override{setLookAndFeel(nullptr);}
 void paint(juce::Graphics&g)override{g.fillAll(DesignStyle::paper());g.setColour(DesignStyle::ink().withAlpha(.15f));g.drawLine(16,49,400,49,1.f);}
 void resized()override{
  title.setBounds(16,12,110,28);enable.setBounds(198,13,94,28);restart.setBounds(300,13,100,28);
  targetsLabel.setBounds(16,57,100,18);for(unsigned i=0;i<5;++i)targets[i].setBounds(16+int(i)*78,80,72,29);
  sweepLabel.setBounds(124,122,120,18);polarityLabel.setBounds(270,122,130,18);bounce.setBounds(16,145,96,30);sweep.setBounds(124,145,132,30);polarity.setBounds(270,145,130,30);
  speedLabel.setBounds(16,198,65,22);speed.setBounds(83,188,317,42);
 }
 bool exerciseForTest(){
  targets[0].setToggleState(true,juce::sendNotificationSync);targets[3].setToggleState(true,juce::sendNotificationSync);bounce.setToggleState(true,juce::sendNotificationSync);sweep.setSelectedId(2,juce::sendNotificationSync);polarity.setSelectedId(2,juce::sendNotificationSync);speed.setValue(101,juce::sendNotificationSync);
  const auto s=owner.snapshot();return get(s,RampLeftTime)==1&&get(s,RampRightModify)==1&&get(s,RampBounce)==1&&get(s,RampSweep)==1&&get(s,RampPolarity)==1&&get(s,RampSpeed)==101;
 }
};
}
