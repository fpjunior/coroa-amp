#include "LiveView.h"
#include "ArtData.h"
#include "MidiTargets.h"

namespace
{
const juce::Colour cream { 0xfff2ead2 }, gold { 0xffd4af37 }, goldDim { 0xff8a7433 },
                   dark { 0xff0b120d }, panel { 0xff16251b }, green { 0xff57e389 }, red { 0xffff5a3c };

juce::Image art (const char* data, int size) { return juce::ImageCache::getFromMemory (data, size); }

void text (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> area, float height, juce::Colour colour,
           juce::Justification where = juce::Justification::centred)
{
    g.setColour (colour);
    g.setFont (juce::FontOptions (height, juce::Font::bold));
    g.drawText (t, area, where, false);
}

enum Kind { comp, drive, mod, delay, reverb };
constexpr int blockOfKind[] = { CoroaAmpProcessor::compBlock, CoroaAmpProcessor::driveBlock, CoroaAmpProcessor::modBlock,
                                CoroaAmpProcessor::delayBlock, CoroaAmpProcessor::reverbBlock };
const char* const onIds[] = { "compOn", "driveOn", "modOn", "delayOn", "reverbOn" };
const char* const pedalNames[] = { "COMPRESSOR", "DRIVE", "MOD", "DELAY", "REVERB" };
const char* const shortNames[] = { "COMP", "DRIVE", "MOD", "DELAY", "REVERB" };
const char* const mods[] = { "chorus", "detune", "rotary", "tremolo" };
}

void drawTuner (juce::Graphics& g, juce::Rectangle<float> box, bool tuning, float pitch)
{
    g.setColour (juce::Colours::black.withAlpha (0.86f));
    g.fillRoundedRectangle (box, 16.0f);
    g.setColour (goldDim);
    g.drawRoundedRectangle (box, 16.0f, 1.5f);
    juce::String note = "-", info = tuning ? "toque uma corda" : "clique no bloco do afinador para ligar";
    float cents = 0.0f;
    if (tuning && pitch > 0.0f)
    {
        const float midi = 69.0f + 12.0f * std::log2 (pitch / 440.0f);
        const int nearest = juce::roundToInt (midi);
        cents = (midi - (float) nearest) * 100.0f;
        const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        note = names[((nearest % 12) + 12) % 12];
        info = juce::String (pitch, 1) + " Hz";
    }
    const bool inTune = note != "-" && std::abs (cents) < 4.0f;
    text (g, note, box.withTrimmedBottom (box.getHeight() * 0.42f), 96.0f, inTune ? green : cream);
    const float lineY = box.getY() + box.getHeight() * 0.72f, half = box.getWidth() * 0.4f;
    for (int c = -50; c <= 50; c += 10)
    {
        g.setColour (c == 0 ? green : cream.withAlpha (0.35f));
        g.fillRect (box.getCentreX() + half * (float) c / 50.0f - 1.0f, lineY - 10.0f, 2.0f, c == 0 ? 24.0f : 18.0f);
    }
    if (note != "-")
    {
        g.setColour (inTune ? green : gold);
        g.fillEllipse (box.getCentreX() + half * juce::jlimit (-50.0f, 50.0f, cents) / 50.0f - 9.0f, lineY - 7.0f, 18.0f, 18.0f);
    }
    text (g, info, box.withTrimmedTop (box.getHeight() - 40.0f), 14.0f, cream.withAlpha (0.7f));
}

// Botao pintado: texto, LED opcional, nao dispara com o botao direito (MIDI).
struct LiveView::Key final : juce::Component
{
    juce::String label;
    bool lit = false, led = false, pill = false;
    std::function<void()> onClick;

    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        if (pill) // chave LIVE / STUDIO, com a bolinha do lado do LIVE... STUDIO
        {
            g.setColour (juce::Colour (0xff2fae5a));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (juce::Colour (0xffd9bd72));
            g.fillEllipse (b.withWidth (b.getHeight()).reduced (2.0f));
            return;
        }
        g.setColour (panel);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (lit ? gold : cream.withAlpha (0.22f));
        g.drawRoundedRectangle (b, 7.0f, 1.3f);
        auto area = b;
        if (led)
        {
            const auto lamp = area.removeFromLeft (28.0f).withSizeKeepingCentre (10.0f, 10.0f);
            if (lit)
            {
                g.setColour (gold.withAlpha (0.35f));
                g.fillEllipse (lamp.expanded (4.0f));
            }
            g.setColour (lit ? juce::Colour (0xffffc857) : juce::Colour (0xff2c2a1c));
            g.fillEllipse (lamp);
        }
        text (g, label, area, juce::jmin (15.0f, b.getHeight() * 0.52f), cream);
    }
};

struct LiveView::Tuner final : juce::Component
{
    float pitch = 0.0f;
    std::function<void()> onClick;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }
    void paint (juce::Graphics& g) override { drawTuner (g, getLocalBounds().toFloat().reduced (2.0f), true, pitch); }
};

namespace
{
// knob desenhado no pedal pequeno: parametro, nome, centro e diametro (imagem 600x820)
// Medidas em pixels da imagem de referencia do pedalboard (live_board.png comeca em 38,22).
const juce::Point<float> boardOrigin (38.0f, 22.0f);
constexpr float boardW = 1494.0f, boardH = 712.0f;
const juce::Rectangle<float> pedalRect[] = { { 128, 137, 181, 290 }, { 396, 137, 180, 290 }, { 668, 109, 235, 334 },
                                             { 955, 139, 225, 289 }, { 1248, 136, 196, 292 } };
const juce::Rectangle<float> footRect (379, 498, 814, 167);

struct KnobSpot { const char* id; const char* name; float x, y, size, labelY; };
const std::vector<KnobSpot>& knobsFor (int kind)
{
    static const std::vector<KnobSpot> spots[] = {
        { { "compSustain", "SUSTAIN", 44, 45, 48, 80 }, { "compLevel", "LEVEL", 134, 45, 48, 80 },
          { "compAttack", "ATTACK", 44, 130, 48, 163 }, { "compBlend", "BLEND", 134, 130, 48, 163 } },
        // o nome DRIVE ja esta pintado embaixo do knob do meio
        { { "drive", "", 88, 115, 48, 0 }, { "driveLevel", "LEVEL", 132, 51, 48, 85 }, { "driveTone", "TONE", 45, 51, 48, 85 } },
        { { "Rate", "RATE", 62, 51, 58, 96 }, { "Depth", "DEPTH", 174, 51, 58, 96 }, { "Mix", "MIX", 117, 110, 58, 149 } },
        { { "delayTime", "TIME", 47, 52, 52, 86 }, { "delayFeedback", "FEEDBK", 124, 52, 52, 86 },
          { "delayMix", "MIX", 199, 52, 52, 86 }, { "delayTone", "TONE", 47, 132, 52, 168 },
          { "delayModDepth", "DEPTH", 124, 132, 52, 168 } },
        { { "reverbMix", "MIX", 38, 56, 36, 82 }, { "reverbSize", "SIZE", 83, 56, 36, 82 },
          { "reverbTone", "TONE", 127, 56, 36, 82 }, { "reverbPreDelay", "PRE", 171, 56, 36, 82 } } };
    return spots[kind];
}

// Knob recortado da referencia: a imagem fica parada (a luz nao gira) e o ponteiro anda.
struct BoardKnobLook final : juce::LookAndFeel_V4
{
    juce::Image image;
    juce::Colour mark;
    float from = 0.2f, to = 0.9f;

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const auto r = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (1.0f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (image, r);
        const float angle = startAngle + position * (endAngle - startAngle), radius = r.getWidth() * 0.5f;
        const auto c = r.getCentre();
        g.setColour (mark);
        g.drawLine ({ c.getPointOnCircumference (radius * from, angle), c.getPointOnCircumference (radius * to, angle) },
                    juce::jmax (1.6f, radius * 0.11f));
    }
};
}

