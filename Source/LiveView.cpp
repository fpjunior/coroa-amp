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

// Imagens largas (960) viram 600 juntando fatias: {inicio, largura}
juce::Image narrow (const juce::Image& source, std::initializer_list<std::pair<int, int>> slices)
{
    juce::Image result (juce::Image::ARGB, 600, 820, true);
    juce::Graphics g (result);
    int x = 0;
    for (const auto& [from, width] : slices)
    {
        g.drawImage (source, x, 0, width, 820, from, 0, width, 820);
        x += width;
    }
    return result;
}

// Delay: metade esquerda + metade direita (um footswitch cada), emendadas com transicao
juce::Image joined (const juce::Image& source)
{
    auto result = narrow (source, { { 0, 600 } });
    const auto right = narrow (source, { { 360, 600 } });
    juce::Image::BitmapData to (result, juce::Image::BitmapData::readWrite);
    const juce::Image::BitmapData from (right, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < 820; ++y)
        for (int x = 285; x < 600; ++x)
        {
            const float mix = juce::jmin (1.0f, (float) (x - 285) / 30.0f);
            to.setPixelColour (x, y, to.getPixelColour (x, y).interpolatedWith (from.getPixelColour (x, y), mix));
        }
    return result;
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
struct KnobSpot { const char* id; const char* name; float x, y, size; };
const std::vector<KnobSpot>& knobsFor (int kind)
{
    static const std::vector<KnobSpot> spots[] = {
        { { "compSustain", "SUSTAIN", 165, 120, 170 }, { "compLevel", "LEVEL", 435, 120, 170 },
          { "compAttack", "ATTACK", 165, 315, 170 }, { "compBlend", "BLEND", 435, 315, 170 } },
        { { "drive", "DRIVE", 160, 130, 195 }, { "driveLevel", "LEVEL", 440, 130, 195 }, { "driveTone", "TONE", 300, 290, 195 } },
        { { "Rate", "RATE", 150, 110, 165 }, { "Depth", "DEPTH", 450, 110, 165 }, { "Mix", "MIX", 300, 230, 165 } },
        { { "delayTime", "TIME", 115, 120, 150 }, { "delayFeedback", "FEEDBK", 300, 120, 150 }, { "delayMix", "MIX", 485, 120, 150 },
          { "delayTone", "TONE", 190, 300, 150 }, { "delayModDepth", "DEPTH", 410, 300, 150 } },
        { { "reverbMix", "MIX", 93, 135, 128 }, { "reverbSize", "SIZE", 231, 135, 128 },
          { "reverbTone", "TONE", 369, 135, 128 }, { "reverbPreDelay", "PRE", 507, 135, 128 } } };
    return spots[kind];
}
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
        const char* data[] = { ArtData::pedal_comp_png, ArtData::pedal_drive_png, ArtData::pedal_mod_png,
                               ArtData::pedal_delay_png, ArtData::pedal_reverb_png };
        const int sizes[] = { ArtData::pedal_comp_pngSize, ArtData::pedal_drive_pngSize, ArtData::pedal_mod_pngSize,
                              ArtData::pedal_delay_pngSize, ArtData::pedal_reverb_pngSize };
        image = art (data[k], sizes[k]);
        if (k == delay)
            image = joined (image);
        if (k == reverb)
            image = narrow (image, { { 0, 120 }, { 300, 360 }, { 840, 120 } });
        for (size_t i = 0; i < knobsFor (k).size(); ++i)
        {
            auto* s = knobs.add (new juce::Slider());
            s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s->getProperties().set ("pedal", true);
            addAndMakeVisible (s);
        }
        attachments.resize (knobsFor (k).size());
        for (size_t i = 0; i < knobsFor (k).size(); ++i)
            bound.add ({});
        refresh();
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
        const float s = (float) getWidth() / 600.0f;
        const auto& spots = knobsFor (kind);
        for (size_t i = 0; i < spots.size(); ++i)
            knobs[(int) i]->setBounds (juce::Rectangle<float> (spots[i].size * s, spots[i].size * s)
                                           .withCentre ({ spots[i].x * s, spots[i].y * s }).toNearestInt());
    }

    void paint (juce::Graphics& g) override
    {
        const float s = (float) getWidth() / 600.0f;
        auto at = [s] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * s, y * s, w * s, h * s); };
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (image, getLocalBounds().toFloat());
        if (! lit()) // desligado: pedal escurecido
        {
            g.setColour (juce::Colours::black.withAlpha (0.32f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 34.0f * s);
        }
        for (const auto& k : knobsFor (kind))
            text (g, k.name, at (k.x - 90, k.y + k.size * 0.47f, 180, 36), 32 * s, cream);

        if (kind == mod)
        {
            const int edited = juce::jlimit (0, 3, (int) processor.apvts.state.getProperty ("modView", 0));
            for (int i = 0; i < 4; ++i)
            {
                const auto r = modeArea (i);
                g.setColour (juce::Colours::black.withAlpha (modOnState (i) ? 0.6f : 0.3f));
                g.fillRoundedRectangle (r, 9.0f * s);
                g.setColour (i == edited ? gold : cream.withAlpha (0.3f));
                g.drawRoundedRectangle (r, 9.0f * s, 2.5f * s);
                g.setColour (modOnState (i) ? green : juce::Colour (0xff0b2a22));
                g.fillEllipse (r.getX() + 12 * s, r.getCentreY() - 10 * s, 20 * s, 20 * s);
                text (g, juce::String (mods[i]).toUpperCase(), r.withTrimmedLeft (36 * s), 30 * s, cream);
            }
        }
        const float nameY = kind == mod ? 486.0f : kind == comp ? 430.0f : kind == reverb ? 300.0f : 416.0f;
        text (g, pedalNames[kind], at (20, nameY, 560, 84), (kind == comp ? 62.0f : kind == reverb ? 96.0f : 80.0f) * s, cream);

        const float ledX = switchX();
        const auto lamp = at (ledX - 18, 578, 36, 36);
        const juce::Colour colours[] = { green, juce::Colour (0xffffa33c), juce::Colour (0xffffc23c),
                                         juce::Colour (0xff5ab8ff), juce::Colour (0xffd68cff) };
        if (lit())
        {
            g.setColour (colours[kind].withAlpha (0.35f));
            g.fillEllipse (lamp.expanded (18 * s));
        }
        g.setColour (lit() ? colours[kind] : juce::Colour (0xff1c1410));
        g.fillEllipse (lamp);
        text (g, "LIGA", at (ledX - 90, 768, 180, 42), 34 * s, cream);
        if (hasTap())
        {
            g.setColour (beat() ? juce::Colour (0xffe0745a) : juce::Colour (0xff3a1a14));
            g.fillEllipse (at (tapX() - 13, 584, 26, 26));
            text (g, "TAP", at (tapX() - 90, 768, 180, 42), 34 * s, cream);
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
    float switchX() const { return kind == mod ? 170.0f : kind == delay ? 220.0f : 300.0f; }
    float tapX() const { return kind == mod ? 430.0f : 380.0f; }
    bool beat() const
    {
        return hasTap() && std::fmod (juce::Time::getMillisecondCounterHiRes(),
                                      juce::jmax (60.0, 60000.0 / processor.currentBpm.load())) < 90.0;
    }
    juce::Rectangle<float> scaled (float x, float y, float w, float h) const
    {
        const float s = (float) getWidth() / 600.0f;
        return { x * s, y * s, w * s, h * s };
    }
    // LED e footswitch juntos
    juce::Rectangle<float> switchArea() const { return scaled (switchX() - 75, 570, 150, 240); }
    juce::Rectangle<float> tapArea() const { return scaled (tapX() - 75, 570, 150, 240); }
    juce::Rectangle<float> modeArea (int i) const
    {
        return scaled (i % 2 == 0 ? 50.0f : 306.0f, i < 2 ? 350.0f : 414.0f, 244.0f, 56.0f);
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
    repaint (header); // medidores, BPM e CPU
}

namespace
{
// cada pedal tem seu tamanho, altura e inclinacao: board de verdade nao e regua
constexpr float sizeOf[]   = { 0.93f, 0.90f, 1.06f, 1.00f, 0.95f };
constexpr float dropOf[]   = { 0.012f, -0.014f, 0.004f, -0.006f, 0.018f };
constexpr float tiltOf[]   = { -1.3f, 1.1f, -0.4f, 0.7f, -1.0f }; // graus
}

void LiveView::layoutPedals (bool animate)
{
    if (boardArea.isEmpty())
        return;
    const auto kinds = dragKind >= 0 ? dragOrder : shownKinds();
    const auto area = boardArea.reduced (46, 0);
    const float gap = 38.0f;
    float units = 0.0f;
    for (float v : sizeOf)
        units += v;
    const float base = juce::jmin (((float) area.getWidth() - 4 * gap) / units,
                                   (float) (boardArea.getHeight() - 92) * 600.0f / 820.0f / 1.06f);
    float total = gap * (float) juce::jmax (0, (int) kinds.size() - 1);
    for (int k : kinds)
        total += base * sizeOf[k];
    float x = (float) area.getCentreX() - total * 0.5f;
    for (int k : kinds)
    {
        const int width = juce::roundToInt (base * sizeOf[k]), height = width * 820 / 600;
        const int y = juce::roundToInt ((float) boardArea.getCentreY() + 20.0f - (float) height * 0.5f
                                        + dropOf[k] * (float) boardArea.getHeight());
        const juce::Rectangle<int> target (juce::roundToInt (x), y, width, height);
        x += (float) width + gap;
        if (k == dragKind)
            continue;
        auto& pedal = *pedals[(size_t) k];
        pedal.setTransform (juce::AffineTransform::rotation (juce::degreesToRadians (tiltOf[k]),
                                                             (float) target.getCentreX(), (float) target.getCentreY()));
        if (animate && isShowing())
            animator.animateComponent (&pedal, target, 1.0f, 140, false, 1.0, 0.0);
        else if (! animator.isAnimating (&pedal))
            pedal.setBounds (target);
    }
}

void LiveView::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop (100);
    strip = area.removeFromTop (60);
    footer = area.removeFromBottom (100);
    boardArea = area.reduced (18, 6);
    board = {};

    // barra fina no alto: BPM, TAP, CPU e MENU
    auto bar = header.withHeight (26).withTrimmedRight (8);
    menu->setBounds (bar.removeFromRight (82).reduced (2, 2));
    bar.removeFromRight (84); // CPU
    tap->setBounds (bar.removeFromRight (54).reduced (2, 2));
    // linha principal: logo, preset, medidor e a chave LIVE / STUDIO
    auto row = header.withTrimmedTop (36).withTrimmedBottom (18);
    modeSwitch->setBounds (row.removeFromRight (230).withTrimmedRight (96).withSizeKeepingCentre (64, 26));
    auto middle = juce::Rectangle<int> (juce::jmin (500, getWidth() - 630), row.getHeight())
                      .withCentre ({ getWidth() / 2, row.getCentreY() });
    meterArea = middle.removeFromRight (140);
    middle.removeFromRight (12);
    preset->setBounds (middle.withSizeKeepingCentre (middle.getWidth(), 38));

    // aba do AMP & CAB pendurada no cabecalho
    tabArea = juce::Rectangle<int> (360, 66).withCentre ({ getWidth() / 2, header.getBottom() + 24 });
    auto tab = tabArea.withTrimmedTop (22).reduced (30, 2);
    tab.removeFromLeft (46); // "HEAD"
    ampKey->setBounds (tab.removeFromLeft (40));
    ampThumb = tab.removeFromLeft (74);
    tab.removeFromLeft (52); // "CAB"
    cabKey->setBounds (tab.removeFromLeft (40));
    cabThumb = tab.removeFromLeft (52);
    restore->setBounds (boardArea.getRight() - 108, strip.getBottom() - 30, 104, 28);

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

// Case do pedalboard: borda gasta, fechos, trilhos com velcro e cantoneiras.
void LiveView::paintBoard (juce::Graphics& g)
{
    const auto b = juce::Rectangle<float> ((float) boardArea.getWidth(), (float) boardArea.getHeight())
                       .reduced (3.0f, 8.0f);
    juce::Random random (7);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (b.translated (0.0f, 4.0f), 16.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2b24), 0.0f, b.getY(),
                                             juce::Colour (0xff15130f), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 16.0f);
    for (int i = 0; i < 90; ++i) // tolex gasto na borda
    {
        const bool horizontal = random.nextBool();
        const float t = random.nextFloat(), edge = random.nextBool() ? 0.0f : 1.0f;
        const float x = horizontal ? b.getX() + t * b.getWidth() : b.getX() + 3 + edge * (b.getWidth() - 12);
        const float y = horizontal ? b.getY() + 3 + edge * (b.getHeight() - 10) : b.getY() + t * b.getHeight();
        g.setColour (juce::Colour (0xffa08a5c).withAlpha (0.15f + 0.35f * random.nextFloat()));
        g.fillEllipse (x, y, 2.0f + random.nextFloat() * 7.0f, 1.0f + random.nextFloat() * 2.5f);
    }
    const auto bed = b.reduced (18.0f);
    g.setColour (juce::Colour (0xff0d0e0c));
    g.fillRoundedRectangle (bed, 6.0f);
    const float rail = bed.getHeight() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const auto r = bed.withHeight (rail).translated (0.0f, rail * (float) i).reduced (8.0f, rail * 0.16f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff24251f), 0.0f, r.getY(),
                                                 juce::Colour (0xff171814), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 0; i < 2600; ++i)
        g.fillRect (bed.getX() + random.nextFloat() * bed.getWidth(), bed.getY() + random.nextFloat() * bed.getHeight(), 1.5f, 1.5f);
    for (float x : { 0.16f, 0.84f }) // fechos
        for (float y : { b.getY() - 5.0f, b.getBottom() - 5.0f })
        {
            const juce::Rectangle<float> latch (b.getX() + x * b.getWidth() - 30.0f, y, 60.0f, 10.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffa59d8a), 0.0f, latch.getY(),
                                                     juce::Colour (0xff4a4537), 0.0f, latch.getBottom(), false));
            g.fillRoundedRectangle (latch, 3.0f);
        }
    for (int i = 0; i < 4; ++i)
    {
        const bool rightSide = i % 2 == 1, bottom = i > 1;
        const juce::Point<float> c (rightSide ? b.getRight() : b.getX(), bottom ? b.getBottom() : b.getY());
        const float dx = rightSide ? -1.0f : 1.0f, dy = bottom ? -1.0f : 1.0f;
        juce::Path corner;
        corner.startNewSubPath (c.x + 4 * dx, c.y + 40 * dy);
        corner.lineTo (c.x + 4 * dx, c.y + 16 * dy);
        corner.quadraticTo (c.x + 4 * dx, c.y + 4 * dy, c.x + 16 * dx, c.y + 4 * dy);
        corner.lineTo (c.x + 40 * dx, c.y + 4 * dy);
        g.setColour (juce::Colour (0xff9c7a3a));
        g.strokePath (corner, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffe8cd85).withAlpha (0.6f));
        g.strokePath (corner, juce::PathStrokeType (2.0f));
        g.setColour (juce::Colour (0xff4a3815));
        g.fillEllipse (c.x + 11 * dx - 3, c.y + 11 * dy - 3, 6.0f, 6.0f);
    }
}

