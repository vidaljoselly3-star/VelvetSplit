#pragma once
#include <JuceHeader.h>
#include <array>
#include <algorithm>
#include "PluginProcessor.h"

// Gráfica central: envolvente de entrada + separación Attack (ámbar) / Sustain (salvia), apiladas
class ScopeComponent : public juce::Component, private juce::Timer
{
public:
    explicit ScopeComponent (VelvetSplitAudioProcessor& p) : proc (p) { startTimerHz (60); }
    ~ScopeComponent() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff1d1a16));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (juce::Colour (0x12f4ecd8));
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine ((int) (b.getHeight() * (float) i / 4.0f), 0.0f, b.getWidth());

        const bool soloA = proc.apvts.getRawParameterValue ("aSolo")->load() > 0.5f;
        const bool soloS = proc.apvts.getRawParameterValue ("sSolo")->load() > 0.5f;
        const int w = juce::jmin (getWidth(), cap);
        if (w < 2) return;

        const float base = b.getBottom() - 16.0f;
        const float sc = (b.getHeight() * 0.78f) / ref;
        auto at = [this, w] (int i) -> const Frame& { return hist[(size_t) ((pos - w + i + cap) % cap)]; };

        juce::Path sus, atk, line;
        sus.startNewSubPath (0.0f, base);
        for (int i = 0; i < w; ++i) sus.lineTo ((float) i, base - at (i).sus * sc);
        sus.lineTo ((float) (w - 1), base);
        sus.closeSubPath();

        atk.startNewSubPath (0.0f, base - at (0).sus * sc);
        for (int i = 0; i < w; ++i) atk.lineTo ((float) i, base - (at (i).sus + at (i).atk) * sc);
        for (int i = w - 1; i >= 0; --i) atk.lineTo ((float) i, base - at (i).sus * sc);
        atk.closeSubPath();

        line.startNewSubPath (0.0f, base - at (0).in * sc);
        for (int i = 1; i < w; ++i) line.lineTo ((float) i, base - at (i).in * sc);

        g.setColour (juce::Colour (0xff8fb0a3).withAlpha (soloA && ! soloS ? 0.15f : 0.70f));
        g.fillPath (sus);
        g.setColour (juce::Colour (0xffe0952a).withAlpha (soloS && ! soloA ? 0.12f : 0.92f));
        g.fillPath (atk);
        g.setColour (juce::Colour (0xfff4ecd8).withAlpha (0.75f));
        g.strokePath (line, juce::PathStrokeType (1.5f));

        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        const juce::Colour cols[3] = { juce::Colour (0xfff4ecd8), juce::Colour (0xffe0952a), juce::Colour (0xff8fb0a3) };
        const char* txt[3] = { "INPUT", "ATTACK", "SUSTAIN" };
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (cols[i]);
            g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xa0 ")) + txt[i],
                        7 + i * 62, (int) b.getBottom() - 15, 62, 12, juce::Justification::left);
        }
    }

private:
    struct Frame { float in = 0.0f, atk = 0.0f, sus = 0.0f; };
    static constexpr int cap = 1024;

    void timerCallback() override
    {
        Frame f;
        f.in  = proc.meterIn.exchange (0.0f);
        f.atk = proc.meterAtk.exchange (0.0f);
        f.sus = proc.meterSus.exchange (0.0f);
        hist[(size_t) pos] = f;
        pos = (pos + 1) % cap;
        ref = std::max ({ 0.3f, ref * 0.996f, f.in, f.atk + f.sus });
        repaint();
    }

    VelvetSplitAudioProcessor& proc;
    std::array<Frame, (size_t) cap> hist {};
    int pos = 0;
    float ref = 0.3f;
};