// Um pedal do board: imagem 600x820, knobs, LED e footswitch. Clicar no corpo
// amplia; arrastar muda a ordem (ou tira do board, soltando fora).
class LivePedal final : public juce::Component, public MidiTargets, public RemovablePedal
{
public:
    std::function<void()> onOpen, onDrop, onRemove;
    std::function<void()> remover (juce::Component*) override { return onRemove; }
    std::function<void (int, int)> onDrag;

    LivePedal (CoroaAmpProcessor& p, int k) : processor (p), kind (k)
    {
        const char* data[] = { ArtData::live_comp_png, ArtData::live_drive_png, ArtData::live_mod_png,
                               ArtData::live_delay_png, ArtData::live_reverb_png };
        const int sizes[] = { ArtData::live_comp_pngSize, ArtData::live_drive_pngSize, ArtData::live_mod_pngSize,
                              ArtData::live_delay_pngSize, ArtData::live_reverb_pngSize };
        image = art (data[k], sizes[k]);
        look.image = k == delay ? art (ArtData::live_knob_gold_png, ArtData::live_knob_gold_pngSize)
                   : k == reverb ? art (ArtData::live_knob_silver_png, ArtData::live_knob_silver_pngSize)
                                 : art (ArtData::live_knob_black_png, ArtData::live_knob_black_pngSize);
        look.mark = k == delay || k == reverb ? juce::Colour (0xff1b160c) : juce::Colour (0xfff4f1e6);
        if (k == delay || k == reverb)
            look.to = 0.75f;
        for (size_t i = 0; i < knobsFor (k).size(); ++i)
        {
            auto* s = knobs.add (new juce::Slider());
            s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s->setLookAndFeel (&look);
            addAndMakeVisible (s);
        }
        attachments.resize (knobsFor (k).size());
        for (size_t i = 0; i < knobsFor (k).size(); ++i)
            bound.add ({});
        refresh();
    }

    ~LivePedal() override
    {
        for (auto* s : knobs)
            s->setLookAndFeel (nullptr);
    }

    void setPopupParent (juce::Component* parent)
    {
        for (auto* s : knobs)
            s->setPopupDisplayEnabled (true, true, parent);
    }

    // refaz as ligacoes e o desenho so quando algo visivel muda
    void refresh()
    {
        const auto& spots = knobsFor (kind);
        const int edited = juce::jlimit (0, 3, (int) processor.apvts.state.getProperty ("modView", 0));
        for (size_t i = 0; i < spots.size(); ++i)
        {
            const auto id = kind == mod ? juce::String (mods[edited]) + spots[i].id : juce::String (spots[i].id);
            if (id == bound[(int) i])
                continue;
            bound.set ((int) i, id);
            attachments[i].reset();
            knobs[(int) i]->getProperties().set ("midi", id);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                processor.apvts, id, *knobs[(int) i]);
        }
        juce::String now;
        now << (int) lit() << subtitle() << (int) beat() << edited;
        for (int i = 0; kind == mod && i < 4; ++i)
            now << (int) modOnState (i);
        if (now != shown)
        {
            shown = now;
            repaint();
        }
    }

    bool lit() const { return processor.apvts.getRawParameterValue (onIds[kind])->load() > 0.5f; }

    juce::String subtitle() const
    {
        auto value = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load(); };
        auto choice = [this] (const char* id) { return processor.apvts.getParameter (id)->getCurrentValueAsText(); };
        switch (kind)
        {
            case comp:  return juce::String (juce::roundToInt (value ("compSustain"))) + "%";
            case drive: return choice ("driveType").replace ("Overdrive", "Drive").replace ("Distortion", "Dist").toUpperCase()
                               + " " + juce::String (juce::roundToInt (value ("drive"))) + "%";
            case mod:
            {
                juce::StringArray on;
                for (int i = 0; i < 4; ++i)
                    if (modOnState (i))
                        on.add (juce::String (mods[i]).toUpperCase());
                return on.isEmpty() ? juce::String ("NENHUM") : on.size() > 1 ? juce::String (on.size()) + " EFEITOS" : on[0];
            }
            case delay: return juce::String (juce::roundToInt (processor.currentDelayMs.load())) + "ms";
            default:    return choice ("reverbType").toUpperCase() + " " + juce::String (juce::roundToInt (value ("reverbMix"))) + "%";
        }
    }

    void resized() override
    {
        const float s = unit();
        const auto& spots = knobsFor (kind);
        for (size_t i = 0; i < spots.size(); ++i)
            knobs[(int) i]->setBounds (juce::Rectangle<float> (spots[i].size * s, spots[i].size * s)
                                           .withCentre ({ spots[i].x * s, spots[i].y * s }).toNearestInt());
    }

    void paint (juce::Graphics& g) override
    {
        const float s = unit();
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (image, getLocalBounds().toFloat());
        if (! lit()) // desligado: um pouco mais escuro
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 11.0f * s);
        }
        for (const auto& k : knobsFor (kind))
            if (*k.name != 0)
                text (g, k.name, scaled (k.x - 40, k.labelY - 8, 80, 16), (kind == reverb ? 11.0f : 13.0f) * s, cream);

        if (kind == mod)
        {
            const int edited = juce::jlimit (0, 3, (int) processor.apvts.state.getProperty ("modView", 0));
            for (int i = 0; i < 4; ++i)
            {
                const auto r = modeArea (i);
                g.setColour (juce::Colour (0xff10251f).withAlpha (modOnState (i) ? 0.95f : 0.8f));
                g.fillRoundedRectangle (r, 4.0f * s);
                g.setColour (i == edited ? juce::Colour (0xffd8d56a) : cream.withAlpha (0.18f));
                g.drawRoundedRectangle (r, 4.0f * s, 1.4f * s);
                led (g, { r.getX() + 11 * s, r.getCentreY() }, 3.5f * s, modOnState (i), juce::Colour (0xff9dff6a));
                text (g, juce::String (mods[i]).toUpperCase(), r.withTrimmedLeft (18 * s), 11.0f * s, cream);
            }
        }

        const juce::Colour colours[] = { juce::Colour (0xff5dff6e), juce::Colour (0xffffc04a), juce::Colour (0xffffb02e),
                                         juce::Colour (0xff6cc4ff), juce::Colour (0xffd78cff) };
        const float radius = (kind == mod ? 5.0f : 8.0f) * s;
        led (g, { switchX() * s, ledY() * s }, radius, lit(), colours[kind]);
        if (hasTap())
            led (g, { tapX() * s, ledY() * s }, radius, beat(), colours[kind]);
        if (kind == reverb)
            led (g, { 104 * s, 17 * s }, 3.0f * s, lit(), colours[kind]);
        if (kind == mod || kind == delay)
        {
            const float y = kind == mod ? 316.0f : 270.0f;
            text (g, "LIGA", scaled (switchX() - 40, y, 80, 14), 11.0f * s, cream);
            text (g, "TAP", scaled (tapX() - 40, y, 80, 14), 11.0f * s, cream);
        }
    }

    juce::String midiTargetAt (juce::Point<float> p) const override
    {
        if (switchArea().contains (p)) return onIds[kind];
        if (hasTap() && tapArea().contains (p)) return "tap";
        for (int i = 0; kind == mod && i < 4; ++i)
            if (modeArea (i).contains (p))
                return juce::String (mods[i]) + "On";
        return {};
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pressedBody = dragging = false;
        if (e.mods.isPopupMenu())
            return;
        if (switchArea().contains (e.position))
            flip (onIds[kind]);
        else if (hasTap() && tapArea().contains (e.position))
            processor.tap();
        else
        {
            for (int i = 0; kind == mod && i < 4; ++i)
                if (modeArea (i).contains (e.position))
                {
                    // um toque liga/desliga o efeito e passa os knobs para ele
                    flip (juce::String (mods[i]) + "On");
                    processor.apvts.state.setProperty ("modView", i, nullptr);
                    refresh();
                    return;
                }
            pressedBody = true;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! pressedBody || (! dragging && e.getDistanceFromDragStart() < 10))
            return;
        dragging = true;
        // distancias na tela do board (o pedal se move e esta inclinado)
        const auto d = e.getEventRelativeTo (getParentComponent());
        onDrag (d.getDistanceFromDragStartX(), d.getDistanceFromDragStartY());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! pressedBody)
            return;
        pressedBody = false;
        if (std::exchange (dragging, false))
            onDrop();
        else
            onOpen();
    }

