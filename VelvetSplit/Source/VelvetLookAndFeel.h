#pragma once
#include <JuceHeader.h>

class VelvetLookAndFeel : public juce::LookAndFeel_V4
{
public:
    inline static const juce::Colour ink   { 0xff3a342b };
    inline static const juce::Colour amber { 0xffe0952a };
    inline static const juce::Colour cream { 0xfff4ecd8 };

    VelvetLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, ink);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, amber.withAlpha (0.35f));
        setColour (juce::Label::textColourId, ink);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xffece2c8));
        setColour (juce::TextButton::buttonOnColourId, amber);
        setColour (juce::TextButton::textColourOffId, ink);
        setColour (juce::TextButton::textColourOnId, ink);
        setColour (juce::TextEditor::textColourId, ink);
        setColour (juce::TextEditor::backgroundColourId, cream);
    }

    // Valores numéricos bajo las perillas: #3a342b sobre fondo transparente
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
        l->setColour (juce::Label::textColourId, ink);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::textWhenEditingColourId, ink);
        l->setColour (juce::Label::backgroundWhenEditingColourId, cream);
        l->setColour (juce::Label::outlineWhenEditingColourId, juce::Colours::transparentBlack);
        l->setFont (juce::Font (juce::FontOptions (12.0f)));
        l->setJustificationType (juce::Justification::centred);
        l->setBorderSize (juce::BorderSize<int> (0, 0, 0, 0));
        return l;
    }

    // Garantía final: el texto de TODAS las cajas de valor de slider se dibuja en #3a342b,
    // sin depender de ningún otro colour id.
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (dynamic_cast<juce::Slider*> (label.getParentComponent()) == nullptr)
        {
            juce::LookAndFeel_V4::drawLabel (g, label);
            return;
        }

        if (! label.isBeingEdited())
        {
            g.setColour (ink.withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
            g.setFont (juce::Font (juce::FontOptions (12.0f)));
            g.drawFittedText (label.getText(), label.getLocalBounds(),
                              juce::Justification::centred, 1, 0.8f);
        }
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float d = juce::jmin (r.getWidth(), r.getHeight());
        const auto c = r.getCentre();
        r = juce::Rectangle<float> (d, d).withCentre (c);

        g.setColour (juce::Colour (0x55000000));
        g.fillEllipse (r.translated (0.0f, 2.0f));
        juce::ColourGradient grad (juce::Colour (0xff4a4339), r.getX() + d * 0.35f, r.getY() + d * 0.30f,
                                   juce::Colour (0xff1f1b16), r.getRight(), r.getBottom(), true);
        g.setGradientFill (grad);
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff2b261f));
        g.drawEllipse (r, 2.0f);

        const float ang = startAngle + pos * (endAngle - startAngle);
        juce::Path p;
        p.addRoundedRectangle (-1.5f, -d * 0.46f, 3.0f, d * 0.28f, 1.5f);
        g.setColour (amber);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }
};
