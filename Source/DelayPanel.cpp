#include "DelayPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
const juce::Colour blue { 0xff8fe7ff };
const char* const figures[] = { "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
}

DelayPanel::DelayPanel (CoroaAmpProcessor& p)
    : processor (p),
      image (juce::ImageCache::getFromMemory (ArtData::pedal_delay_png, ArtData::pedal_delay_pngSize)),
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
    mixA      = setup (mix, "delayMix");
    toneA     = setup (tone, "delayTone");
    feedbackA = setup (feedback, "delayFeedback");
    timeA     = setup (time, "delayTime");
    divisionA = setup (division, "delayDiv"); // ocupa o lugar do TIME com SYNC ligado
    depthA    = setup (depth, "delayModDepth");
}

juce::Rectangle<float> DelayPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (space.getWidth() / 960.0f, space.getHeight() / 820.0f);
    return juce::Rectangle<float> (960.0f * s, 820.0f * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 960x820
juce::Rectangle<float> DelayPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 960.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

juce::Rectangle<float> DelayPanel::typeArea (int type) const
{
    return onPedal (90.0f + 198.0f * (float) type, 34, 186, 52);
}

// linhas na tela, de cima para baixo: L, C, R (sem a C com duas cabecas)
juce::Rectangle<float> DelayPanel::figureArea (int side, int figure) const
{
    const bool triple = isOn ("delayTriple");
    const float y = triple ? (side == 0 ? 438.0f : side == 2 ? 478.0f : 518.0f) : 450.0f + 52.0f * (float) side;
    return onPedal (160.0f + 102.0f * (float) figure, y, 94, triple ? 36.0f : 44.0f);
}

juce::Rectangle<float> DelayPanel::headsArea (int heads) const
{
    return onPedal (876, 450.0f + 52.0f * (float) heads, 58, 44);
}

void DelayPanel::resized()
{
    auto at = [this] (float cx, float cy, float size) { return onPedal (cx - size / 2, cy - size / 2, size, size).toNearestInt(); };
    time.setBounds (at (140, 188, 164));
    division.setBounds (time.getBounds());
    feedback.setBounds (at (367, 188, 164));
    mix.setBounds (at (594, 188, 164));
    tone.setBounds (at (820, 188, 164));
    depth.setBounds (at (730, 362, 124));
}

void DelayPanel::paint (juce::Graphics& g)
{
    const int type = choice ("delayType");
    const bool multi = type == 2, sync = isOn ("delaySync"), active = isOn ("delayOn"), mod = isOn ("delayMod");
    // no multi head o TIME e a batida; as figuras de L e R saem dela
    division.setVisible (sync && ! multi);
    time.setVisible (! division.isVisible());
    time.setEnabled (! (sync && multi));
    time.setAlpha (time.isEnabled() ? 1.0f : 0.35f);
    depth.setAlpha (mod ? 1.0f : 0.35f);

    const float s = pedalBounds().getWidth() / 960.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };
    auto button = [&] (juce::Rectangle<float> area, const juce::String& label, bool selected, float height)
    {
        g.setColour (juce::Colours::black.withAlpha (selected ? 0.65f : 0.4f));
        g.fillRoundedRectangle (area, 9.0f * s);
        g.setColour (selected ? blue : cream.withAlpha (0.28f));
        g.drawRoundedRectangle (area, 9.0f * s, (selected ? 3.0f : 1.5f) * s);
        text (label, area, height, cream.withAlpha (selected ? 1.0f : 0.85f));
    };

    const char* types[] = { "DIGITAL", "ANAL\xc3\x93GICO", "MULTI HEAD", "REVERSE" };
    for (int i = 0; i < 4; ++i)
        button (typeArea (i), juce::String::fromUTF8 (types[i]), i == type, 27);

    const double ms = processor.currentDelayMs.load();
    const auto millis = juce::String (juce::roundToInt (ms));
    juce::String timeName = "TIME " + millis;
    if (multi)
        timeName = sync ? "BPM " + juce::String (juce::roundToInt (processor.currentBpm.load())) : "BEAT " + millis;
    else if (sync)
        timeName = "TIME " + processor.apvts.getParameter ("delayDiv")->getCurrentValueAsText();
    text (timeName, onPedal (40, 268, 200, 32), 28, cream);
    text ("FEEDBACK", onPedal (267, 268, 200, 32), 28, cream);
    text ("MIX", onPedal (494, 268, 200, 32), 28, cream);
    text ("TONE", onPedal (720, 268, 200, 32), 28, cream);

    // chaves iguais a do cabecote: para baixo = desligada, para cima = ligada
    auto toggle = [&] (float x, bool on, const char* name)
    {
        const auto area = onPedal (x - 38, 322, 76, 76);
        auto placed = juce::AffineTransform::scale (area.getWidth() / (float) lever.getWidth())
                          .translated (area.getX(), area.getY());
        if (on)
            placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
        g.setOpacity (1.0f); // senao herda a transparencia do ultimo texto
        g.drawImageTransformed (lever, placed);
        text (name, onPedal (x - 60, 400, 120, 26), 23, cream);
    };
    toggle (230, sync, "SYNC");
    toggle (400, isOn ("delayPing"), "PING");
    toggle (570, mod, "MOD");
    text ("DEPTH", onPedal (670, 418, 120, 24), 22, cream.withAlpha (mod ? 1.0f : 0.45f));

    if (multi)
    {
        const bool triple = isOn ("delayTriple");
        const char* const ids[] = { "delayDivL", "delayDivR", "delayDivC" };
        const char* const names[] = { "L", "R", "C" };
        for (int side = 0; side < (triple ? 3 : 2); ++side)
        {
            const auto first = figureArea (side, 0);
            text (names[side], first.withX (onPedal (96, 0, 1, 1).getX()).withWidth (56 * s), 32, blue);
            for (int i = 0; i < 7; ++i)
                button (figureArea (side, i), figures[i], i == choice (ids[side]), 24);
        }
        button (headsArea (0), "2X", ! triple, 24); // quantas cabecas
        button (headsArea (1), "3X", triple, 24);
    }

    text ("COROA DELAY", onPedal (240, 558, 480, 50), 44, cream);

    // LEDs: ligado e tempo piscando (discreto)
    const auto power = onPedal (207, 604, 26, 26);
    const juce::Colour red (0xffff5a3c);
    if (active)
    {
        g.setColour (red.withAlpha (0.35f));
        g.fillEllipse (power.expanded (10 * s));
    }
    g.setColour (active ? red : juce::Colour (0xff3a1a14));
    g.fillEllipse (power);
    const bool beat = active && std::fmod (juce::Time::getMillisecondCounterHiRes(), juce::jmax (60.0, ms)) < 90.0;
    g.setColour (beat ? juce::Colour (0xffa9523c) : juce::Colour (0xff3a1a14));
    g.fillEllipse (onPedal (731, 608, 18, 18));
    text ("LIGA", onPedal (160, 766, 120, 30), 24, cream);
    text ("TAP", onPedal (680, 766, 120, 30), 24, cream);
}

