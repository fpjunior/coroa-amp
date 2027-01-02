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
    bool lit = false, led = false, highlighted = false;
    std::function<void()> onClick;

    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (highlighted ? gold : panel);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (highlighted || lit ? gold : cream.withAlpha (0.22f));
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
        text (g, label, area, juce::jmin (16.0f, b.getHeight() * 0.42f), highlighted ? dark : cream);
    }
};

struct LiveView::Tuner final : juce::Component
{
    float pitch = 0.0f;
    std::function<void()> onClick;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }
    void paint (juce::Graphics& g) override { drawTuner (g, getLocalBounds().toFloat().reduced (2.0f), true, pitch); }
};

// Um pedal do board: imagem 600x820, ate 3 knobs, LED e footswitch.
class LivePedal final : public juce::Component, public MidiTargets
{
public:
    LivePedal (CoroaAmpProcessor& p, int k, std::function<void()> openStudio)
        : processor (p), kind (k), open (std::move (openStudio))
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
        for (auto& s : knobs)
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.getProperties().set ("pedal", true);
            addAndMakeVisible (s);
        }
        refresh();
    }

    // refaz as ligacoes e o desenho so quando algo visivel muda
    void refresh()
    {
        const char* ids[3] {};
        switch (kind)
        {
            case comp:   ids[0] = "compSustain"; ids[1] = "compLevel";     ids[2] = "compAttack"; break;
            case drive:  ids[0] = "drive";       ids[1] = "driveLevel";    ids[2] = "driveTone"; break;
            case delay:  ids[0] = "delayTime";   ids[1] = "delayFeedback"; ids[2] = "delayMix"; break;
            case reverb: ids[0] = "reverbMix";   ids[1] = "reverbSize";    ids[2] = "reverbTone"; break;
            default: break;
        }
        const int edited = juce::jlimit (0, 3, (int) processor.apvts.state.getProperty ("modView", 0));
        juce::StringArray names;
        for (int i = 0; i < 3; ++i)
        {
            const char* suffix[] = { "Rate", "Depth", "Mix" };
            names.add (kind == mod ? juce::String (mods[edited]) + suffix[i] : juce::String (ids[i]));
        }
        if (names != bound)
        {
            bound = names;
            for (int i = 0; i < 3; ++i)
            {
                attachments[(size_t) i].reset();
                knobs[(size_t) i].getProperties().set ("midi", names[i]);
                attachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                    processor.apvts, names[i], knobs[(size_t) i]);
            }
        }
        const auto now = juce::String ((int) lit()) + subtitle() + juce::String ((int) beat());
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
                for (const auto* m : mods)
                    if (processor.apvts.getRawParameterValue (juce::String (m) + "On")->load() > 0.5f)
                        on.add (juce::String (m).toUpperCase());
                return on.isEmpty() ? juce::String ("NENHUM") : on.size() > 1 ? juce::String (on.size()) + " EFEITOS" : on[0];
            }
            case delay: return juce::String (juce::roundToInt (processor.currentDelayMs.load())) + "ms";
            default:    return choice ("reverbType").toUpperCase() + " " + juce::String (juce::roundToInt (value ("reverbMix"))) + "%";
        }
    }

    void resized() override
    {
        const float s = (float) getWidth() / 600.0f;
        const juce::Point<float> centres[] = { { 160, 125 }, { 440, 125 }, { 300, 278 } };
        for (int i = 0; i < 3; ++i)
            knobs[(size_t) i].setBounds (juce::Rectangle<float> (190 * s, 190 * s).withCentre (centres[i] * s).toNearestInt());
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
        const char* labels[5][3] = { { "SUSTAIN", "LEVEL", "ATTACK" }, { "DRIVE", "LEVEL", "TONE" },
                                     { "RATE", "DEPTH", "MIX" }, { "TIME", "FEEDBK", "MIX" }, { "MIX", "SIZE", "TONE" } };
        const juce::Point<float> under[] = { { 160, 208 }, { 440, 208 }, { 300, 360 } };
        for (int i = 0; i < 3; ++i)
            text (g, labels[kind][i], at (under[i].x - 110, under[i].y, 220, 40), 36 * s, cream);
        text (g, pedalNames[kind], at (20, 422, 560, 84), (kind == comp ? 68.0f : 86.0f) * s, cream);
        text (g, subtitle(), at (40, 506, 520, 48), 40 * s, cream.withAlpha (0.8f));

        const float ledX = hasTap() ? (kind == mod ? 170.0f : 220.0f) : 300.0f;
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
        text (g, "LIGA", at (ledX - 90, 768, 180, 42), 36 * s, cream);
        if (hasTap())
        {
            const float tapX = kind == mod ? 430.0f : 380.0f;
            g.setColour (beat() ? juce::Colour (0xffe0745a) : juce::Colour (0xff3a1a14));
            g.fillEllipse (at (tapX - 13, 584, 26, 26));
            text (g, "TAP", at (tapX - 90, 768, 180, 42), 36 * s, cream);
        }
    }

    juce::String midiTargetAt (juce::Point<float> p) const override
    {
        if (switchArea().contains (p)) return onIds[kind];
        if (hasTap() && tapArea().contains (p)) return "tap";
        return {};
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (switchArea().contains (e.position))
        {
            if (auto* param = processor.apvts.getParameter (onIds[kind]))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
                param->endChangeGesture();
            }
            refresh();
        }
        else if (hasTap() && tapArea().contains (e.position))
            processor.tap();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() && ! switchArea().contains (e.position) && ! (hasTap() && tapArea().contains (e.position)))
            open();
    }