private:
    bool hasTap() const { return kind == mod || kind == delay; }
    bool modOnState (int i) const { return processor.apvts.getRawParameterValue (juce::String (mods[i]) + "On")->load() > 0.5f; }
    float unit() const { return (float) getWidth() / pedalRect[kind].getWidth(); }
    float switchX() const
    {
        const float x[] = { 89, 88, 62, 47, 104 };
        return x[kind];
    }
    float tapX() const { return kind == mod ? 174.0f : 197.0f; }
    float switchY() const
    {
        const float y[] = { 251, 251, 289, 246, 249 };
        return y[kind];
    }
    float ledY() const
    {
        const float y[] = { 209, 209, 253, 206, 209 };
        return y[kind];
    }
    static void led (juce::Graphics& g, juce::Point<float> c, float radius, bool on, juce::Colour colour)
    {
        auto circle = [c] (float r) { return juce::Rectangle<float> (2 * r, 2 * r).withCentre (c); };
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.65f), c.x, c.y,
                                                     colour.withAlpha (0.0f), c.x + radius * 3.2f, c.y, true));
            g.fillEllipse (circle (radius * 3.2f));
        }
        g.setColour (juce::Colour (0xff15110d));
        g.fillEllipse (circle (radius * 1.15f));
        g.setColour (on ? colour : colour.darker (2.6f));
        g.fillEllipse (circle (radius * 0.85f));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.75f : 0.15f));
        g.fillEllipse (circle (radius * 0.35f));
    }
    bool beat() const
    {
        return hasTap() && std::fmod (juce::Time::getMillisecondCounterHiRes(),
                                      juce::jmax (60.0, 60000.0 / processor.currentBpm.load())) < 90.0;
    }
    juce::Rectangle<float> scaled (float x, float y, float w, float h) const
    {
        const float s = unit();
        return { x * s, y * s, w * s, h * s };
    }
    // LED e footswitch juntos
    juce::Rectangle<float> switchArea() const { return scaled (switchX() - 30, ledY() - 10, 60, switchY() - ledY() + 40); }
    juce::Rectangle<float> tapArea() const { return scaled (tapX() - 30, ledY() - 10, 60, switchY() - ledY() + 40); }
    juce::Rectangle<float> modeArea (int i) const
    {
        return scaled (i % 2 == 0 ? 20.0f : 122.0f, i < 2 ? 156.0f : 178.0f, 94.0f, 20.0f);
    }
    void flip (const juce::String& id)
    {
        if (auto* param = processor.apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
            param->endChangeGesture();
        }
        refresh();
    }

    CoroaAmpProcessor& processor;
    const int kind;
    juce::Image image;
    BoardKnobLook look; // antes dos knobs: precisa viver mais que eles
    juce::OwnedArray<juce::Slider> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::StringArray bound;
    juce::String shown;
    bool pressedBody = false, dragging = false;
};

// Chave de alavanca (a mesma do cabecote): para cima = ligado.
struct LiveView::Switch final : juce::Component
{
    bool lit = false;
    std::function<void()> onClick;
    const juce::Image lever = art (ArtData::chave_png, ArtData::chave_pngSize);

    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }

    void paint (juce::Graphics& g) override
    {
        const float size = (float) juce::jmin (getWidth(), getHeight());
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (size, size);
        auto placed = juce::AffineTransform::scale (size / (float) lever.getWidth()).translated (r.getX(), r.getY());
        if (lit)
            placed = juce::AffineTransform::verticalFlip ((float) lever.getHeight()).followedBy (placed);
        g.drawImageTransformed (lever, placed);
    }
};

// Cenas no proprio board: botoes A-E ou o desenho de um controlador de pe
// (A B [numero] C D, com E = A+B e F = C+D, como no Chocolate MIDI).
struct LiveView::Scenes final : juce::Component, MidiTargets
{
    CoroaAmpProcessor& processor;
    juce::StringArray names;
    bool footswitch = false, tuning = false;
    int current = -1, number = 0;

    Scenes (CoroaAmpProcessor& p, juce::StringArray n) : processor (p), names (std::move (n)) {}

    static constexpr int count = 6; // cinco cenas e o afinador
    juce::String label (int i) const
    {
        return juce::String::charToString ((juce::juce_wchar) ('A' + i)) + "  " + (i < 5 ? names[i] : juce::String ("AFINADOR"));
    }
    bool active (int i) const { return i < 5 ? i == current : tuning; }

    const juce::Image foot = art (ArtData::live_foot_png, ArtData::live_foot_pngSize);

    // chaves 1-4 do controlador -> cena; entre os pares: DRIVE (1+2) e afinador (3+4)
    static constexpr int sceneOfSwitch[] = { 0, 1, 4, 3 };
    static constexpr float switchX[] = { 68.0f, 287.0f, 523.0f, 743.0f };

    float unit() const { return (float) getWidth() / footRect.getWidth(); }

    juce::Rectangle<float> area (int i) const // indices: 0-4 cenas, 5 afinador
    {
        const float s = unit();
        if (! footswitch)
        {
            const auto row = getLocalBounds().toFloat().withSizeKeepingCentre ((float) getWidth(), 44.0f);
            const float w = row.getWidth() / (float) count;
            return { row.getX() + w * (float) i + 4.0f, row.getY() + 4.0f, w - 8.0f, row.getHeight() - 8.0f };
        }
        for (int n = 0; n < 4; ++n)
            if (sceneOfSwitch[n] == i)
                return { (switchX[n] - 52.0f) * s, 45.0f * s, 104.0f * s, 118.0f * s };
        return { (i == 2 ? 142.0f : 594.0f) * s, 55.0f * s, 74.0f * s, 60.0f * s };
    }

