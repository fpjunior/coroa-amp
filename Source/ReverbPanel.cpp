#include "ReverbPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
}

ReverbPanel::ReverbPanel (CoroaAmpProcessor& p)
    : processor (p),
      image (juce::ImageCache::getFromMemory (ArtData::pedal_reverb_png, ArtData::pedal_reverb_pngSize)),
      lever (juce::ImageCache::getFromMemory (ArtData::chave_png, ArtData::chave_pngSize))
{
    auto setup = [this] (juce::Slider& s, const char* id)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.getProperties().set ("pedal", true);
        s.getProperties().set ("midi", id);
        addAndMakeVisible (s);
        return std::make_unique<Att> (processor.apvts, id, s);
    };
    mixA     = setup (mix, "reverbMix");
    decayA   = setup (decay, "reverbSize");
    toneA    = setup (tone, "reverbTone");
    shimmerA = setup (shimmer, "reverbShimmer");
    riseA    = setup (rise, "swellTime");
}

juce::Rectangle<float> ReverbPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (space.getWidth() / 600.0f, space.getHeight() / 820.0f);
    return juce::Rectangle<float> (600.0f * s, 820.0f * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 600x820
juce::Rectangle<float> ReverbPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 600.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

void ReverbPanel::resized()
{
    auto at = [this] (float cx, float cy) { return onPedal (cx - 82, cy - 82, 164, 164).toNearestInt(); };
    mix.setBounds (at (162, 142));
    decay.setBounds (at (438, 142));
    tone.setBounds (at (162, 372));
    shimmer.setBounds (at (438, 372));
    rise.setBounds (onPedal (251, 26, 98, 98).toNearestInt()); // tempo de subida do swell
}

void ReverbPanel::paint (juce::Graphics& g)
{
    const bool cloud = isOn ("reverbType"), active = isOn ("reverbOn");
    shimmer.setEnabled (cloud); // shimmer so existe no cloud
    shimmer.setAlpha (cloud ? 1.0f : 0.35f);
    const bool swell = isOn ("reverbSwell");
    rise.setAlpha (swell ? 1.0f : 0.35f);

    const float s = pedalBounds().getWidth() / 600.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };
    text ("MIX", onPedal (62, 226, 200, 32), 28, cream);
    text ("DECAY", onPedal (338, 226, 200, 32), 28, cream);
    text ("TONE", onPedal (62, 456, 200, 32), 28, cream);
    text ("SHIMMER", onPedal (338, 456, 200, 32), 28, cream.withAlpha (cloud ? 1.0f : 0.4f));

    // chaves iguais a do cabecote: ROOM/CLOUD em cima, SWELL embaixo
    auto drawLever = [&] (float y, bool up)
    {
        const auto area = onPedal (262, y, 76, 76);
        auto placed = juce::AffineTransform::scale (area.getWidth() / (float) lever.getWidth())
                          .translated (area.getX(), area.getY());
        if (up)
            placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
        g.setOpacity (1.0f); // senao herda a transparencia do ultimo texto
        g.drawImageTransformed (lever, placed);
    };
    drawLever (212, cloud);
    drawLever (362, swell);
    text ("SWELL", onPedal (240, 438, 120, 26), 22, cream.withAlpha (swell ? 1.0f : 0.45f));
    text ("RISE", onPedal (240, 122, 120, 24), 22, cream.withAlpha (swell ? 1.0f : 0.45f));
    text ("CLOUD", onPedal (240, 180, 120, 26), 22, cream.withAlpha (cloud ? 1.0f : 0.45f));
    text ("ROOM", onPedal (240, 296, 120, 26), 22, cream.withAlpha (cloud ? 0.45f : 1.0f));

    text ("COROA", onPedal (100, 498, 400, 34), 30, juce::Colour (0xffe2c8ff));
    text (cloud ? "CLOUD" : "REVERB", onPedal (100, 530, 400, 72), 68, cream);

    const auto lamp = onPedal (287, 604, 26, 26);
    const juce::Colour glow (0xffff5a3c);
    if (active)
    {
        g.setColour (glow.withAlpha (0.35f));
        g.fillEllipse (lamp.expanded (10 * s));
    }
    g.setColour (active ? glow : juce::Colour (0xff3a1a14));
    g.fillEllipse (lamp);
}

bool ReverbPanel::isOn (const char* id) const
{
    return processor.apvts.getRawParameterValue (id)->load() > 0.5f;
}

void ReverbPanel::toggle (const char* id)
{
    if (auto* param = processor.apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
        param->endChangeGesture();
    }
}

juce::String ReverbPanel::midiTargetAt (juce::Point<float> p) const
{
    if (onPedal (235, 637, 130, 130).contains (p)) return "reverbOn";
    if (onPedal (240, 180, 120, 142).contains (p)) return "reverbType";
    if (onPedal (240, 355, 120, 112).contains (p)) return "reverbSwell";
    return {};
}

void ReverbPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    if (onPedal (235, 637, 130, 130).contains (e.position))      toggle ("reverbOn");
    else if (onPedal (240, 180, 120, 142).contains (e.position)) toggle ("reverbType");
    else if (onPedal (240, 355, 120, 112).contains (e.position)) toggle ("reverbSwell");
    repaint();
}
