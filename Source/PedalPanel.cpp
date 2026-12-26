#include "PedalPanel.h"

namespace
{
const juce::Colour ink   { 0xff241a08 };
const juce::Colour cream { 0xfff2ead2 };
}

PedalPanel::PedalPanel (CoroaAmpProcessor& p, const juce::Image& art, const juce::String& name,
                        const char* onParamId, const std::array<Knob, 3>& knobInfo)
    : processor (p), image (art), title (name), onId (onParamId), info (knobInfo)
{
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& s = knobs[i];
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (s);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, info[i].paramId, s);
    }
}

juce::Rectangle<float> PedalPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float w = (float) image.getWidth(), h = (float) image.getHeight();
    const float s = juce::jmin (space.getWidth() / w, space.getHeight() / h);
    return juce::Rectangle<float> (w * s, h * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 798x746
juce::Rectangle<float> PedalPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / (float) image.getWidth();
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

void PedalPanel::resized()
{
    auto strip = onPedal (90, 268, 618, 140).toNearestInt();
    const int column = strip.getWidth() / 3;
    for (auto& knob : knobs)
    {
        auto area = strip.removeFromLeft (column).withTrimmedTop (strip.getHeight() / 5);
        const int size = juce::jmin (area.getWidth(), area.getHeight());
        knob.setBounds (area.withSizeKeepingCentre (size, size));
    }
}

void PedalPanel::paint (juce::Graphics& g)
{
    const float s = pedalBounds().getWidth() / (float) image.getWidth();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };
    for (int i = 0; i < 3; ++i)
        text (info[(size_t) i].name, onPedal (90 + 206.0f * (float) i, 271, 206, 30), 25, ink);
    text (title, onPedal (280, 466, 235, 82), 32, ink);

    const bool on = processor.apvts.getRawParameterValue (onId)->load() > 0.5f;
    const auto dot = onPedal (387, 175, 24, 24); // LED no topo
    const juce::Colour red (0xffff5a3c);
    if (on)
    {
        g.setColour (red.withAlpha (0.3f));
        g.fillEllipse (dot.expanded (9 * s));
    }
    g.setColour (on ? red : juce::Colour (0xff3a1a14));
    g.fillEllipse (dot);
    text (on ? "LIGADO" : "DESLIGADO", onPedal (300, 206, 200, 32), 24, cream);
}

void PedalPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto button = onPedal (335, 555, 125, 125);
    if (! button.contains (e.position))
        return;
    if (auto* param = processor.apvts.getParameter (onId))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
        param->endChangeGesture();
    }
    repaint();
}