namespace
{
void drawCable (juce::Graphics& g, const juce::Path& cable, float width = 7.0f)
{
    const juce::PathStrokeType stroke (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (cable, stroke, juce::AffineTransform::translation (3.0f, 5.0f)); // sombra
    g.setColour (juce::Colour (0xff141414));
    g.strokePath (cable, stroke);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.strokePath (cable, juce::PathStrokeType (1.4f), juce::AffineTransform::translation (-1.0f, -1.0f));
}

// plugue em L saindo da lateral do pedal
void drawPlug (juce::Graphics& g, float x, float y, bool toRight, juce::Colour band)
{
    const float dir = toRight ? 1.0f : -1.0f;
    const auto nut = juce::Rectangle<float> (7.0f, 15.0f).withCentre ({ x + 2.0f * dir, y });
    const auto body = juce::Rectangle<float> (13.0f, 22.0f).withCentre ({ x + 11.0f * dir, y - 3.0f });
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9c4b6), nut.getX(), nut.getY(),
                                             juce::Colour (0xff57534a), nut.getRight(), nut.getBottom(), false));
    g.fillRoundedRectangle (nut, 2.0f);
    g.fillRoundedRectangle (body, 4.0f);
    g.setColour (band);
    g.fillRect (body.withHeight (4.0f));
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
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (header.withHeight (26));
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
        text (g, "AMP & CAB (BYPASS)", t.withTrimmedTop (2.0f).withHeight (18.0f), 12.0f, cream);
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
    g.drawImageWithin (logo, 20, 26, 190, 54, juce::RectanglePlacement::centred);
    const juce::Rectangle<float> badge (66.0f, 79.0f, 98.0f, 17.0f);
    g.setColour (panel);
    g.fillRoundedRectangle (badge, 4.0f);
    text (g, "LIVE MODE", badge, 11.5f, cream);

    const auto switchBounds = modeSwitch->getBounds().toFloat();
    text (g, "LIVE MODE", switchBounds.withX (switchBounds.getX() - 106.0f).withWidth (100.0f), 14.0f, cream);
    text (g, "STUDIO", switchBounds.withX (switchBounds.getRight() + 8.0f).withWidth (74.0f), 14.0f, cream);

    // medidor: duas fileiras de barrinhas
    const auto meter = meterArea.withSizeKeepingCentre (140, 38).toFloat();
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
    const auto tapBounds = tap->getBounds().toFloat();
    text (g, "BPM: " + juce::String (juce::roundToInt (processor.currentBpm.load())),
          tapBounds.translated (-92.0f, 0.0f).withWidth (90.0f), 12.5f, cream);
    text (g, "CPU: " + juce::String (juce::roundToInt (processor.cpuLoad() * 100.0)) + "%",
          tapBounds.withX (tapBounds.getRight() + 2.0f).withWidth (80.0f), 12.5f, cream);

    if (board.isNull())
    {
        board = juce::Image (juce::Image::ARGB, juce::jmax (1, boardArea.getWidth()), juce::jmax (1, boardArea.getHeight()), true);
        juce::Graphics bg (board);
        paintBoard (bg);
    }
    g.setOpacity (1.0f);
    g.drawImageAt (board, boardArea.getX(), boardArea.getY());

    paintWiring (g);

    const float footY = (float) footer.getY(), footH = (float) footer.getHeight();
    text (g, "INPUT", { 24.0f, footY, 60.0f, footH }, 13.0f, cream);
    text (g, "VOLUME", { (float) volume.getX() - 76.0f, footY, 72.0f, footH }, 13.0f, cream);
    const auto shownName = processor.getPresetName();
    text (g, "PRESET: " + (shownName.isEmpty() ? juce::String ("-") : shownName.toUpperCase()), presetLine.toFloat(), 12.0f,
          cream.withAlpha (0.75f));
}

