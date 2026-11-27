#pragma once
#include "PluginProcessor.h"

class SektorLook;
class BandMeter;
class CorrView;
class MonitorGrid;
class XoChip;
class SegmentedChoice;

class SektorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SektorEditor (SektorProcessor&);
    ~SektorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshForTest();

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    static constexpr int nb = SektorProcessor::numBands;

    SektorProcessor& proc;
    std::unique_ptr<SektorLook> look;
    std::unique_ptr<BandMeter> meter[nb];
    std::unique_ptr<CorrView> corrView;
    std::unique_ptr<MonitorGrid> monitorGrid;
    std::unique_ptr<XoChip> chip[4];
    std::unique_ptr<SegmentedChoice> slopeSel;
    std::unique_ptr<juce::Component> logoLink;
    std::unique_ptr<juce::ParameterAttachment> xoAtt[4], dimAtt;
    std::unique_ptr<juce::ResizableCornerComponent> corner;

    juce::Slider gainKnob[nb], widthKnob[nb], outKnob;
    std::unique_ptr<SliderAtt> gainAtt[nb], widthAtt[nb], outAtt;
    juce::ToggleButton muteBtn[nb], soloBtn[nb], phaseBtn[nb], swapBtn, monoBtn, dimBtn, bypassBtn, initBtn;
    std::unique_ptr<ButtonAtt> muteAtt[nb], soloAtt[nb], phaseAtt[nb], swapAtt, monoAtt, dimBtnAtt, bypassAtt;
    juce::Image logo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SektorEditor)
};