    int indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < count; ++i)
            if (area (i).contains (p))
                return i;
        return -1;
    }

    static juce::String target (int i) { return i < 0 ? juce::String() : i < 5 ? "scene:" + juce::String (i) : juce::String ("tuner"); }
    juce::String midiTargetAt (juce::Point<float> p) const override { return target (indexAt (p)); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = e.mods.isPopupMenu() ? -1 : indexAt (e.position);
        if (i < 0)
            return;
        if (i < 5)
            processor.applyScene (i);
        else
            processor.tuning = ! processor.tuning.load();
        current = processor.getCurrentScene();
        tuning = processor.tuning.load();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (footswitch)
        {
            paintController (g);
            return;
        }
        for (int i = 0; i < count; ++i)
        {
            const auto r = area (i);
            g.setColour (active (i) ? gold : panel);
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (active (i) ? cream : goldDim);
            g.drawRoundedRectangle (r, 8.0f, 1.4f);
            text (g, label (i), r, juce::jmin (15.0f, r.getWidth() * 0.12f), active (i) ? dark : cream);
        }
    }

    // digito de sete segmentos, inclinado como o do mostrador
    static void drawDigit (juce::Graphics& g, int digit, float x, float y)
    {
        const int lit[] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
        const float w = 18.0f, h = 34.0f, th = 4.2f;
        const juce::Rectangle<float> segments[] = {
            { x + 1, y, w - 2, th }, { x + w - th, y + 1, th, h / 2 - 1 }, { x + w - th, y + h / 2, th, h / 2 - 1 },
            { x + 1, y + h - th, w - 2, th }, { x, y + h / 2, th, h / 2 - 1 }, { x, y + 1, th, h / 2 - 1 },
            { x + 1, y + h / 2 - th / 2, w - 2, th } };
        const auto lean = juce::AffineTransform::shear (-0.12f, 0.0f).translated (0.12f * (y + h * 0.5f), 0.0f);
        for (int n = 0; n < 7; ++n)
        {
            juce::Path bar;
            bar.addRoundedRectangle (segments[n], 1.6f);
            g.setColour ((lit[digit] >> n & 1) != 0 ? juce::Colour (0xffe4efff) : juce::Colour (0xff131d36));
            g.fillPath (bar, lean);
        }
    }

    void paintController (juce::Graphics& g)
    {
        const auto blue = juce::Colour (0xff4d8dff), silk = juce::Colour (0xffe4e4e4);
        g.addTransform (juce::AffineTransform::scale (unit())); // pixels da referencia
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImageAt (foot, 0, 0);

        text (g, "PEDAL", { 590.0f, 7.0f, 64.0f, 16.0f }, 12.0f, silk);
        text (g, "COROA", { 690.0f, 11.0f, 104.0f, 28.0f }, 27.0f, silk);
        text (g, "HOST", { 152.0f, 94.0f, 54.0f, 14.0f }, 11.5f, silk);

        auto ring = [&g, blue] (float x)
        {
            const juce::Rectangle<float> r (x - 31.0f, 51.0f, 62.0f, 62.0f);
            g.setColour (blue.withAlpha (0.9f));
            g.drawEllipse (r, 2.4f);
            g.setColour (blue.withAlpha (0.25f));
            g.drawEllipse (r.expanded (4.0f), 5.0f);
        };
        for (int n = 0; n < 4; ++n)
            if (current == sceneOfSwitch[n] || (current == 2 && n < 2)) // DRIVE = 1+2
                ring (switchX[n]);
        if (tuning)
        {
            g.setColour (blue.withAlpha (0.4f));
            g.fillEllipse (620.0f, 71.0f, 22.0f, 22.0f);
            g.setColour (juce::Colour (0xffd6e6ff));
            g.fillEllipse (626.5f, 77.5f, 9.0f, 9.0f);
        }

        const int shown = juce::jlimit (0, 999, number); // numero do preset
        drawDigit (g, shown / 100, 374.0f, 66.0f);
        drawDigit (g, shown / 10 % 10, 398.0f, 66.0f);
        drawDigit (g, shown % 10, 422.0f, 66.0f);
    }
};

// Bloco ampliado: so ele, na frente do board escurecido. Clique fora para fechar.
struct LiveView::Zoom final : juce::Component, RemovablePedal
{
    std::unique_ptr<juce::Component> panel;
    float aspect = 1.0f;
    bool pedal = false;
    std::function<void()> onClose, onRemove;
    juce::ComponentAnimator animator;

    std::function<void()> remover (juce::Component* clicked) override
    {
        return clicked != this ? onRemove : std::function<void()>();
    }

    juce::Rectangle<int> target() const
    {
        const auto space = getLocalBounds().reduced (30, 16);
        const float height = juce::jmin ((float) space.getHeight(), (float) space.getWidth() / aspect);
        return juce::Rectangle<int> (juce::roundToInt (height * aspect), juce::roundToInt (height))
                   .withCentre (space.getCentre());
    }

    // o bloco cresce a partir de onde estava no board
    void open (juce::Rectangle<int> from)
    {
        if (! isShowing() || from.isEmpty())
            return;
        panel->setBounds (from);
        animator.animateComponent (panel.get(), target(), 1.0f, 170, false, 1.0, 0.0);
    }

    void resized() override
    {
        if (panel == nullptr)
            return;
        animator.cancelAllAnimations (false);
        panel->setBounds (target());
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.62f));
        if (pedal)
            juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 44, { 0, 14 })
                .drawForRectangle (g, panel->getBounds().reduced (16));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            onClose();
    }
};

LiveView::LiveView (CoroaAmpProcessor& p, Actions a) : processor (p), actions (std::move (a))
{
    setOpaque (true);
    logo = art (ArtData::logo_png, ArtData::logo_pngSize);
    amp = art (ArtData::amp_png, ArtData::amp_pngSize);
    cab = art (ArtData::cab_png, ArtData::cab_pngSize);
    for (int k = 0; k < 5; ++k)
    {
        auto& pedal = pedals[(size_t) k];
        pedal = std::make_unique<LivePedal> (processor, k);
        pedal->onOpen = [this, k] { openZoom (blockOfKind[k]); };
        pedal->onDrag = [this, k] (int dx, int dy) { dragPedal (k, dx, dy); };
        pedal->onDrop = [this, k] { dropPedal (k); };
        pedal->onRemove = removeLater (blockOfKind[k]);
        pedal->setPopupParent (this);
        addChildComponent (*pedal);
    }

    auto key = [this] (std::unique_ptr<Key>& k, const juce::String& label, const juce::String& midi, std::function<void()> click)
    {
        k = std::make_unique<Key>();
        k->label = label;
        k->onClick = std::move (click);
        if (midi.isNotEmpty())
            k->getProperties().set ("midi", midi);
        addAndMakeVisible (*k);
    };
    key (preset, {}, {}, [this] { actions.presets(); });
    key (tap, "TAP", "tap", [this] { processor.tap(); });
    key (tempo, "TAP TEMPO", "tap", [this] { processor.tap(); });
    key (menu, "MENU", {}, [this] { actions.menu(); });
    key (modeSwitch, {}, {}, [this] { actions.studio(); });
    key (tuner, "TUNER / MUTE", "tuner", [this] { processor.tuning = ! processor.tuning.load(); });
    key (restore, "+ PEDAL", {}, [this] { restoreMenu(); });
    key (gateKey, "GATE", "gateOn", [this] { toggle ("gateOn"); });
    for (auto* k : { tuner.get(), tempo.get(), gateKey.get() })
        k->led = true;
    modeSwitch->pill = true;

    auto lever = [this] (std::unique_ptr<Switch>& s, const char* id)
    {
        s = std::make_unique<Switch>();
        s->getProperties().set ("midi", id);
        s->onClick = [this, id] { toggle (id); };
        addAndMakeVisible (*s);
    };
    lever (ampKey, "ampOn");
    lever (cabKey, "cabOn");

    footswitch = processor.footswitchView();
    sceneBar = std::make_unique<Scenes> (processor, actions.sceneNames);
    sceneBar->footswitch = footswitch;
    addAndMakeVisible (*sceneBar);
    key (sceneStyle, footswitch ? "BOTOES" : "CHOCOLATE", {}, [this]
    {
        footswitch = ! footswitch;
        processor.setFootswitchView (footswitch);
        sceneBar->footswitch = footswitch;
        sceneStyle->label = footswitch ? "BOTOES" : "CHOCOLATE";
        resized();
        repaint();
    });

    tunerBox = std::make_unique<Tuner>();
    tunerBox->onClick = [this] { processor.tuning = false; };
    addChildComponent (*tunerBox);

    for (auto* s : { &input, &gate, &volume })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (s);
    }
    input.getProperties().set ("midi", "inputGain");
    gate.getProperties().set ("midi", "gate");
    inputA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, "inputGain", input);
    gateA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, "gate", gate);
    volume.setRange (CoroaAmpProcessor::minVolumeDb, CoroaAmpProcessor::maxVolumeDb, 0.5);
    volume.setSkewFactorFromMidPoint (0.0);
    volume.setTextValueSuffix (" dB");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.onValueChange = [this] { processor.setVolume ((float) volume.getValue()); };
}

