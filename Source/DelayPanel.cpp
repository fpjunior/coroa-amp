#include "DelayPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 };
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
}

juce::Rectangle<float> DelayPanel::pedalBounds() const
{
    const auto space = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (space.getWidth() / 600.0f, space.getHeight() / 820.0f);
    return juce::Rectangle<float> (600.0f * s, 820.0f * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 600x820
juce::Rectangle<float> DelayPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 600.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

void DelayPanel::resized()
{
    auto at = [this] (float cx, float cy) { return onPedal (cx - 82, cy - 82, 164, 164).toNearestInt(); };
    time.setBounds (at (162, 142));
    division.setBounds (time.getBounds());
    feedback.setBounds (at (438, 142));
    mix.setBounds (at (162, 372));
    tone.setBounds (at (438, 372));
}

void DelayPanel::paint (juce::Graphics& g)
{
    const bool sync = isOn ("delaySync"), ping = isOn ("delayPing"), active = isOn ("delayOn");
    time.setVisible (! sync);
    division.setVisible (sync);

    const float s = pedalBounds().getWidth() / 600.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, juce::Justification::centred, false);
    };

    // nomes dos knobs; o de tempo mostra o valor (figura com SYNC ligado)
    const double ms = processor.currentDelayMs.load();
    const juce::String timeName = sync ? "TIME " + processor.apvts.getParameter ("delayDiv")->getCurrentValueAsText()
                                       : "TIME " + juce::String (juce::roundToInt (ms));
    text (timeName, onPedal (62, 226, 200, 32), 28, cream);
    text ("FEEDBACK", onPedal (338, 226, 200, 32), 28, cream);
    text ("MIX", onPedal (62, 456, 200, 32), 28, cream);
    text ("TONE", onPedal (338, 456, 200, 32), 28, cream);

    // chaves SYNC e PING PONG, entre os knobs
    auto toggle = [&] (float y, bool on, const char* name)
    {
        // mesma chave do cabecote: alavanca para baixo = desligada, para cima = ligada
        const auto area = onPedal (262, y - 38, 76, 76);
        const float k = area.getWidth() / (float) lever.getWidth();
        auto placed = juce::AffineTransform::scale (k).translated (area.getX(), area.getY());
        if (on)
            placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
        g.setOpacity (1.0f); // senao herda a transparencia do ultimo texto
        g.drawImageTransformed (lever, placed);
        text (name, onPedal (245, y + 48, 110, 26), 23, cream);
    };
    toggle (150, sync, "SYNC");
    toggle (352, ping, "PING");

    // tipo do delay
    const char* types[] = { "DIGITAL", "ANAL\xc3\x93GICO", "MODULADO" };
    const int type = juce::roundToInt (processor.apvts.getRawParameterValue ("delayType")->load());
    for (int i = 0; i < 3; ++i)
    {
        const auto area = typeArea (i);
        g.setColour (juce::Colours::black.withAlpha (i == type ? 0.65f : 0.45f));
        g.fillRoundedRectangle (area, 9.0f * s);
        g.setColour (i == type ? juce::Colour (0xff8fe7ff) : cream.withAlpha (0.28f));
        g.drawRoundedRectangle (area, 9.0f * s, (i == type ? 3.0f : 1.5f) * s);
        text (juce::String::fromUTF8 (types[i]), area, 21, cream.withAlpha (i == type ? 1.0f : 0.85f));
    }

    text ("COROA DELAY", onPedal (60, 546, 480, 52), 46, cream);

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
    led (170, active);
    // LED do tempo: pequeno e sem brilho, para nao distrair
    const bool beat = active && std::fmod (juce::Time::getMillisecondCounterHiRes(), juce::jmax (60.0, ms)) < 90.0;
    g.setColour (beat ? juce::Colour (0xffa9523c) : juce::Colour (0xff3a1a14));
    g.fillEllipse (onPedal (421, 608, 18, 18));
    text ("LIGA", onPedal (110, 766, 120, 30), 24, cream);
    text ("TAP", onPedal (370, 766, 120, 30), 24, cream);
}

juce::Rectangle<float> DelayPanel::typeArea (int type) const
{
    return onPedal (68.0f + 158.0f * (float) type, 498, 148, 44);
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
    if (onPedal (105, 637, 130, 130).contains (p)) return "delayOn";
    if (onPedal (365, 637, 130, 130).contains (p)) return "tap";
    if (onPedal (245, 105, 110, 120).contains (p)) return "delaySync";
    if (onPedal (245, 307, 110, 120).contains (p)) return "delayPing";
    for (int i = 0; i < 3; ++i)
        if (typeArea (i).contains (p)) return "delayType";
    return {};
}

void DelayPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto p = e.position;
    if (onPedal (105, 637, 130, 130).contains (p))        set ("delayOn", isOn ("delayOn") ? 0.0f : 1.0f);
    else if (onPedal (365, 637, 130, 130).contains (p))  processor.tap();
    else if (onPedal (245, 105, 110, 120).contains (p))  set ("delaySync", isOn ("delaySync") ? 0.0f : 1.0f);
    else if (onPedal (245, 307, 110, 120).contains (p))  set ("delayPing", isOn ("delayPing") ? 0.0f : 1.0f);
    else
        for (int i = 0; i < 3; ++i)
            if (typeArea (i).contains (p))
                set ("delayType", (float) i);
    repaint();
}
