#include "ReverbPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
const juce::Colour lilac { 0xffe2c8ff };
const char* const typeNames[] = { "ROOM", "HALL", "PLATE", "CLOUD" };
const int typeValues[] = { 0, 2, 3, 1 }; // posicao na tela -> valor do parametro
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
    preDelayA = setup (preDelay, "reverbPreDelay");
    duckA     = setup (duck, "reverbDuck");
}

juce::Rectangle<float> ReverbPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (space.getWidth() / 960.0f, space.getHeight() / 820.0f);
    return juce::Rectangle<float> (960.0f * s, 820.0f * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 960x820
juce::Rectangle<float> ReverbPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 960.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

juce::Rectangle<float> ReverbPanel::typeArea (int slot) const
{
    return onPedal (90.0f + 198.0f * (float) slot, 34, 186, 52);
}

void ReverbPanel::resized()
{
    auto at = [this] (float cx, float cy, float size) { return onPedal (cx - size / 2, cy - size / 2, size, size).toNearestInt(); };
    mix.setBounds (at (140, 188, 164));
    decay.setBounds (at (367, 188, 164));
    tone.setBounds (at (594, 188, 164));
    preDelay.setBounds (at (820, 188, 164));
    duck.setBounds (at (200, 368, 150));
    rise.setBounds (at (570, 366, 112)); // tempo de subida do swell
    shimmer.setBounds (at (770, 368, 150));
}

void ReverbPanel::paint (juce::Graphics& g)
{
    const int type = juce::roundToInt (processor.apvts.getRawParameterValue ("reverbType")->load());
    const bool active = isOn ("reverbOn"), swell = isOn ("reverbSwell"), cloud = type == 1;
    shimmer.setEnabled (cloud); // shimmer so existe no cloud
    shimmer.setAlpha (cloud ? 1.0f : 0.35f);
    rise.setAlpha (swell ? 1.0f : 0.35f);

    const float s = pedalBounds().getWidth() / 960.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };
    for (int i = 0; i < 4; ++i)
    {
        const auto area = typeArea (i);
        const bool selected = typeValues[i] == type;
        g.setColour (juce::Colours::black.withAlpha (selected ? 0.65f : 0.4f));
        g.fillRoundedRectangle (area, 9.0f * s);
        g.setColour (selected ? lilac : cream.withAlpha (0.28f));
        g.drawRoundedRectangle (area, 9.0f * s, (selected ? 3.0f : 1.5f) * s);
        text (typeNames[i], area, 27, cream.withAlpha (selected ? 1.0f : 0.85f));
    }
    text ("MIX", onPedal (40, 268, 200, 32), 28, cream);
    text ("DECAY", onPedal (267, 268, 200, 32), 28, cream);
    text ("TONE", onPedal (494, 268, 200, 32), 28, cream);
    text ("PRE-DELAY", onPedal (720, 268, 200, 32), 28, cream);
    text ("FRENTE", onPedal (100, 442, 200, 30), 26, cream);
    text ("SHIMMER", onPedal (670, 442, 200, 30), 26, cream.withAlpha (cloud ? 1.0f : 0.4f));

    // chave SWELL, igual a do cabecote, com o tempo de subida ao lado
    const auto area = onPedal (382, 328, 76, 76);
    auto placed = juce::AffineTransform::scale (area.getWidth() / (float) lever.getWidth())
                      .translated (area.getX(), area.getY());
    if (swell)
        placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
    g.setOpacity (1.0f); // senao herda a transparencia do ultimo texto
    g.drawImageTransformed (lever, placed);
    text ("SWELL", onPedal (360, 442, 120, 30), 24, cream.withAlpha (swell ? 1.0f : 0.6f));
    text ("RISE", onPedal (510, 442, 120, 30), 24, cream.withAlpha (swell ? 1.0f : 0.45f));

    text ("COROA REVERB", onPedal (180, 516, 600, 56), 50, cream);

    const auto lamp = onPedal (467, 604, 26, 26);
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
    if (onPedal (415, 637, 130, 130).contains (p)) return "reverbOn";
    if (onPedal (360, 320, 120, 150).contains (p)) return "reverbSwell";
    for (int i = 0; i < 4; ++i)
        if (typeArea (i).contains (p)) return "reverbType";
    return {};
}

void ReverbPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto target = midiTargetAt (e.position);
    if (target == "reverbOn")         toggle ("reverbOn");
    else if (target == "reverbSwell") toggle ("reverbSwell");
    else
        for (int i = 0; i < 4; ++i)
            if (typeArea (i).contains (e.position))
                processor.selectReverbType (typeValues[i]);
    repaint();
}