// Cabos e etiquetas de fita, seguindo a posicao atual de cada pedal.
void LiveView::paintWiring (juce::Graphics& g)
{
    const auto kinds = dragKind >= 0 ? dragOrder : shownKinds();
    const float left = (float) boardArea.getX(), right = (float) boardArea.getRight();
    auto jackY = [this] (int k, bool out)
    {
        const auto r = pedals[(size_t) k]->getBounds().toFloat();
        return r.getY() + r.getHeight() * (out ? 0.30f : 0.36f) + (float) (k % 3) * 5.0f;
    };
    if (kinds.empty())
        text (g, "Board vazio: toque em + PEDAL", boardArea.toFloat(), 18.0f, cream.withAlpha (0.6f));
    else
    {
        // entrada (guitarra) e saida saindo pelas laterais do case
        const auto first = pedals[(size_t) kinds.front()]->getBounds().toFloat();
        const auto last = pedals[(size_t) kinds.back()]->getBounds().toFloat();
        const float inY = jackY (kinds.front(), false), outY = jackY (kinds.back(), true);
        juce::Path in, out;
        in.startNewSubPath (left - 20.0f, (float) footer.getY() - 4.0f);
        in.cubicTo (left + 14.0f, inY + 40.0f, first.getX() - 60.0f, inY - 60.0f, first.getX() - 12.0f, inY - 10.0f);
        out.startNewSubPath (last.getRight() + 12.0f, outY - 10.0f);
        out.cubicTo (last.getRight() + 60.0f, outY - 50.0f, right - 30.0f, outY + 50.0f, right + 20.0f, (float) footer.getY() - 8.0f);
        drawCable (g, in);
        drawCable (g, out);
        drawPlug (g, first.getX(), inY, false, juce::Colour (0xff2b2b2b));
        drawPlug (g, last.getRight(), outY, true, juce::Colour (0xffb23a2e));
    }
    const juce::Colour bands[] = { juce::Colour (0xff2b2b2b), juce::Colour (0xff2b5fa8), juce::Colour (0xff6b5a2e), juce::Colour (0xff2b2b2b) };
    for (size_t i = 0; i + 1 < kinds.size(); ++i)
    {
        const auto a = pedals[(size_t) kinds[i]]->getBounds().toFloat(), c = pedals[(size_t) kinds[i + 1]]->getBounds().toFloat();
        const float ya = jackY (kinds[i], true), yc = jackY (kinds[i + 1], false);
        const float loop = 46.0f + 14.0f * (float) (i % 3); // cada cabo com sua folga
        juce::Path cable;
        cable.startNewSubPath (a.getRight() + 12.0f, ya - 12.0f);
        cable.cubicTo (a.getRight() + 2.0f, ya - loop * 1.7f, c.getX() + 8.0f, yc - loop * 1.5f, c.getX() - 12.0f, yc - 12.0f);
        drawCable (g, cable);
        drawPlug (g, a.getRight(), ya, true, bands[i % 4]);
        drawPlug (g, c.getX(), yc, false, bands[(i + 1) % 4]);
    }

    // etiquetas de fita crepe escritas a mao; o AMP marca onde ele entra na cadeia
    const auto order = processor.getOrder();
    int pre = 0;
    for (int block : order)
    {
        if (block == CoroaAmpProcessor::ampBlock)
            break;
        pre += isRemoved (block) ? 0 : 1;
    }
   #if JUCE_MAC || JUCE_IOS
    const juce::String hand ("Marker Felt");
   #elif JUCE_WINDOWS
    const juce::String hand ("Segoe Print");
   #else
    const juce::String hand (juce::Font::getDefaultSansSerifFontName());
   #endif
    const juce::Colour inks[] = { juce::Colour (0xff7a2222), juce::Colour (0xff8a3b14), juce::Colour (0xff14305c),
                                  juce::Colour (0xff14305c), juce::Colour (0xff3a2160) };
    const float top = (float) boardArea.getY() + 30.0f;
    for (size_t i = 0; i < kinds.size(); ++i)
    {
        const int k = kinds[i];
        const auto r = pedals[(size_t) k]->getBounds().toFloat();
        const float y = juce::jmax (top, r.getY() - 44.0f);
        const juce::Rectangle<float> tape (r.getCentreX() - r.getWidth() * 0.48f, y + (float) (k % 2) * 3.0f,
                                           r.getWidth() * 0.96f, 28.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (-tiltOf[k] * 1.4f),
                                                         tape.getCentreX(), tape.getCentreY()));
        juce::Path torn;
        torn.startNewSubPath (tape.getX(), tape.getY() + 1.0f);
        torn.lineTo (tape.getRight() - 2.0f, tape.getY());
        for (int t = 1; t <= 5; ++t)
            torn.lineTo (tape.getRight() + (t % 2 == 0 ? -3.0f : 2.0f), tape.getY() + 5.6f * (float) t);
        torn.lineTo (tape.getX() + 2.0f, tape.getBottom() - 1.0f);
        for (int t = 4; t >= 1; --t)
            torn.lineTo (tape.getX() + (t % 2 == 0 ? 3.0f : -2.0f), tape.getY() + 5.6f * (float) t);
        torn.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillPath (torn, juce::AffineTransform::translation (2.0f, 3.0f));
        g.setColour (juce::Colour (0xffe6dcc0));
        g.fillPath (torn);
        g.setColour (inks[k]);
        g.setFont (juce::FontOptions (hand, juce::jmin (16.0f, tape.getWidth() * 0.085f), juce::Font::bold));
        g.drawFittedText (juce::String ((int) i + 1).paddedLeft ('0', 2) + " " + shortNames[k] + " - "
                              + pedals[(size_t) k]->subtitle(), tape.toNearestInt().reduced (5, 0),
                          juce::Justification::centred, 1, 0.75f);
    }
    if (dragKind >= 0 && draggedAway (dragKind))
    {
        const auto hint = juce::Rectangle<float> (240.0f, 28.0f)
                              .withCentre ({ (float) boardArea.getCentreX(), (float) boardArea.getY() + 34.0f });
        g.setColour (juce::Colour (0xffb23a2e));
        g.fillRoundedRectangle (hint, 6.0f);
        text (g, "SOLTE PARA REMOVER", hint, 14.0f, cream);
    }

    // plaquinha do AMP entre os pedais (antes = vai na entrada dele)
    if (! kinds.empty())
    {
        const auto n = (int) kinds.size();
        pre = juce::jlimit (0, n, pre);
        const auto at = [this, &kinds] (int i) { return pedals[(size_t) kinds[(size_t) i]]->getBounds().toFloat(); };
        const float x = pre == 0 ? at (0).getX() - 22.0f : pre == n ? at (n - 1).getRight() + 22.0f
                                 : (at (pre - 1).getRight() + at (pre).getX()) * 0.5f;
        const juce::Rectangle<float> plate (x - 18.0f, (float) boardArea.getBottom() - 46.0f, 36.0f, 18.0f);
        g.setColour (juce::Colour (0xff9c7a3a));
        g.fillRoundedRectangle (plate, 3.0f);
        text (g, "AMP", plate, 11.0f, dark);
    }
}
