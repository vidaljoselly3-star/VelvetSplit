#include "PluginEditor.h"

namespace
{
    const char* kRoute[2]   = { "a", "s" };
    const char* kFxKey[4]   = { "Eq", "Sat", "Comp", "Wid" };
    const char* kFxName[4]  = { "EQ", "Sat", "Comp", "Width" };
    const int kPanelX[2]    = { 12, 598 };
    constexpr int kPanelY = 56, kPanelW = 210, kPanelH = 270;
}

VelvetSplitAudioProcessorEditor::VelvetSplitAudioProcessorEditor (VelvetSplitAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), scope (p)
{
    setLookAndFeel (&laf);
    setSize (820, 500);

    addAndMakeVisible (scope);

    for (int r = 0; r < 2; ++r)
    {
        const juce::String pre (kRoute[r]);
        setupKnob (gain[r], pre + "Gain", "Gain");

        solo[r].setButtonText ("Solo");
        solo[r].setClickingTogglesState (true);
        addAndMakeVisible (solo[r]);
        soloAtt[r] = std::make_unique<ButtonAtt> (proc.apvts, pre + "Solo", solo[r]);

        for (int f = 0; f < 4; ++f)
        {
            setupKnob (fxKnob[r][f], pre + kFxKey[f], {});
            fxBtn[r][f].setButtonText (kFxName[f]);
            fxBtn[r][f].setClickingTogglesState (true);
            addAndMakeVisible (fxBtn[r][f]);
            fxAtt[r][f] = std::make_unique<ButtonAtt> (proc.apvts, pre + kFxKey[f] + "On", fxBtn[r][f]);
        }
    }

    setupKnob (sens,  "sens",  "Sensitivity");
    setupKnob (decay, "decay", "Decay");
    setupKnob (hold,  "hold",  "Hold");
    setupKnob (mix,   "mix",   "Mix");
    setupKnob (out,   "out",   "Output");

    modeLabel.setText ("MODE", juce::dontSendNotification);
    modeLabel.setJustificationType (juce::Justification::centredLeft);
    modeLabel.setFont (juce::Font (juce::FontOptions (10.0f)));
    addAndMakeVisible (modeLabel);

    const char* modes[3] = { "Drums", "General", "Soft" };
    for (int i = 0; i < 3; ++i)
    {
        modeBtn[i].setButtonText (modes[i]);
        modeBtn[i].setClickingTogglesState (true);
        modeBtn[i].setRadioGroupId (1);
        modeBtn[i].onClick = [this, i]
        {
            if (auto* prm = proc.apvts.getParameter ("mode"))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                prm->endChangeGesture();
            }
        };
        addAndMakeVisible (modeBtn[i]);
    }
    timerCallback();
    startTimerHz (20);
}

VelvetSplitAudioProcessorEditor::~VelvetSplitAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetSplitAudioProcessorEditor::timerCallback()
{
    const int idx = (int) proc.apvts.getRawParameterValue ("mode")->load();
    for (int i = 0; i < 3; ++i)
        modeBtn[i].setToggleState (i == idx, juce::dontSendNotification);
}

void VelvetSplitAudioProcessorEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& caption)
{
    k.s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    k.s.setColour (juce::Slider::textBoxTextColourId, VelvetLookAndFeel::ink);
    k.s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.s.setColour (juce::Slider::textBoxHighlightColourId, VelvetLookAndFeel::amber.withAlpha (0.35f));
    k.s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    addAndMakeVisible (k.s);
    k.att = std::make_unique<SliderAtt> (proc.apvts, paramId, k.s);

    if (caption.isNotEmpty())
    {
        k.l.setText (caption.toUpperCase(), juce::dontSendNotification);
        k.l.setJustificationType (juce::Justification::centred);
        k.l.setFont (juce::Font (juce::FontOptions (10.0f)));
        k.l.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (k.l);
    }
}

void VelvetSplitAudioProcessorEditor::place (Knob& k, int x, int y, int w, int h)
{
    k.s.setBounds (x, y, w, h);
    k.l.setBounds (x, y - 14, w, 14);
}

void VelvetSplitAudioProcessorEditor::resized()
{
    scope.setBounds (232, kPanelY, 356, kPanelH);

    for (int r = 0; r < 2; ++r)
    {
        const int px = kPanelX[r], py = kPanelY;
        place (gain[r], px + 16, py + 36, 76, 72);
        solo[r].setBounds (px + 114, py + 56, 72, 26);

        for (int f = 0; f < 4; ++f)
        {
            const int cx = px + 7 + (f % 2) * 102;
            const int cy = py + 110 + (f / 2) * 79;
            fxBtn[r][f].setBounds (cx + 12, cy + 2, 70, 18);
            fxKnob[r][f].s.setBounds (cx + 9, cy + 21, 76, 55);
        }
    }

    place (sens,  50,  374, 80, 88);
    place (decay, 160, 374, 80, 88);
    place (hold,  270, 374, 80, 88);
    modeLabel.setBounds (400, 356, 100, 14);
    for (int i = 0; i < 3; ++i)
        modeBtn[i].setBounds (400 + i * 60, 380, 56, 24);

    place (mix, 624, 374, 80, 88);
    place (out, 716, 374, 80, 88);
}

void VelvetSplitAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (VelvetLookAndFeel::cream);

    const auto ink = VelvetLookAndFeel::ink;
    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 24.0f, juce::Font::italic)));
    g.drawText ("VelvetSplit", 12, 10, 170, 32, juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 11.0f, juce::Font::italic)));
    g.drawText ("by Vidal", 150, 18, 80, 20, juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("VELVET SUITE  \xc2\xb7  ATTACK / SUSTAIN")), getWidth() - 312, 14, 300, 20, juce::Justification::centredRight);
    g.setColour (ink.withAlpha (0.3f));
    g.drawHorizontalLine (46, 12.0f, (float) getWidth() - 12.0f);

    auto panel = [&g, ink] (juce::Rectangle<int> r)
    {
        g.setColour (ink.withAlpha (0.04f));
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (ink.withAlpha (0.28f));
        g.drawRoundedRectangle (r.toFloat(), 6.0f, 1.0f);
    };

    for (int r = 0; r < 2; ++r)
    {
        const int px = kPanelX[r], py = kPanelY;
        panel ({ px, py, kPanelW, kPanelH });
        g.setColour (r == 0 ? VelvetLookAndFeel::amber : juce::Colour (0xff8fb0a3));
        g.fillEllipse ((float) px + 62.0f, (float) py + 12.0f, 9.0f, 9.0f);
        g.setColour (ink);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (r == 0 ? "ATTACK" : "SUSTAIN", px + 76, py + 8, 80, 16, juce::Justification::centredLeft);

        for (int f = 0; f < 4; ++f)
        {
            const int cx = px + 7 + (f % 2) * 102, cy = py + 110 + (f / 2) * 79;
            g.setColour (ink.withAlpha (0.18f));
            g.drawRoundedRectangle ((float) cx, (float) cy, 94.0f, 77.0f, 5.0f, 1.0f);
        }
    }

    panel ({ 12, 336, 586, 152 });
    panel ({ 608, 336, 200, 152 });
    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("DETECTOR", 24, 342, 120, 16, juce::Justification::centredLeft);
    g.drawText ("MASTER", 620, 342, 120, 16, juce::Justification::centredLeft);
}