private:
    bool hasTap() const { return kind == mod || kind == delay; }
    bool beat() const
    {
        return hasTap() && std::fmod (juce::Time::getMillisecondCounterHiRes(),
                                      juce::jmax (60.0, 60000.0 / processor.currentBpm.load())) < 90.0;
    }
    // LED e footswitch juntos
    juce::Rectangle<float> switchArea() const
    {
        const float s = (float) getWidth() / 600.0f;
        const float x = hasTap() ? (kind == mod ? 170.0f : 220.0f) : 300.0f;
        return { (x - 75) * s, 560 * s, 150 * s, 250 * s };
    }
    juce::Rectangle<float> tapArea() const
    {
        const float s = (float) getWidth() / 600.0f;
        const float x = kind == mod ? 430.0f : 380.0f;
        return { (x - 75) * s, 560 * s, 150 * s, 250 * s };
    }

    CoroaAmpProcessor& processor;
    const int kind;
    std::function<void()> open;
    juce::Image image;
    std::array<juce::Slider, 3> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> attachments;
    juce::StringArray bound;
    juce::String shown;
};

LiveView::LiveView (CoroaAmpProcessor& p, Actions a) : processor (p), actions (std::move (a))
{
    setOpaque (true);
    logo = art (ArtData::logo_png, ArtData::logo_pngSize);
    amp = art (ArtData::amp_png, ArtData::amp_pngSize);
    cab = art (ArtData::cab_png, ArtData::cab_pngSize);
    for (int k = 0; k < 5; ++k)
    {
        pedals[(size_t) k] = std::make_unique<LivePedal> (processor, k, [this, k] { actions.edit (blockOfKind[k]); });
        addAndMakeVisible (*pedals[(size_t) k]);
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
    key (prev, "<", {}, [this] { actions.stepPreset (-1); });
    key (next, ">", {}, [this] { actions.stepPreset (1); });
    key (preset, {}, {}, [this] { actions.presets(); });
    key (footPreset, {}, {}, [this] { actions.presets(); });
    key (tap, "TAP", "tap", [this] { processor.tap(); });
    key (tempo, "TAP TEMPO", "tap", [this] { processor.tap(); });
    key (menu, "MENU", {}, [this] { actions.menu(); });
    key (live, "LIVE", {}, {});
    key (studio, "STUDIO", {}, [this] { actions.studio(); });
    key (tuner, "TUNER / MUTE", "tuner", [this] { processor.tuning = ! processor.tuning.load(); });
    key (ampKey, "AMP", "ampOn", [this] { toggle ("ampOn"); });
    key (cabKey, "CAB", "cabOn", [this] { toggle ("cabOn"); });
    key (gateKey, "GATE", "gateOn", [this] { toggle ("gateOn"); });
    live->highlighted = true;
    for (auto* k : { tuner.get(), tempo.get(), ampKey.get(), cabKey.get(), gateKey.get() })
        k->led = true;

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
    footPreset->label = "PRESET: " + (index < 0 ? juce::String ("-") : name.toUpperCase());
    ampKey->lit = isOn ("ampOn");
    cabKey->lit = isOn ("cabOn");
    gateKey->lit = isOn ("gateOn");
    gate.setAlpha (gateKey->lit ? 1.0f : 0.4f);
    const bool tuning = processor.tuning.load();
    tuner->lit = tuning;
    const double bpm = processor.currentBpm.load();
    tempo->lit = std::fmod (juce::Time::getMillisecondCounterHiRes(), 60000.0 / bpm) < 90.0;
    volume.setValue (processor.getVolume(), juce::dontSendNotification);
    for (auto* k : { preset.get(), footPreset.get(), ampKey.get(), cabKey.get(), gateKey.get(), tuner.get(), tempo.get() })
        k->repaint();

    tunerBox->setVisible (tuning);
    if (tuning)
    {
        tunerBox->pitch = pitch;
        tunerBox->toFront (false);
        tunerBox->repaint();
    }
    for (auto& pedal : pedals)
        pedal->refresh();
    layoutPedals(); // a ordem pode ter mudado

    juce::String now;
    for (int block : processor.getOrder())
        now << block;
    for (auto& pedal : pedals)
        now << pedal->subtitle();
    now << (int) ampKey->lit << (int) cabKey->lit;
    if (now != status)
    {
        status = now;
        repaint (boardArea);
        repaint (strip);
    }
    repaint (header); // medidores, BPM e CPU
}

void LiveView::layoutPedals()
{
    if (boardArea.isEmpty())
        return;
    const auto area = boardArea.reduced (24, 0);
    const int gap = 24;
    const int width = juce::jmin ((area.getWidth() - 4 * gap) / 5, (boardArea.getHeight() - 90) * 600 / 820);
    const int height = width * 820 / 600;
    int x = area.getCentreX() - (5 * width + 4 * gap) / 2;
    const int y = boardArea.getCentreY() - height / 2 + 14;
    for (int block : processor.getOrder())
        for (int k = 0; k < 5; ++k)
            if (blockOfKind[k] == block)
            {
                pedals[(size_t) k]->setBounds (x, y, width, height);
                x += width + gap;
            }
}

void LiveView::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop (74);
    strip = area.removeFromTop (70);
    footer = area.removeFromBottom (100);
    boardArea = area.reduced (16, 10);
    board = {};

    auto top = header.withTrimmedLeft (196).reduced (0, 20).withTrimmedRight (12);
    auto right = top.removeFromRight (170);
    live->setBounds (right.removeFromLeft (72));
    studio->setBounds (right.removeFromLeft (98));
    top.removeFromRight (10);
    menu->setBounds (top.removeFromRight (72));
    top.removeFromRight (82); // CPU
    tap->setBounds (top.removeFromRight (58));
    top.removeFromRight (88); // BPM
    meterArea = top.removeFromLeft (150);
    const int width = juce::jmin (300, top.getWidth() - 88);
    auto presets = top.withSizeKeepingCentre (width + 80, top.getHeight());
    prev->setBounds (presets.removeFromLeft (36));
    next->setBounds (presets.removeFromRight (36));
    preset->setBounds (presets.reduced (6, 0));

    auto rack = strip.withSizeKeepingCentre (420, 62);
    rack.removeFromLeft (100);
    ampThumb = rack.removeFromLeft (96);
    ampKey->setBounds (rack.removeFromLeft (68).withSizeKeepingCentre (64, 34));
    rack.removeFromLeft (8);
    cabThumb = rack.removeFromLeft (70);
    cabKey->setBounds (rack.removeFromLeft (68).withSizeKeepingCentre (64, 34));

    auto foot = footer.reduced (24, 10);
    auto left = foot.removeFromLeft (140);
    input.setBounds (left.removeFromRight (76));
    auto volumeArea = foot.removeFromRight (160);
    volume.setBounds (volumeArea.removeFromRight (76));
    auto gateArea = foot.removeFromRight (180);
    gate.setBounds (gateArea.removeFromRight (76));
    gateKey->setBounds (gateArea.removeFromRight (90).withSizeKeepingCentre (86, 34));
    auto centre = foot.withSizeKeepingCentre (juce::jmin (540, foot.getWidth()), 44);
    const int w = centre.getWidth() / 3;
    tuner->setBounds (centre.removeFromLeft (w).reduced (5, 0));
    tempo->setBounds (centre.removeFromLeft (w).reduced (5, 0));
    footPreset->setBounds (centre.reduced (5, 0));

    layoutPedals();
    tunerBox->setBounds (boardArea.withSizeKeepingCentre (520, juce::jmin (260, boardArea.getHeight())));
}

