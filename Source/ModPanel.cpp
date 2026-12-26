#include "ModPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
const char* const prefixes[] = { "chorus", "detune", "rotary", "tremolo" };
}

ModPanel::ModPanel (CoroaAmpProcessor& p)
    : processor (p),
      image (juce::ImageCache::getFromMemory (ArtData::pedal_mod_png, ArtData::pedal_mod_pngSize)),
      lever (juce::ImageCache::getFromMemory (ArtData::chave_png, ArtData::chave_pngSize))
{
    for (auto* s : { &rate, &division, &depth, &mix })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setPopupDisplayEnabled (true, true, this);
        s->getProperties().set ("pedal", true);
        addAndMakeVisible (s);
    }
    attach();
}

int ModPanel::selectedType() const
{
    return juce::jlimit (0, 3, (int) processor.apvts.state.getProperty ("modView", 0));
}

juce::String ModPanel::id (const char* control) const
{
    return juce::String (prefixes[selectedType()]) + control;
}

// Liga os knobs aos parametros do efeito escolhido (cada um tem os seus).
void ModPanel::attach()
{
    attached = selectedType();
    auto connect = [this] (std::unique_ptr<Att>& a, juce::Slider& s, const char* control)
    {
        a.reset();
        s.getProperties().set ("midi", id (control));
        a = std::make_unique<Att> (processor.apvts, id (control), s);
    };
    connect (rateA, rate, "Rate");
    connect (divisionA, division, "Div"); // ocupa o lugar do RATE com SYNC ligado
    connect (depthA, depth, "Depth");
    connect (mixA, mix, "Mix");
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
    return { type % 2 == 0 ? 68.0f : 306.0f, type < 2 ? 384.0f : 436.0f, 226.0f, 46.0f };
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
    if (attached != selectedType()) // preset ou cena podem trocar a escolha
        attach();
    const int type = attached;
    const bool active = isOn ("modOn");
    const bool usesRate = type != 1, usesMix = type != 3; // detune sem RATE, tremolo sem MIX
    const bool sync = isOn (id ("Sync"));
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
    text (sync && usesRate ? rateName + " " + processor.apvts.getParameter (id ("Div"))->getCurrentValueAsText() : rateName,
          onPedal (62, 226, 200, 32), 28, cream.withAlpha (usesRate ? 1.0f : 0.4f));
    text ("DEPTH", onPedal (338, 226, 200, 32), 28, cream);
    text ("MIX", onPedal (200, 350, 200, 32), 28, cream.withAlpha (usesMix ? 1.0f : 0.4f));

    const char* names[] = { "CHORUS", "DETUNE", "ROTARY", "TREMOLO" };
    for (int i = 0; i < 4; ++i)
    {
        const auto a = modeArea (i);
        const auto area = onPedal (a.getX(), a.getY(), a.getWidth(), a.getHeight());
        const bool on = isOn (juce::String (prefixes[i]) + "On");
        g.setColour (juce::Colours::black.withAlpha (on ? 0.55f : 0.28f));
        g.fillRoundedRectangle (area, 10.0f * s);
        g.setColour (i == type ? juce::Colour (0xffd4af37) : cream.withAlpha (0.28f));
        g.drawRoundedRectangle (area, 10.0f * s, (i == type ? 3.5f : 2.0f) * s);
        // luz (liga/desliga), separada do nome por um risco
        g.setColour (cream.withAlpha (0.25f));
        g.fillRect (onPedal (a.getX() + 54, a.getY() + 9, 2, a.getHeight() - 18));
        g.setColour (on ? juce::Colour (0xff57e389) : juce::Colour (0xff0b2a22));
        g.fillEllipse (onPedal (a.getX() + 17, a.getY() + 13, 20, 20));
        g.setColour (cream.withAlpha (0.4f));
        g.drawEllipse (onPedal (a.getX() + 17, a.getY() + 13, 20, 20), 1.5f * s);
        text (names[i], onPedal (a.getX() + 56, a.getY(), a.getWidth() - 60, a.getHeight()), 25,
              cream.withAlpha (on || i == type ? 1.0f : 0.65f));
    }
    text ("luz: liga e soma   |   nome: ajusta", onPedal (60, 483, 480, 20), 17, cream.withAlpha (0.75f));

    // chave SYNC, igual a do delay
    const auto area = onPedal (262, 62, 76, 76);
    auto placed = juce::AffineTransform::scale (area.getWidth() / (float) lever.getWidth())
                      .translated (area.getX(), area.getY());
    if (sync)
        placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
    g.drawImageTransformed (lever, placed);
    text ("SYNC", onPedal (245, 140, 110, 26), 23, cream.withAlpha (usesRate ? 1.0f : 0.4f));

    text ("COROA", onPedal (100, 505, 400, 30), 28, juce::Colour (0xffbaffe4));
    text ("MOD", onPedal (100, 532, 400, 68), 68, cream);

    // LED de ligado e LED discreto do tempo
    const auto power = onPedal (157, 604, 26, 26);
    const juce::Colour red (0xffff5a3c);
    if (active)
    {
        g.setColour (red.withAlpha (0.35f));
        g.fillEllipse (power.expanded (10 * s));
    }
    g.setColour (active ? red : juce::Colour (0xff3a1a14));
    g.fillEllipse (power);
    const bool beat = std::fmod (juce::Time::getMillisecondCounterHiRes(), 60000.0 / processor.currentBpm.load()) < 90.0;
    g.setColour (beat ? juce::Colour (0xffa9523c) : juce::Colour (0xff3a1a14));
    g.fillEllipse (onPedal (421, 608, 18, 18));
    text ("LIGA", onPedal (110, 766, 120, 30), 24, cream);
    text ("TAP " + juce::String (juce::roundToInt (processor.currentBpm.load())), onPedal (360, 766, 140, 30), 24, cream);
}

bool ModPanel::isOn (const juce::String& paramId) const
{
    return processor.apvts.getRawParameterValue (paramId)->load() > 0.5f;
}

void ModPanel::toggle (const juce::String& paramId)
{
    if (auto* param = processor.apvts.getParameter (paramId))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
        param->endChangeGesture();
    }
}

juce::String ModPanel::midiTargetAt (juce::Point<float> p) const
{
    if (onPedal (105, 637, 130, 130).contains (p)) return "modOn";
    if (onPedal (365, 637, 130, 130).contains (p)) return "tap";
    if (onPedal (245, 55, 110, 115).contains (p))  return id ("Sync");
    for (int i = 0; i < 4; ++i)
    {
        const auto a = modeArea (i);
        if (onPedal (a.getX(), a.getY(), a.getWidth(), a.getHeight()).contains (p))
            return juce::String (prefixes[i]) + "On";
    }
    return {};
}

void ModPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto p = e.position;
    if (onPedal (105, 637, 130, 130).contains (p))      toggle ("modOn");
    else if (onPedal (365, 637, 130, 130).contains (p)) processor.tap();
    else if (onPedal (245, 55, 110, 115).contains (p))  toggle (id ("Sync"));
    else
        for (int i = 0; i < 4; ++i)
        {
            const auto a = modeArea (i);
            if (! onPedal (a.getX(), a.getY(), a.getWidth(), a.getHeight()).contains (p))
                continue;
            if (onPedal (a.getX(), a.getY(), 56, a.getHeight()).contains (p))
                toggle (juce::String (prefixes[i]) + "On");
            processor.apvts.state.setProperty ("modView", i, nullptr);
            attach();
        }
    repaint();
}