LiveView::~LiveView() = default;

bool LiveView::isOn (const char* id) const { return processor.apvts.getRawParameterValue (id)->load() > 0.5f; }

void LiveView::toggle (const char* id)
{
    if (auto* param = processor.apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
        param->endChangeGesture();
    }
}

// Pedal tirado do board: fica desligado e escondido (vai junto no preset).
bool LiveView::isRemoved (int block) const
{
    return (((int) processor.apvts.state.getProperty ("removed", 0)) & (1 << block)) != 0;
}

void LiveView::setRemoved (int block, bool removed)
{
    int mask = processor.apvts.state.getProperty ("removed", 0);
    mask = removed ? mask | (1 << block) : mask & ~(1 << block);
    processor.apvts.state.setProperty ("removed", mask, nullptr);
    for (int k = 0; k < 5; ++k)
        if (blockOfKind[k] == block && isOn (onIds[k]) == removed)
            toggle (onIds[k]);
}

void LiveView::restoreMenu()
{
    juce::PopupMenu list;
    for (int k = 0; k < 5; ++k)
        if (isRemoved (blockOfKind[k]))
            list.addItem (k + 1, juce::String ("Colocar ") + pedalNames[k]);
    list.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (restore.get()),
        [safe = juce::Component::SafePointer<LiveView> (this)] (int choice)
        {
            if (safe != nullptr && choice > 0)
            {
                safe->setRemoved (blockOfKind[choice - 1], false);
                safe->refresh (0.0f);
            }
        });
}

std::vector<int> LiveView::shownKinds() const
{
    std::vector<int> kinds;
    for (int block : processor.getOrder())
        for (int k = 0; k < 5; ++k)
            if (blockOfKind[k] == block && ! isRemoved (block))
                kinds.push_back (k);
    return kinds;
}

// puxado bem para cima ou para baixo
bool LiveView::draggedAway (int kind) const
{
    const auto& pedal = *pedals[(size_t) kind];
    return std::abs (pedal.getY() - dragHome.y) > pedal.getHeight() * 3 / 10;
}

void LiveView::dragPedal (int kind, int dx, int dy)
{
    animator.cancelAnimation (pedals[(size_t) kind].get(), false);
    auto& pedal = *pedals[(size_t) kind];
    const auto order = dragKind == kind ? dragOrder : shownKinds();
    if (dragKind != kind)
    {
        dragKind = kind;
        dragOrder = order;
        dragHome = pedal.getPosition();
        pedal.toFront (false);
    }
    pedal.setTopLeftPosition (dragHome.x + dx, dragHome.y + dy);

    // a posicao e decidida pelo centro do pedal arrastado em relacao aos outros
    auto next = order;
    next.erase (std::remove (next.begin(), next.end(), kind), next.end());
    const bool away = draggedAway (kind); // os outros ja fecham o espaco
    pedal.setAlpha (away ? 0.45f : 1.0f);
    if (! away)
    {
        size_t at = 0;
        while (at < next.size() && pedals[(size_t) next[at]]->getBounds().getCentreX() < pedal.getBounds().getCentreX())
            ++at;
        next.insert (next.begin() + (long) at, kind);
    }
    if (next != dragOrder)
    {
        dragOrder = next;
        layoutPedals (true);
    }
    repaint (boardArea);
}

void LiveView::dropPedal (int kind)
{
    if (dragKind != kind)
        return;
    const bool away = draggedAway (kind);
    const auto order = dragOrder;
    pedals[(size_t) kind]->setAlpha (1.0f);
    dragKind = -1;
    if (away)
        setRemoved (blockOfKind[kind], true);
    else
    {
        // o amp fica na mesma posicao da cadeia; os pedais ocupam as outras
        auto full = processor.getOrder();
        std::vector<int> blocks;
        for (int k : order)
            blocks.push_back (blockOfKind[k]);
        size_t n = 0;
        for (auto& block : full)
            if (block != CoroaAmpProcessor::ampBlock && ! isRemoved (block) && n < blocks.size())
                block = blocks[n++];
        processor.setOrder (full);
    }
    layoutPedals (true);
    repaint (boardArea);
}

std::function<void()> LiveView::removeLater (int block)
{
    return [safe = juce::Component::SafePointer<LiveView> (this), block]
    {
        juce::MessageManager::callAsync ([safe, block]
        {
            if (safe == nullptr)
                return;
            safe->closeZoom();
            safe->setRemoved (block, true);
            safe->refresh (0.0f);
        });
    };
}

void LiveView::openZoom (int block)
{
    closeZoom();
    auto box = std::make_unique<Zoom>();
    box->panel = actions.zoom (block, box->aspect);
    juce::Rectangle<int> from = block == CoroaAmpProcessor::ampBlock ? ampThumb : block < 0 ? cabThumb : juce::Rectangle<int>();
    for (int k = 0; k < 5; ++k)
        if (blockOfKind[k] == block)
        {
            box->pedal = true;
            box->onRemove = removeLater (block);
            from = pedals[(size_t) k]->getBounds();
        }
    // fecha depois do clique terminar
    box->onClose = [safe = juce::Component::SafePointer<LiveView> (this)]
    {
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr)
                safe->closeZoom();
        });
    };
    zoomBox = std::move (box);
    addAndMakeVisible (*zoomBox);
    zoomBox->addAndMakeVisible (*zoomBox->panel);
    const auto area = getLocalBounds().withTrimmedTop (header.getHeight()).withTrimmedBottom (footer.getHeight());
    zoomBox->setBounds (area);
    zoomBox->open (from - area.getPosition());
}

void LiveView::closeZoom() { zoomBox.reset(); }

