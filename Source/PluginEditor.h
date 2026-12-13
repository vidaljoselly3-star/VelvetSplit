#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "VelvetLookAndFeel.h"
#include "ScopeComponent.h"

class VelvetSplitAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetSplitAudioProcessorEditor (VelvetSplitAudioProcessor&);
    ~VelvetSplitAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<SliderAtt> att;
    };

    void setupKnob (Knob& k, const juce::String& paramId, const juce::String& caption);
    void place (Knob& k, int x, int y, int w, int h);
    void timerCallback() override;

    VelvetSplitAudioProcessor& proc;
    VelvetLookAndFeel laf;   // declarado antes que los componentes: se destruye al final

    ScopeComponent scope;
    Knob gain[2], fxKnob[2][4], sens, decay, hold, mix, out;
    juce::TextButton solo[2], fxBtn[2][4], modeBtn[3];
    std::unique_ptr<ButtonAtt> soloAtt[2], fxAtt[2][4];
    juce::Label modeLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSplitAudioProcessorEditor)
};