void LiveView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (ampThumb.contains (e.getPosition()))
        actions.edit (CoroaAmpProcessor::ampBlock);
    else if (cabThumb.contains (e.getPosition()))
        actions.edit (-1);
}

// Base do pedalboard: metal escuro, trilhos com velcro e cantoneiras douradas.
void LiveView::paintBoard (juce::Graphics& g)
{
    const auto b = juce::Rectangle<float> ((float) boardArea.getWidth(), (float) boardArea.getHeight()).reduced (3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (b.translated (0.0f, 3.0f), 18.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff34332c), 0.0f, b.getY(),
                                             juce::Colour (0xff151512), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 18.0f);
    const auto bed = b.reduced (16.0f);
    g.setColour (juce::Colour (0xff0d0e0c));
    g.fillRoundedRectangle (bed, 8.0f);
    const float rail = bed.getHeight() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const auto r = bed.withHeight (rail).translated (0.0f, rail * (float) i).reduced (10.0f, rail * 0.18f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff272822), 0.0f, r.getY(),
                                                 juce::Colour (0xff191a16), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 5.0f);
    }
    juce::Random random (7); // textura do velcro
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 0; i < 2600; ++i)
        g.fillRect (bed.getX() + random.nextFloat() * bed.getWidth(), bed.getY() + random.nextFloat() * bed.getHeight(), 1.5f, 1.5f);
    for (int i = 0; i < 4; ++i)
    {
        const bool rightSide = i % 2 == 1, bottom = i > 1;
        const juce::Point<float> c (rightSide ? b.getRight() : b.getX(), bottom ? b.getBottom() : b.getY());
        const float dx = rightSide ? -1.0f : 1.0f, dy = bottom ? -1.0f : 1.0f;
        juce::Path corner;
        corner.startNewSubPath (c.x + 4 * dx, c.y + 46 * dy);
        corner.lineTo (c.x + 4 * dx, c.y + 18 * dy);
        corner.quadraticTo (c.x + 4 * dx, c.y + 4 * dy, c.x + 18 * dx, c.y + 4 * dy);
        corner.lineTo (c.x + 46 * dx, c.y + 4 * dy);
        g.setColour (juce::Colour (0xffb08a42));
        g.strokePath (corner, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffe8cd85).withAlpha (0.7f));
        g.strokePath (corner, juce::PathStrokeType (2.0f));
        g.setColour (juce::Colour (0xff4a3815));
        g.fillEllipse (c.x + 12 * dx - 3, c.y + 12 * dy - 3, 6.0f, 6.0f);
    }
}