void LiveView::refresh (float pitch)
{
    const auto files = CoroaAmpProcessor::presetFiles();
    const auto name = processor.getPresetName();
    int index = -1;
    for (int i = 0; i < files.size(); ++i)
        if (files[i].getFileNameWithoutExtension() == name)
            index = i;
    preset->label = index < 0 ? juce::String ("SEM PRESET")
                              : juce::String (index + 1).paddedLeft ('0', 2) + " - " + name.toUpperCase();
    ampKey->lit = isOn ("ampOn");
    cabKey->lit = isOn ("cabOn");
    gateKey->lit = isOn ("gateOn");
    gate.setAlpha (gateKey->lit ? 1.0f : 0.4f);
    const bool tuning = processor.tuning.load();
    tuner->lit = tuning;
    if (sceneBar->current != processor.getCurrentScene() || sceneBar->tuning != tuning || sceneBar->number != index + 1)
    {
        sceneBar->current = processor.getCurrentScene();
        sceneBar->tuning = tuning;
        sceneBar->number = index + 1;
        sceneBar->repaint();
    }
    tempo->lit = std::fmod (juce::Time::getMillisecondCounterHiRes(), 60000.0 / processor.currentBpm.load()) < 90.0;
    volume.setValue (processor.getVolume(), juce::dontSendNotification);
    for (auto* k : { preset.get(), gateKey.get(), tuner.get(), tempo.get() })
        k->repaint();
    ampKey->repaint();
    cabKey->repaint();

    // pedal religado por cena, MIDI ou STUDIO volta para o board
    bool anyRemoved = false;
    for (int k = 0; k < 5; ++k)
    {
        if (isRemoved (blockOfKind[k]) && isOn (onIds[k]))
            setRemoved (blockOfKind[k], false);
        const bool removed = isRemoved (blockOfKind[k]);
        anyRemoved |= removed;
        pedals[(size_t) k]->setVisible (! removed);
        pedals[(size_t) k]->refresh();
    }
    restore->setVisible (anyRemoved);
    if (dragKind < 0)
        layoutPedals(); // a ordem pode ter mudado

    tunerBox->setVisible (tuning);
    if (tuning)
    {
        tunerBox->pitch = pitch;
        tunerBox->toFront (false);
        tunerBox->repaint();
    }
    if (zoomBox != nullptr)
    {
        zoomBox->toFront (false);
        zoomBox->panel->repaint();
    }

    juce::String now;
    for (int block : processor.getOrder())
        now << block;
    for (int k : shownKinds())
        now << k << pedals[(size_t) k]->subtitle();
    now << (int) ampKey->lit << (int) cabKey->lit << name;
    if (now != status)
    {
        status = now;
        repaint();
    }
    // ponteiro do VU: -36 dB a 0 dB, com a inercia de um VU de verdade
    const float level = juce::Decibels::gainToDecibels (processor.outputLevel.load(), -60.0f);
    vu += (juce::jlimit (0.0f, 1.0f, (level + 36.0f) / 36.0f) - vu) * 0.3f;
    repaint (header); // medidores, BPM e CPU
}

juce::AffineTransform LiveView::toScreen() const // pixels da referencia -> tela
{
    const float s = juce::jmin ((float) boardArea.getWidth() / boardW, (float) boardArea.getHeight() / boardH);
    return juce::AffineTransform::translation (-boardOrigin.x, -boardOrigin.y).scaled (s)
               .translated ((float) boardArea.getX() + ((float) boardArea.getWidth() - boardW * s) * 0.5f,
                            (float) boardArea.getY() + ((float) boardArea.getHeight() - boardH * s) * 0.5f);
}

void LiveView::layoutPedals (bool animate)
{
    if (boardArea.isEmpty())
        return;
    const auto kinds = dragKind >= 0 ? dragOrder : shownKinds();
    // folgas da referencia: menor junto do delay, que tem as entradas por cima
    auto gap = [] (int a, int b) { return b == delay ? 52.0f : a == delay ? 68.0f : a == comp && b == drive ? 88.0f : 92.0f; };
    float span = 0.0f;
    for (size_t i = 0; i < kinds.size(); ++i)
        span += pedalRect[kinds[i]].getWidth() + (i > 0 ? gap (kinds[i - 1], kinds[i]) : 0.0f);
    float x = 786.0f - span * 0.5f;
    for (size_t i = 0; i < kinds.size(); ++i)
    {
        const int k = kinds[i];
        if (i > 0)
            x += gap (kinds[i - 1], k);
        const auto target = pedalRect[k].withX (x).transformedBy (toScreen()).toNearestInt();
        x += pedalRect[k].getWidth();
        if (k == dragKind)
            continue;
        auto& pedal = *pedals[(size_t) k];
        if (animate && isShowing())
            animator.animateComponent (&pedal, target, 1.0f, 140, false, 1.0, 0.0);
        else if (! animator.isAnimating (&pedal))
            pedal.setBounds (target);
    }
}

void LiveView::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop (72);
    strip = area.removeFromTop (60);
    footer = area.removeFromBottom (100);
    boardArea = area.reduced (12, 4);

    // uma linha so: logo, preset, IN/OUT, VU, BPM, TAP, CPU, MENU e LIVE / STUDIO
    auto row = header.withSizeKeepingCentre (header.getWidth(), 36).withTrimmedRight (12).withTrimmedLeft (196);
    auto toggleArea = row.removeFromRight (190);
    modeSwitch->setBounds (toggleArea.withTrimmedLeft (84).removeFromLeft (46).withSizeKeepingCentre (46, 24));
    menu->setBounds (row.removeFromRight (70).reduced (4, 2));
    cpuArea = row.removeFromRight (72);
    tap->setBounds (row.removeFromRight (50).reduced (2, 2));
    bpmArea = row.removeFromRight (92).reduced (4, 2);
    vuArea = getWidth() >= 1100 ? row.removeFromRight (108).withSizeKeepingCentre (100, 44) : juce::Rectangle<int>();
    meterArea = row.removeFromRight (148).withSizeKeepingCentre (140, 38);
    preset->setBounds (row.reduced (6, 0).withSizeKeepingCentre (juce::jmin (300, row.getWidth() - 12), 36));

    // aba do AMP & CAB pendurada no cabecalho
    tabArea = juce::Rectangle<int> (360, 60).withCentre ({ getWidth() / 2, header.getBottom() + 30 });
    auto tab = tabArea.withTrimmedTop (18).reduced (30, 2);
    tab.removeFromLeft (46); // "HEAD"
    ampKey->setBounds (tab.removeFromLeft (40));
    ampThumb = tab.removeFromLeft (74);
    tab.removeFromLeft (52); // "CAB"
    cabKey->setBounds (tab.removeFromLeft (40));
    cabThumb = tab.removeFromLeft (52);
    restore->setBounds (boardArea.getRight() - 112, strip.getBottom() - 34, 104, 28);

    auto foot = footer.reduced (24, 8);
    auto left = foot.removeFromLeft (140);
    input.setBounds (left.removeFromRight (76));
    auto volumeArea = foot.removeFromRight (160);
    volume.setBounds (volumeArea.removeFromRight (76));
    auto gateArea = foot.removeFromRight (180);
    gate.setBounds (gateArea.removeFromRight (76));
    gateKey->setBounds (gateArea.removeFromRight (90).withSizeKeepingCentre (86, 34));
    auto centre = foot.withSizeKeepingCentre (juce::jmin (380, foot.getWidth()), foot.getHeight());
    presetLine = centre.removeFromBottom (24);
    auto keys = centre.withSizeKeepingCentre (centre.getWidth(), 40);
    tuner->setBounds (keys.removeFromLeft (keys.getWidth() / 2).reduced (6, 0));
    tempo->setBounds (keys.reduced (6, 0));

    sceneBar->setBounds (footRect.transformedBy (toScreen()).toNearestInt());
    sceneStyle->setBounds (juce::Rectangle<float> (1300, 566, 128, 38).transformedBy (toScreen()).toNearestInt());

    layoutPedals();
    tunerBox->setBounds (boardArea.withSizeKeepingCentre (520, juce::jmin (260, boardArea.getHeight())));
    if (zoomBox != nullptr)
        zoomBox->setBounds (getLocalBounds().withTrimmedTop (header.getHeight()).withTrimmedBottom (footer.getHeight()));
}

