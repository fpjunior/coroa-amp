#include "PedalPanel.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
}

PedalPanel::PedalPanel (CoroaAmpProcessor& p, const juce::Image& art, const juce::String& name,
                        juce::Colour accentColour, const char* onParamId, const std::vector<Knob>& knobInfo)
    : processor (p), image (art), title (name), accent (accentColour), onId (onParamId), info (knobInfo)
{
    for (const auto& k : info)
    {
        auto* s = knobs.add (new juce::Slider());
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setPopupDisplayEnabled (true, true, this);
        s->getProperties().set ("pedal", true);
        s->getProperties().set ("midi", k.paramId);
        addAndMakeVisible (s);
        attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (processor.apvts, k.paramId, *s));
    }
}

juce::Rectangle<float> PedalPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (space.getWidth() / 600.0f, space.getHeight() / 820.0f);
    return juce::Rectangle<float> (600.0f * s, 820.0f * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 600x820
juce::Rectangle<float> PedalPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 600.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

void PedalPanel::resized()
{
    for (int i = 0; i < knobs.size(); ++i)
    {
        const auto& k = info[(size_t) i];
        knobs[i]->setBounds (onPedal (k.x - 82, k.y - 82, 164, 164).toNearestInt());
    }
}

void PedalPanel::paint (juce::Graphics& g)
{
    const float s = pedalBounds().getWidth() / 600.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };
    for (const auto& k : info)
        text (k.name, onPedal (k.x - 100, k.y + 84, 200, 32), 28, cream);
    text ("COROA", onPedal (100, 498, 400, 34), 30, accent);
    text (title, onPedal (60, 530, 480, 72), title.length() > 7 ? 56.0f : 72.0f, cream);

    const bool lit = processor.apvts.getRawParameterValue (onId)->load() > 0.5f;
    const auto lamp = onPedal (287, 604, 26, 26);
    const juce::Colour glow (0xffff5a3c);
    if (lit)
    {
        g.setColour (glow.withAlpha (0.35f));
        g.fillEllipse (lamp.expanded (10 * s));
    }
    g.setColour (lit ? glow : juce::Colour (0xff3a1a14));
    g.fillEllipse (lamp);
}

juce::String PedalPanel::midiTargetAt (juce::Point<float> p) const
{
    return onPedal (235, 637, 130, 130).contains (p) ? juce::String (onId) : juce::String();
}

void PedalPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || ! onPedal (235, 637, 130, 130).contains (e.position))
        return;
    if (auto* param = processor.apvts.getParameter (onId))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
        param->endChangeGesture();
    }
    repaint();
}
