#include "DelayPanel.h"
#include "ArtData.h"

namespace
{
const juce::Colour ink   { 0xff241a08 };
const juce::Colour cream { 0xfff2ead2 };
}

DelayPanel::DelayPanel (CoroaAmpProcessor& p)
    : processor (p),
      image (juce::ImageCache::getFromMemory (ArtData::pedal_delay_png, ArtData::pedal_delay_pngSize))
{
    auto setup = [this] (juce::Slider& s, const char* id)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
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
    const float s = juce::jmin (space.getWidth() / 798.0f, space.getHeight() / 746.0f);
    return juce::Rectangle<float> (798.0f * s, 746.0f * s).withCentre (space.getCentre());
}

// Coordenadas na imagem 798x746
juce::Rectangle<float> DelayPanel::onPedal (float x, float y, float w, float h) const
{
    const auto p = pedalBounds();
    const float s = p.getWidth() / 798.0f;
    return { p.getX() + x * s, p.getY() + y * s, w * s, h * s };
}

void DelayPanel::resized()
{
    auto strip = onPedal (62, 268, 674, 140).toNearestInt();
    const int column = strip.getWidth() / 4;
    juce::Slider* knobs[] = { &mix, &tone, &feedback, &time };
    for (auto* knob : knobs)
    {
        auto area = strip.removeFromLeft (column).withTrimmedTop (strip.getHeight() / 5);
        const int size = juce::jmin (area.getWidth(), area.getHeight());
        knob->setBounds (area.withSizeKeepingCentre (size, size));
    }
    division.setBounds (time.getBounds());
}

void DelayPanel::paint (juce::Graphics& g)
{
    const bool sync = isOn ("delaySync"), ping = isOn ("delayPing"), active = isOn ("delayOn");
    time.setVisible (! sync);
    division.setVisible (sync);

    const float s = pedalBounds().getWidth() / 798.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, pedalBounds());

    auto text = [&g, s] (const juce::String& t, juce::Rectangle<float> area, float height,
                         juce::Colour colour, juce::Justification just = juce::Justification::centred)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (height * s, juce::Font::bold));
        g.drawText (t, area, just, false);
    };

    const double ms = processor.currentDelayMs.load();

    // chaves SYNC e PING PONG
    auto toggle = [&] (float x, bool on, const char* name)
    {
        const auto base = onPedal (x - 17, 153, 34, 34);
        g.setColour (juce::Colour (0xffb9b9b9));
        g.fillEllipse (base);
        const auto from = base.getCentre();
        const juce::Point<float> to (from.x, from.y + (on ? -30.0f : 30.0f) * s);
        g.setColour (juce::Colour (0xffdedede));
        g.drawLine ({ from, to }, 13.0f * s);
        g.fillEllipse (juce::Rectangle<float> (22 * s, 22 * s).withCentre (to));
        text (name, onPedal (x - 55, 216, 110, 30), 22, cream);
    };
    toggle (557, sync, "SYNC");
    toggle (663, ping, "PING");

    // nomes dos knobs; o de tempo mostra o valor (figura com SYNC ligado)
    const juce::String timeName = sync ? "TIME " + processor.apvts.getParameter ("delayDiv")->getCurrentValueAsText()
                                       : juce::String (juce::roundToInt (ms)) + " ms";
    const juce::String names[] = { "MIX", "TONE", "FEEDBACK", timeName };
    for (int i = 0; i < 4; ++i)
        text (names[i], onPedal (62 + 168.5f * (float) i, 271, 168.5f, 30), 25, ink);

    text ("COROA DELAY", onPedal (280, 466, 235, 82), 32, ink);
    text ("LIGA", onPedal (97, 515, 120, 30), 26, cream);
    text ("TAP TEMPO", onPedal (558, 515, 160, 30), 26, cream);

    // LEDs: ligado e tempo piscando
    auto led = [&] (float x, bool lit)
    {
        const auto dot = onPedal (x - 11, 606, 22, 22);
        const auto colour = juce::Colour (0xffff5a3c);
        if (lit)
        {
            g.setColour (colour.withAlpha (0.3f));
            g.fillEllipse (dot.expanded (8 * s));
        }
        g.setColour (lit ? colour : juce::Colour (0xff3a1a14));
        g.fillEllipse (dot);
    };
    led (252, active);
    led (543, active && std::fmod (juce::Time::getMillisecondCounterHiRes(), juce::jmax (60.0, ms)) < 90.0);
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

void DelayPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (onPedal (95, 555, 125, 125).contains (p))        set ("delayOn", isOn ("delayOn") ? 0.0f : 1.0f);
    else if (onPedal (576, 555, 125, 125).contains (p))  tap();
    else if (onPedal (507, 135, 100, 112).contains (p))  set ("delaySync", isOn ("delaySync") ? 0.0f : 1.0f);
    else if (onPedal (613, 135, 100, 112).contains (p))  set ("delayPing", isOn ("delayPing") ? 0.0f : 1.0f);
    repaint();
}

// Media dos ultimos toques; cada toque vale uma seminima.
void DelayPanel::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double gap = now - lastTap;
    lastTap = now;
    if (gap > 2000.0) { taps.clear(); return; }
    taps.add (gap);
    if (taps.size() > 3) taps.remove (0);
    double sum = 0.0;
    for (auto t : taps) sum += t;
    set ("delayTime", (float) juce::jlimit (60.0, 1200.0, sum / taps.size()));
}