void LiveView::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    if (ampThumb.expanded (4).contains (e.getPosition()))
        openZoom (CoroaAmpProcessor::ampBlock);
    else if (cabThumb.expanded (4).contains (e.getPosition()))
        openZoom (-1);
}

namespace
{
// cabo preto com um brilho fino, em pixels da referencia
void drawCable (juce::Graphics& g, const juce::Path& cable, float width = 11.0f)
{
    const juce::PathStrokeType::JointStyle joint = juce::PathStrokeType::curved;
    const juce::PathStrokeType::EndCapStyle cap = juce::PathStrokeType::rounded;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.strokePath (cable, juce::PathStrokeType (width + 1.0f, joint, cap), juce::AffineTransform::translation (3.0f, 5.0f));
    g.setColour (juce::Colour (0xff121212));
    g.strokePath (cable, juce::PathStrokeType (width, joint, cap));
    g.setColour (juce::Colour (0xff4a4a47));
    g.strokePath (cable, juce::PathStrokeType (width * 0.22f, joint, cap), juce::AffineTransform::translation (-1.2f, -1.2f));
}

// plugue recortado: o ponto "anchor" da imagem vai para "at"; espelhado para o outro lado
void drawPlug (juce::Graphics& g, const juce::Image& plug, juce::Point<float> anchor, juce::Point<float> at, bool mirrored)
{
    g.setOpacity (1.0f);
    g.drawImageTransformed (plug, juce::AffineTransform::translation (-anchor.x, -anchor.y)
                                      .scaled (mirrored ? -1.0f : 1.0f, 1.0f).translated (at.x, at.y));
}

// onde o cabo entra em cada lado do pedal: plugue lateral (cabo sobe) ou por cima (delay)
struct Jack
{
    juce::Point<float> base, tip, out; // base no pedal, ponta do plugue e direcao do cabo
    bool top;
};
Jack jackOf (int kind, juce::Rectangle<float> r, bool output) // r em pixels da referencia
{
    if (kind == delay)
    {
        const juce::Point<float> base (r.getX() + (output ? 188.0f : 57.0f), r.getY());
        const float side = output ? 1.0f : -1.0f;
        return { base, base.translated (53.0f * side, -27.0f), { side, 0.0f }, true };
    }
    const float inY[] = { 97, 97, 106, 0, 69 }, outY[] = { 97, 163, 106, 0, 124 };
    const float side = output ? 1.0f : -1.0f;
    const juce::Point<float> base (output ? r.getRight() : r.getX(), r.getY() + (output ? outY[kind] : inY[kind]));
    return { base, base.translated (29.5f * side, -51.0f), { 0.0f, -1.0f }, false };
}
}

// Cabos e plugues, seguindo a posicao atual de cada pedal (pintados sob os pedais).
void LiveView::paintWiring (juce::Graphics& g)
{
    const auto kinds = dragKind >= 0 ? dragOrder : shownKinds();
    const auto side = art (ArtData::live_plug_side_png, ArtData::live_plug_side_pngSize),
               top = art (ArtData::live_plug_top_png, ArtData::live_plug_top_pngSize),
               dc = art (ArtData::live_plug_dc_png, ArtData::live_plug_dc_pngSize);
    const auto screen = toScreen(), back = screen.inverted();
    auto where = [this, back] (int k) { return pedals[(size_t) k]->getBounds().toFloat().transformedBy (back); };
    auto plug = [&] (const Jack& j, bool output)
    {
        if (j.top)
            drawPlug (g, top, { 55.0f, 39.0f }, j.base, output);
        else
            drawPlug (g, side, { 1.0f, 54.0f }, j.base, ! output);
    };

    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (screen);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    // sombra de cada caixa no board
    for (int k : kinds)
    {
        juce::Path box;
        box.addRoundedRectangle (where (k).reduced (3.0f), 12.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.85f), 22, { 5, 11 }).drawForPath (g, box);
    }

    // fontes dos pedais e os dois cabos do controlador
    const float dcX[] = { 96, 92, 118, 112, 94 };
    for (int k : kinds)
    {
        const auto r = where (k);
        const juce::Point<float> base (r.getX() + dcX[k], r.getY());
        juce::Path wire;
        wire.startNewSubPath (base.translated (52.0f, -27.0f));
        wire.cubicTo (base.translated (90.0f, -28.0f), base.translated (115.0f, -48.0f), { base.x + 145.0f, 70.0f });
        drawCable (g, wire, 4.0f);
        drawPlug (g, dc, { 55.0f, 38.0f }, base.translated (0.0f, 1.0f), true);
    }
    if (footswitch)
        for (const float x : { 511.0f, 1000.0f })
        {
            juce::Path wire;
            wire.startNewSubPath (x - 52.0f, 471.0f);
            wire.cubicTo (x - 80.0f, 469.0f, x - 95.0f, 455.0f, x - 104.0f, 420.0f);
            drawCable (g, wire, 7.0f);
            drawPlug (g, dc, { 55.0f, 37.0f }, { x, 497.0f }, false);
        }

    if (! kinds.empty())
    {
        const auto first = jackOf (kinds.front(), where (kinds.front()), false);
        juce::Path in; // cabo da guitarra, vindo por tras da moldura
        in.startNewSubPath (first.tip);
        in.cubicTo (first.tip + first.out * 55.0f, { first.tip.x + 50.0f, 92.0f }, { first.tip.x + 118.0f, 68.0f });
        drawCable (g, in);
        plug (first, false);
    }
    for (size_t i = 0; i + 1 < kinds.size(); ++i)
    {
        const auto a = jackOf (kinds[i], where (kinds[i]), true), b = jackOf (kinds[i + 1], where (kinds[i + 1]), false);
        auto reach = [] (const Jack& from, const Jack& to)
        {
            if (from.top)
                return 70.0f;
            return to.top ? 75.0f : 105.0f; // laco em U entre dois plugues laterais
        };
        juce::Path cable;
        cable.startNewSubPath (a.tip);
        cable.cubicTo (a.tip + a.out * reach (a, b), b.tip + b.out * reach (b, a), b.tip);
        drawCable (g, cable);
        plug (a, true);
        plug (b, false);
        if (kinds[i] == drive) // fita azul no cabo, como na referencia
        {
            g.setColour (juce::Colour (0xff2c6fb7));
            juce::Path band; // acompanha a curva do cabo
            band.startNewSubPath (cable.getPointAlongPath (2.0f));
            for (float d = 6.0f; d <= 34.0f; d += 4.0f)
                band.lineTo (cable.getPointAlongPath (d));
            g.strokePath (band, juce::PathStrokeType (14.0f, juce::PathStrokeType::curved));
        }
    }
}

