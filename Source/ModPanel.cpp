#include "ModPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
}

ModPanel::ModPanel (CoroaAmpProcessor& p)
    : processor (p),
      image (juce::ImageCache::getFromMemory (ArtData::pedal_mod_png, ArtData::pedal_mod_pngSize)),
      lever (juce::ImageCache::getFromMemory (ArtData::chave_png, ArtData::chave_pngSize))
{
    auto setup = [this] (juce::Slider& s, const char* id)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.getProperties().set ("pedal", true);
        addAndMakeVisible (s);
        return std::make_unique<Att> (processor.apvts, id, s);
    };
    rateA  = setup (rate, "modRate");
    depthA = setup (depth, "modDepth");
    mixA   = setup (mix, "modMix");
    divisionA = setup (division, "modDiv"); // ocupa o lugar do RATE com SYNC ligado
}

juce::Rectangle<float> ModPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (space.getWidth() / 600.0f, space.getHeight() / 820.0f);
    return juce::Rectangle<float> (600.0f * s, 820.0f * s).withCentre (space.getCentre());
}

juce::Rectangle<float> ModPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 600.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

juce::Rectangle<float> ModPanel::modeArea (int type)
{
    return { type % 2 == 0 ? 78.0f : 308.0f, type < 2 ? 390.0f : 446.0f, 214.0f, 44.0f };
}

void ModPanel::resized()
{
    auto at = [this] (float cx, float cy) { return onPedal (cx - 82, cy - 82, 164, 164).toNearestInt(); };
    rate.setBounds (at (162, 142));
    division.setBounds (rate.getBounds());
    depth.setBounds (at (438, 142));
    mix.setBounds (at (300, 270));
}

void ModPanel::paint (juce::Graphics& g)
{
    const int type = juce::roundToInt (processor.apvts.getRawParameterValue ("modType")->load());
    const bool active = processor.apvts.getRawParameterValue ("modOn")->load() > 0.5f;
    const bool usesRate = type != 1, usesMix = type != 3; // detune sem RATE, tremolo sem MIX
    const bool sync = processor.apvts.getRawParameterValue ("modSync")->load() > 0.5f;
    rate.setVisible (! sync);
    division.setVisible (sync);
    for (auto* knob : { &rate, &division })
    {
        knob->setEnabled (usesRate);
        knob->setAlpha (usesRate ? 1.0f : 0.35f);
    }
    mix.setEnabled (usesMix);
    mix.setAlpha (usesMix ? 1.0f : 0.35f);

    const float s = pedalBounds().getWidth() / 600.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };
    const juce::String rateName = type == 2 ? "SPEED" : "RATE";
    text (sync && usesRate ? rateName + " " + processor.apvts.getParameter ("modDiv")->getCurrentValueAsText() : rateName, onPedal (62, 226, 200, 32), 28, cream.withAlpha (usesRate ? 1.0f : 0.4f));
    text ("DEPTH", onPedal (338, 226, 200, 32), 28, cream);
    text ("MIX", onPedal (200, 350, 200, 32), 28, cream.withAlpha (usesMix ? 1.0f : 0.4f));

    const char* names[] = { "CHORUS", "DETUNE", "ROTARY", "TREMOLO" };
    for (int i = 0; i < 4; ++i)
    {
        const auto a = modeArea (i);
        const auto area = onPedal (a.getX(), a.getY(), a.getWidth(), a.getHeight());
        g.setColour (juce::Colours::black.withAlpha (i == type ? 0.55f : 0.28f));
        g.fillRoundedRectangle (area, 10.0f * s);
        g.setColour (cream.withAlpha (i == type ? 0.95f : 0.3f));
        g.drawRoundedRectangle (area, 10.0f * s, 2.0f * s);
        g.setColour (i == type ? juce::Colour (0xff57e389) : juce::Colour (0xff12352a));
        g.fillEllipse (onPedal (a.getX() + 14, a.getY() + 15, 14, 14));
        text (names[i], onPedal (a.getX() + 30, a.getY(), a.getWidth() - 34, a.getHeight()), 25,
              cream.withAlpha (i == type ? 1.0f : 0.7f));
    }

    // chave SYNC, igual a do delay
    const auto area = onPedal (262, 62, 76, 76);
    auto placed = juce::AffineTransform::scale (area.getWidth() / (float) lever.getWidth())
                      .translated (area.getX(), area.getY());
    if (sync)
        placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
    g.drawImageTransformed (lever, placed);
    text ("SYNC", onPedal (245, 140, 110, 26), 23, cream.withAlpha (usesRate ? 1.0f : 0.4f));

    text ("COROA", onPedal (100, 498, 400, 34), 30, juce::Colour (0xffbaffe4));
    text ("MOD", onPedal (100, 530, 400, 72), 72, cream);

    // LEDs: ligado e tempo piscando
    auto led = [&] (float x, bool lit)
    {
        const auto dot = onPedal (x - 13, 604, 26, 26);
        const juce::Colour colour (0xffff5a3c);
        if (lit)
        {
            g.setColour (colour.withAlpha (0.35f));
            g.fillEllipse (dot.expanded (10 * s));
        }
        g.setColour (lit ? colour : juce::Colour (0xff3a1a14));
        g.fillEllipse (dot);
    };
    const double beat = 60000.0 / processor.currentBpm.load();
    led (170, active);
    led (430, std::fmod (juce::Time::getMillisecondCounterHiRes(), beat) < 90.0);
    text ("LIGA", onPedal (110, 766, 120, 30), 24, cream);
    text ("TAP " + juce::String (juce::roundToInt (processor.currentBpm.load())), onPedal (360, 766, 140, 30), 24, cream);
}

void ModPanel::mouseDown (const juce::MouseEvent& e)
{
    auto set = [this] (const char* id, float value)
    {
        if (auto* param = processor.apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (value));
            param->endChangeGesture();
        }
    };
    if (onPedal (365, 637, 130, 130).contains (e.position))
        processor.tap();
    if (onPedal (245, 55, 110, 115).contains (e.position))
        set ("modSync", processor.apvts.getRawParameterValue ("modSync")->load() > 0.5f ? 0.0f : 1.0f);
    if (onPedal (105, 637, 130, 130).contains (e.position))
        set ("modOn", processor.apvts.getRawParameterValue ("modOn")->load() > 0.5f ? 0.0f : 1.0f);
    for (int i = 0; i < 4; ++i)
    {
        const auto a = modeArea (i);
        if (onPedal (a.getX(), a.getY(), a.getWidth(), a.getHeight()).contains (e.position))
            processor.selectModType (i);
    }
    repaint();
}