void LiveView::paint (juce::Graphics& g)
{
    g.fillAll (dark);
    const auto back = art (ArtData::fundo_jpg, ArtData::fundo_jpgSize);
    g.drawImage (back, getLocalBounds().toFloat(), juce::RectanglePlacement::fillDestination);
    g.setColour (juce::Colours::black.withAlpha (0.32f));
    g.fillRect (header);
    g.fillRect (footer);
    g.setColour (goldDim.withAlpha (0.5f));
    g.fillRect (header.withTrimmedTop (header.getHeight() - 1));
    g.fillRect (footer.withHeight (1));

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImageWithin (logo, 14, 2, 168, 50, juce::RectanglePlacement::centred);
    const juce::Rectangle<float> badge (48.0f, 53.0f, 100.0f, 18.0f);
    g.setColour (cream);
    g.fillRoundedRectangle (badge, 5.0f);
    text (g, "LIVE MODE", badge, 12.0f, dark);

    auto meters = meterArea.withSizeKeepingCentre (140, 32).toFloat();
    for (int m = 0; m < 2; ++m)
    {
        auto row = meters.removeFromTop (16.0f);
        text (g, m == 0 ? "INPUT" : "OUTPUT", row.removeFromLeft (54.0f), 11.0f, cream, juce::Justification::centredLeft);
        const float level = juce::jlimit (0.0f, 1.0f, m == 0 ? processor.inputLevel.load() : processor.outputLevel.load());
        for (int i = 0; i < 6; ++i)
        {
            const bool lit = level > (float) i * 0.17f + 0.01f;
            const auto colour = i == 5 ? red : i == 4 ? juce::Colour (0xffffc23c) : green;
            g.setColour (lit ? colour : colour.withAlpha (0.16f));
            g.fillEllipse (row.removeFromLeft (13.0f).withSizeKeepingCentre (8.0f, 8.0f));
        }
    }
    const auto bpm = tap->getBounds().toFloat();
    text (g, "BPM " + juce::String (juce::roundToInt (processor.currentBpm.load())),
          bpm.translated (-86.0f, 0.0f).withWidth (84.0f), 14.0f, cream);
    text (g, "CPU " + juce::String (juce::roundToInt (processor.cpuLoad() * 100.0)) + "%",
          bpm.withX (bpm.getRight() + 2.0f).withWidth (78.0f), 14.0f, cream);

    // AMP & CAB
    const auto rack = strip.withSizeKeepingCentre (420, 62).toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.fillRoundedRectangle (rack, 10.0f);
    g.setColour (goldDim.withAlpha (0.5f));
    g.drawRoundedRectangle (rack, 10.0f, 1.0f);
    text (g, "AMP & CAB", rack.withWidth (100.0f).translated (0.0f, -8.0f), 13.0f, cream);
    text (g, "(bypass)", rack.withWidth (100.0f).translated (0.0f, 9.0f), 10.0f, cream.withAlpha (0.6f));
    g.setOpacity (isOn ("ampOn") ? 1.0f : 0.35f);
    g.drawImageWithin (amp, ampThumb.getX(), ampThumb.getY() + 6, ampThumb.getWidth(), ampThumb.getHeight() - 12,
                       juce::RectanglePlacement::centred);
    g.setOpacity (isOn ("cabOn") ? 1.0f : 0.35f);
    g.drawImageWithin (cab, cabThumb.getX(), cabThumb.getY() + 6, cabThumb.getWidth(), cabThumb.getHeight() - 12,
                       juce::RectanglePlacement::centred);
    g.setOpacity (1.0f);

    if (board.isNull())
    {
        board = juce::Image (juce::Image::ARGB, juce::jmax (1, boardArea.getWidth()), juce::jmax (1, boardArea.getHeight()), true);
        juce::Graphics bg (board);
        paintBoard (bg);
    }
    g.drawImageAt (board, boardArea.getX(), boardArea.getY());

    // cabos em arco e a identificacao de cada pedal
    std::vector<const LivePedal*> ordered;
    for (int block : processor.getOrder())
        for (int k = 0; k < 5; ++k)
            if (blockOfKind[k] == block)
            {
                const auto* pedal = pedals[(size_t) k].get();
                const auto r = pedal->getBounds().toFloat();
                ordered.push_back (pedal);
                const juce::Rectangle<float> tag (r.getX(), r.getY() - 34.0f, r.getWidth(), 24.0f);
                g.setColour (panel);
                g.fillRoundedRectangle (tag, 5.0f);
                g.setColour (goldDim.withAlpha (0.7f));
                g.drawRoundedRectangle (tag, 5.0f, 1.0f);
                text (g, juce::String ((int) ordered.size()).paddedLeft ('0', 2) + " | " + shortNames[k] + " - " + pedal->subtitle(),
                      tag, juce::jmin (12.5f, tag.getWidth() * 0.068f), cream);
            }
    for (size_t i = 0; i + 1 < ordered.size(); ++i)
    {
        const auto a = ordered[i]->getBounds().toFloat(), c = ordered[i + 1]->getBounds().toFloat();
        const float y = a.getY() + a.getHeight() * 0.36f;
        juce::Path cable;
        cable.startNewSubPath (a.getRight() - 2.0f, y);
        cable.cubicTo (a.getRight() + 16.0f, y - 34.0f, c.getX() - 16.0f, y - 34.0f, c.getX() + 2.0f, y);
        g.setColour (juce::Colours::black);
        g.strokePath (cable, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.strokePath (cable, juce::PathStrokeType (1.5f));
        for (const float x : { a.getRight() - 1.0f, c.getX() - 7.0f })
        {
            g.setColour (juce::Colour (0xffa9a49a));
            g.fillRoundedRectangle (x, y - 7.0f, 8.0f, 14.0f, 2.0f);
        }
    }

    text (g, "INPUT", juce::Rectangle<float> (24.0f, (float) footer.getY(), 60.0f, (float) footer.getHeight()), 13.0f, cream);
    text (g, "VOLUME", juce::Rectangle<float> ((float) volume.getX() - 76.0f, (float) footer.getY(), 72.0f,
                                               (float) footer.getHeight()), 13.0f, cream);
}