void LiveView::paint (juce::Graphics& g)
{
    g.fillAll (dark);
    const auto back = art (ArtData::fundo_jpg, ArtData::fundo_jpgSize);
    g.setOpacity (1.0f);
    g.drawImage (back, getLocalBounds().toFloat(), juce::RectanglePlacement::fillDestination);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (header);
    g.fillRect (footer);
    g.setColour (goldDim.withAlpha (0.55f));
    g.fillRect (header.withTrimmedTop (header.getHeight() - 1));
    g.fillRect (footer.withHeight (1));

    // aba do AMP & CAB
    {
        const auto t = tabArea.toFloat();
        juce::Path tab;
        tab.startNewSubPath (t.getX(), (float) header.getBottom());
        tab.lineTo (t.getRight(), (float) header.getBottom());
        tab.quadraticTo (t.getRight() - 16.0f, t.getBottom(), t.getRight() - 40.0f, t.getBottom());
        tab.lineTo (t.getX() + 40.0f, t.getBottom());
        tab.quadraticTo (t.getX() + 16.0f, t.getBottom(), t.getX(), (float) header.getBottom());
        g.setColour (panel);
        g.fillPath (tab);
        g.setColour (goldDim.withAlpha (0.6f));
        g.strokePath (tab, juce::PathStrokeType (1.0f));
        text (g, "AMP & CAB (BYPASS)", t.withTrimmedTop (1.0f).withHeight (18.0f), 12.0f, cream);
        text (g, "HEAD", juce::Rectangle<float> ((float) ampKey->getX() - 48.0f, (float) ampKey->getY(), 44.0f,
                                                 (float) ampKey->getHeight()), 12.0f, cream);
        text (g, "CAB", juce::Rectangle<float> ((float) cabKey->getX() - 44.0f, (float) cabKey->getY(), 40.0f,
                                                (float) cabKey->getHeight()), 12.0f, cream);
        g.setOpacity (isOn ("ampOn") ? 1.0f : 0.35f);
        g.drawImageWithin (amp, ampThumb.getX(), ampThumb.getY(), ampThumb.getWidth(), ampThumb.getHeight(),
                           juce::RectanglePlacement::centred);
        g.setOpacity (isOn ("cabOn") ? 1.0f : 0.35f);
        g.drawImageWithin (cab, cabThumb.getX(), cabThumb.getY(), cabThumb.getWidth(), cabThumb.getHeight(),
                           juce::RectanglePlacement::centred);
    }

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImageWithin (logo, 16, 2, 170, 50, juce::RectanglePlacement::centred);
    const juce::Rectangle<float> badge (56.0f, 52.0f, 90.0f, 16.0f);
    g.setColour (panel);
    g.fillRoundedRectangle (badge, 4.0f);
    text (g, "LIVE MODE", badge, 11.0f, cream);

    const auto switchBounds = modeSwitch->getBounds().toFloat();
    text (g, "LIVE MODE", switchBounds.withX (switchBounds.getX() - 86.0f).withWidth (80.0f), 12.5f, cream);
    text (g, "STUDIO", switchBounds.withX (switchBounds.getRight() + 6.0f).withWidth (60.0f), 12.5f, cream.withAlpha (0.55f));

    // medidores IN / OUT: duas fileiras de barrinhas
    const auto meter = meterArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (meter, 5.0f);
    for (int m = 0; m < 2; ++m)
    {
        const float level = juce::jlimit (0.0f, 1.0f, m == 0 ? processor.inputLevel.load() : processor.outputLevel.load());
        const float y = meter.getY() + 7.0f + 15.0f * (float) m;
        text (g, m == 0 ? "IN" : "OUT", { meter.getX() + 2.0f, y, 28.0f, 9.0f }, 9.0f, cream.withAlpha (0.7f));
        for (int i = 0; i < 25; ++i)
        {
            const bool lit = level > (float) i / 25.0f + 0.005f;
            const auto colour = i > 21 ? red : i > 17 ? juce::Colour (0xffffc23c) : green;
            g.setColour (lit ? colour : colour.withAlpha (0.14f));
            g.fillRect (meter.getX() + 32.0f + 4.1f * (float) i, y, 2.6f, 9.0f);
        }
    }
    if (! vuArea.isEmpty())
        paintVu (g, vuArea.toFloat());

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (bpmArea.toFloat(), 5.0f);
    text (g, "BPM: " + juce::String (juce::roundToInt (processor.currentBpm.load())), bpmArea.toFloat(), 13.0f, cream);
    text (g, "CPU: " + juce::String (juce::roundToInt (processor.cpuLoad() * 100.0)) + "%", cpuArea.toFloat(), 12.5f, cream);

    // o case, com a mesma proporcao da referencia
    const auto board = art (ArtData::live_board_png, ArtData::live_board_pngSize);
    g.setOpacity (1.0f);
    g.drawImageTransformed (board, juce::AffineTransform::translation (boardOrigin.x, boardOrigin.y).followedBy (toScreen()));

    paintWiring (g);

    if (shownKinds().empty())
        text (g, "Board vazio: toque em + PEDAL", boardArea.toFloat(), 18.0f, cream.withAlpha (0.6f));
    else if (dragKind >= 0) // arrastando: mostra onde o AMP entra na cadeia
    {
        int pre = 0;
        for (int block : processor.getOrder())
        {
            if (block == CoroaAmpProcessor::ampBlock)
                break;
            pre += isRemoved (block) ? 0 : 1;
        }
        const auto& kinds = dragOrder;
        const auto at = [this, &kinds] (int i) { return pedals[(size_t) kinds[(size_t) i]]->getBounds().toFloat(); };
        const float x = pre <= 0 ? at (0).getX() - 20.0f
                      : pre >= (int) kinds.size() ? at ((int) kinds.size() - 1).getRight() + 20.0f
                                                  : (at (pre - 1).getRight() + at (pre).getX()) * 0.5f;
        const auto plate = juce::Rectangle<float> (40.0f, 18.0f)
                               .withCentre ({ x, juce::Point<float> (0, 462).transformedBy (toScreen()).y });
        g.setColour (juce::Colour (0xffb9974a));
        g.fillRoundedRectangle (plate, 3.0f);
        text (g, "AMP", plate, 11.0f, dark);
    }

    const float footY = (float) footer.getY(), footH = (float) footer.getHeight();
    text (g, "INPUT", { 24.0f, footY, 60.0f, footH }, 13.0f, cream);
    text (g, "VOLUME", { (float) volume.getX() - 76.0f, footY, 72.0f, footH }, 13.0f, cream);
    const auto shownName = processor.getPresetName();
    text (g, "PRESET: " + (shownName.isEmpty() ? juce::String ("-") : shownName.toUpperCase()), presetLine.toFloat(), 12.0f,
          cream.withAlpha (0.75f));
}

// VU analogico de enfeite, movido pelo nivel de saida
void LiveView::paintVu (juce::Graphics& g, juce::Rectangle<float> r) const
{
    g.setColour (juce::Colour (0xff3b3020));
    g.fillRoundedRectangle (r, 4.0f);
    const auto face = r.reduced (3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3dfa8), face.getCentreX(), face.getCentreY(),
                                             juce::Colour (0xffb99a5c), face.getX(), face.getY(), true));
    g.fillRect (face);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (face.toNearestInt());
    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 14.0f);
    const float radius = face.getHeight() + 6.0f, span = 0.82f;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = -span + 2.0f * span * (float) i / 10.0f;
        g.setColour (i > 7 ? juce::Colour (0xffb0321f) : juce::Colour (0xff2a2114));
        g.drawLine ({ pivot.getPointOnCircumference (radius, a), pivot.getPointOnCircumference (radius + (i % 2 == 0 ? 6.0f : 4.0f), a) }, 1.2f);
    }
    juce::Path red;
    red.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, span * 0.45f, span, true);
    g.setColour (juce::Colour (0xffb0321f));
    g.strokePath (red, juce::PathStrokeType (2.0f));
    text (g, "VU", face.withTrimmedTop (face.getHeight() * 0.5f), 10.0f, juce::Colour (0xff2a2114));
    g.setColour (juce::Colour (0xff1a140a));
    g.drawLine ({ pivot, pivot.getPointOnCircumference (radius + 7.0f, -span + 2.0f * span * vu) }, 1.4f);
}