int DelayPanel::choice (const char* id) const
{
    return juce::roundToInt (processor.apvts.getRawParameterValue (id)->load());
}

bool DelayPanel::isOn (const char* id) const
{
    return processor.apvts.getRawParameterValue (id)->load() > 0.5f;
}

void DelayPanel::set (const char* id, float value)
{
    if (auto* param = processor.apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    }
}

juce::String DelayPanel::midiTargetAt (juce::Point<float> p) const
{
    if (onPedal (155, 637, 130, 130).contains (p)) return "delayOn";
    if (onPedal (675, 637, 130, 130).contains (p)) return "tap";
    if (onPedal (170, 320, 120, 110).contains (p)) return "delaySync";
    if (onPedal (340, 320, 120, 110).contains (p)) return "delayPing";
    if (onPedal (510, 320, 120, 110).contains (p)) return "delayMod";
    for (int i = 0; i < 4; ++i)
        if (typeArea (i).contains (p)) return "delayType";
    if (choice ("delayType") == 2)
    {
        if (headsArea (0).contains (p) || headsArea (1).contains (p)) return "delayTriple";
        for (int i = 0; i < 7; ++i)
        {
            if (figureArea (0, i).contains (p)) return "delayDivL";
            if (figureArea (1, i).contains (p)) return "delayDivR";
            if (isOn ("delayTriple") && figureArea (2, i).contains (p)) return "delayDivC";
        }
    }
    return {};
}

void DelayPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto p = e.position;
    const auto target = midiTargetAt (p);
    if (target == "tap")
        processor.tap();
    else if (target == "delayOn" || target == "delaySync" || target == "delayPing" || target == "delayMod")
        set (target.toRawUTF8(), isOn (target.toRawUTF8()) ? 0.0f : 1.0f);
    else
    {
        for (int i = 0; i < 4; ++i)
            if (typeArea (i).contains (p))
                processor.selectDelayType (i);
        if (choice ("delayType") == 2)
        {
            for (int heads = 0; heads < 2; ++heads)
                if (headsArea (heads).contains (p))
                    set ("delayTriple", (float) heads);
            for (int i = 0; i < 7; ++i)
            {
                if (figureArea (0, i).contains (p)) set ("delayDivL", (float) i);
                if (figureArea (1, i).contains (p)) set ("delayDivR", (float) i);
                if (isOn ("delayTriple") && figureArea (2, i).contains (p)) set ("delayDivC", (float) i);
            }
        }
    }
    repaint();
}
