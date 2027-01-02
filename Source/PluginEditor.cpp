#include "PluginEditor.h"
#include "LiveView.h"
#include "ArtData.h"
#include "DelayPanel.h"
#include "MidiTargets.h"
#include "ModPanel.h"
#include "PedalPanel.h"
#include "ReverbPanel.h"

namespace
{
const juce::Colour bgDark    { 0xff0c1d14 };
const juce::Colour panelDark { 0xff12291c };
const juce::Colour panelMid  { 0xff1a3527 };
const juce::Colour gold      { 0xffd4af37 };
const juce::Colour goldDim   { 0xff9a7f2e };
const juce::Colour cream     { 0xfff2ead2 };
const juce::Colour ledGreen  { 0xff57e389 };

// Knob estilo amp: corpo escuro, anel dourado de valor, ponteiro creme.
struct CoroaLookAndFeel final : juce::LookAndFeel_V4
{
    const juce::Image knobImage = juce::ImageCache::getFromMemory (ArtData::knob_png, ArtData::knob_pngSize);
    const juce::Image pedalKnob = juce::ImageCache::getFromMemory (ArtData::knob_pedal_png, ArtData::knob_pedal_pngSize);
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (2.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // arco de fundo + arco de valor
        juce::Path track, value;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotaryStartAngle, angle, true);
        g.setColour (cream.withAlpha (0.22f));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (gold);
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // knob renderizado, girando (o ponteiro da imagem aponta para cima)
        const auto& picture = (bool) slider.getProperties()["pedal"] ? pedalKnob : knobImage;
        const float size = radius * 1.72f;
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (picture,
            juce::AffineTransform::scale (size / (float) picture.getWidth())
                .translated (centre.x - size * 0.5f, centre.y - size * 0.5f)
                .rotated (angle, centre.x, centre.y));
    }
};


juce::Image art (const char* data, int size) { return juce::ImageCache::getFromMemory (data, size); }

// Botao que nao dispara com o botao direito (reservado para o MIDI Learn).
struct MidiButton : juce::TextButton
{
    using juce::TextButton::TextButton;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) juce::TextButton::mouseUp (e); }
};

// TAP com uma luzinha discreta marcando o tempo.
struct TapButton final : MidiButton
{
    bool beat = false;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        MidiButton::paintButton (g, over, down);
        g.setColour (beat ? gold : gold.withAlpha (0.18f));
        g.fillEllipse (10.0f, (float) getHeight() * 0.5f - 3.0f, 6.0f, 6.0f);
    }
};

struct RightClick final : juce::MouseListener
{
    std::function<void (const juce::MouseEvent&)> onClick;
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onClick) onClick (e); }
};

// Bloco da cadeia: miniatura, botao de ligar, LED, nome e detalhe.
struct ChainTile final : juce::Component
{
    juce::String name, detail;
    juce::Image image;
    bool canToggle = true, on = true, selected = false;
    std::function<void()> onOpen, onToggle;
    std::function<void()> onGrab, onDrag, onDrop; // pegou, moveu, soltou
    bool dragging = false;
    int homeX = 0;

    // knobs desenhados sobre a miniatura (posicao em pixels da imagem original)
    struct Dot { float x, y, size; const juce::RangedAudioParameter* param; };
    std::vector<Dot> dots;
    juce::Image dotImage;

    juce::Rectangle<int> box() const { return getLocalBounds().withTrimmedBottom (34).reduced (3); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        dragging = false;
        if (onGrab != nullptr)
            onGrab(); // termina animacoes antes de anotar a posicao
        homeX = getX();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || onDrop == nullptr || (! dragging && std::abs (e.getDistanceFromDragStartX()) < 8))
            return;
        if (! dragging)
            toFront (false);
        dragging = true;
        // e.x e o ponto do clique ja sao relativos a posicao atual: a distancia e sempre a total
        const int limit = getParentWidth() - getWidth();
        setTopLeftPosition (juce::jlimit (0, juce::jmax (0, limit), homeX + e.getDistanceFromDragStartX()), getY());
        if (onDrag != nullptr)
            onDrag();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (dragging)
        {
            dragging = false;
            onDrop();
        }
        else if (canToggle && onToggle != nullptr && juce::Rectangle<int> (box().getX(), box().getY(), 26, 26).contains (e.getMouseDownPosition()))
            onToggle();
        else if (onOpen != nullptr)
            onOpen();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = box().toFloat();
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, 9.0f);
        g.setColour (selected ? gold : cream.withAlpha (0.16f));
        g.drawRoundedRectangle (b, 9.0f, selected ? 2.2f : 1.0f);

        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (on ? 1.0f : 0.35f);
        if (image.isValid())
        {
            const auto placed = juce::RectanglePlacement (juce::RectanglePlacement::centred)
                                    .getTransformToFit (image.getBounds().toFloat(), b.reduced (10.0f, 9.0f));
            g.drawImageTransformed (image, placed);
            for (const auto& d : dots)
            {
                auto centre = juce::Point<float> (d.x, d.y).transformedBy (placed);
                const float size = juce::jmax (7.0f, d.size * placed.mat00);
                const float angle = juce::MathConstants<float>::pi * (1.2f + 1.6f * d.param->getValue());
                g.drawImageTransformed (dotImage,
                    juce::AffineTransform::scale (size / (float) dotImage.getWidth())
                        .translated (centre.x - size * 0.5f, centre.y - size * 0.5f)
                        .rotated (angle, centre.x, centre.y));
            }
        }
        else // afinador: mostrador desenhado
        {
            const auto c = juce::Point<float> (b.getCentreX(), b.getBottom() - 18.0f);
            juce::Path dial;
            dial.addCentredArc (c.x, c.y, 24.0f, 24.0f, 0.0f, -1.2f, 1.2f, true);
            g.setColour (cream.withAlpha (on ? 0.9f : 0.4f));
            g.strokePath (dial, juce::PathStrokeType (2.0f));
            g.drawLine (c.x, c.y, c.x, c.y - 28.0f, 2.0f);
            g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
        }
        g.setOpacity (1.0f);

        if (canToggle)
        {
            const juce::Point<float> p (b.getX() + 11.0f, b.getY() + 12.0f);
            juce::Path power;
            power.addCentredArc (p.x, p.y, 5.0f, 5.0f, 0.0f, 0.7f, 5.6f, true);
            power.startNewSubPath (p.x, p.y - 7.0f);
            power.lineTo (p.x, p.y - 1.0f);
            g.setColour (on ? ledGreen : cream.withAlpha (0.4f));
            g.strokePath (power, juce::PathStrokeType (1.6f));
            g.fillEllipse (b.getRight() - 13.0f, b.getY() + 8.0f, 6.0f, 6.0f);
        }

        g.setColour (cream.withAlpha (on ? 1.0f : 0.5f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (name, 0, getHeight() - 33, getWidth(), 16, juce::Justification::centred);
        g.setColour (goldDim.brighter (0.4f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (detail, 0, getHeight() - 17, getWidth(), 14, juce::Justification::centred);
    }
};

// Cartao de baixo: cenas, tap tempo e afinador.
struct Card final : juce::Component
{
    juce::String mark, title, detail;
    bool active = false;
    std::function<void()> onClick;

    void mouseDown (const juce::MouseEvent& e) override { if (onClick && ! e.mods.isPopupMenu()) onClick(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (4.0f);
        g.setColour (active ? panelMid : panelDark);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (active ? gold : cream.withAlpha (0.14f));
        g.drawRoundedRectangle (b, 10.0f, active ? 2.0f : 1.0f);
        const auto circle = juce::Rectangle<float> (30.0f, 30.0f).withCentre ({ b.getCentreX(), b.getY() + 22.0f });
        g.setColour (active ? gold : goldDim);
        g.drawEllipse (circle, 1.6f);
        g.setFont (juce::FontOptions (mark.length() > 1 ? 10.0f : 15.0f, juce::Font::bold));
        g.drawText (mark, circle, juce::Justification::centred);
        g.setColour (cream);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (title, 0, 45, getWidth(), 18, juce::Justification::centred);
        g.setColour (cream.withAlpha (0.55f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (detail, 0, 64, getWidth(), 14, juce::Justification::centred);
    }
};

const char* const sceneNames[] = { "CLEAN", "CRUNCH", "DRIVE", "AMBIENTE", "SOLO" };

juce::Rectangle<float> fit (juce::Rectangle<int> area, float w, float h)
{
    const auto space = area.reduced (8, 4).toFloat();
    const float s = juce::jmin (space.getWidth() / w, space.getHeight() / h);
    return juce::Rectangle<float> (w * s, h * s).withCentre (space.getCentre());
}

// Posicao dentro da imagem do cabecote (1040x484)
juce::Rectangle<int> onAmp (juce::Rectangle<float> amp, float x, float y, float w, float h)
{
    const float s = amp.getWidth() / 1040.0f;
    return juce::Rectangle<float> (amp.getX() + x * s, amp.getY() + y * s, w * s, h * s).toNearestInt();
}

std::unique_ptr<PedalPanel> makeCompPanel (CoroaAmpProcessor& processor)
{
    return std::make_unique<PedalPanel> (processor, art (ArtData::pedal_comp_png, ArtData::pedal_comp_pngSize),
        "COMP", juce::Colour (0xffffc9c4), "compOn", std::vector<PedalPanel::Knob> {
            { "compSustain", "SUSTAIN", 162, 142 }, { "compLevel", "LEVEL", 438, 142 },
            { "compAttack", "ATTACK", 162, 372 }, { "compBlend", "BLEND", 438, 372 } });
}

std::unique_ptr<PedalPanel> makeDrivePanel (CoroaAmpProcessor& processor)
{
    auto panel = std::make_unique<PedalPanel> (processor, art (ArtData::pedal_drive_png, ArtData::pedal_drive_pngSize),
        "DRIVE", juce::Colour (0xffffd27a), "driveOn", std::vector<PedalPanel::Knob> {
            { "drive", "DRIVE", 162, 160 }, { "driveLevel", "LEVEL", 438, 160 }, { "driveTone", "TONE", 300, 330 } });
    panel->setTypes ("driveType",
        { { "BOOST", 1, "BOOST" }, { "DRIVE", 0, "DRIVE" }, { "DIST", 2, "GAIN" }, { "FUZZ", 3, "FUZZ" } },
        [&processor] (int type) { processor.selectDriveType (type); });
    return panel;
}

void setupKnob (juce::Slider& s, const char* id, juce::Component* popupParent)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setPopupDisplayEnabled (true, true, popupParent);
    s.getProperties().set ("midi", id);
}

// Cabecote ampliado (Modo Live): knobs, modelo e captura.
struct AmpZoom final : juce::Component, private juce::Timer
{
    CoroaAmpProcessor& processor;
    const juce::Image image = art (ArtData::amp_png, ArtData::amp_pngSize);
    static constexpr int count = 7;
    const char* const ids[count] = { "ampGain", "bass", "mid", "treble", "presence", "outputGain", "cut" };
    const char* const names[count] = { "GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "MASTER", "CUT" };
    std::array<juce::Slider, count> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, count> attachments;
    juce::ComboBox model;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttachment;
    juce::TextButton load { "Carregar captura" };

    AmpZoom (CoroaAmpProcessor& p, std::function<void()> loadCapture) : processor (p)
    {
        for (size_t i = 0; i < count; ++i)
        {
            setupKnob (knobs[i], ids[i], this);
            addAndMakeVisible (knobs[i]);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, ids[i], knobs[i]);
        }
        model.addItemList ({ "Captura", "Top Boost", "Clean Boutique", "Brit Chime" }, 1);
        addAndMakeVisible (model);
        modelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "ampModel", model);
        load.onClick = std::move (loadCapture);
        addAndMakeVisible (load);
        startTimerHz (4);
    }

    bool topBoost() const { return juce::roundToInt (processor.apvts.getRawParameterValue ("ampModel")->load()) == 1; }
    juce::Rectangle<float> head() const { return fit (getLocalBounds().withTrimmedBottom (46), 1040.0f, 484.0f); }
    void timerCallback() override { knobs[6].setVisible (topBoost()); repaint(); }

    void resized() override
    {
        auto panel = onAmp (head(), 180, 312, 540, 108);
        const int column = panel.getWidth() / 6;
        for (size_t i = 0; i < 6; ++i)
        {
            auto col = panel.removeFromLeft (column);
            col.removeFromTop (16);
            const int k = juce::jmin (col.getWidth(), col.getHeight(), 84);
            knobs[i].setBounds (col.withSizeKeepingCentre (k, k));
        }
        auto row = getLocalBounds().removeFromBottom (40).reduced (10, 5);
        model.setBounds (row.removeFromLeft (170));
        row.removeFromLeft (10);
        load.setBounds (row.removeFromLeft (150));
        knobs[6].setBounds (row.removeFromRight (36));
        knobs[6].setVisible (topBoost());
    }

    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (image, head());
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (juce::Colour (0xff241a08));
        for (size_t i = 0; i < 6; ++i)
            g.drawText (names[i], knobs[i].getBounds().withHeight (16).translated (0, -15).expanded (10, 0),
                        juce::Justification::centred);
        g.setColour (cream);
        const auto file = processor.getCaptureFile();
        auto row = getLocalBounds().removeFromBottom (40).reduced (10, 5).withTrimmedLeft (340).withTrimmedRight (90);
        g.drawFittedText (file == juce::File() ? juce::String ("Amp embutido")
                                               : (file.existsAsFile() ? "" : "NAO ENCONTRADO: ") + file.getFileNameWithoutExtension(),
                          row, juce::Justification::centred, 1);
        if (knobs[6].isVisible())
            g.drawText ("CUT", knobs[6].getBounds().translated (-40, 0), juce::Justification::centred);
    }
};

// Gabinete ampliado (Modo Live): escolha da caixa / IR e CAB MIX.
struct CabZoom final : juce::Component, private juce::Timer
{
    CoroaAmpProcessor& processor;
    const juce::Image image = art (ArtData::cab_png, ArtData::cab_pngSize);
    juce::ComboBox box;
    juce::TextButton load { "Carregar IR" };
    juce::Slider mix;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    juce::Array<juce::File> files;
    juce::String signature;

    CabZoom (CoroaAmpProcessor& p, std::function<void()> loadIR) : processor (p)
    {
        setupKnob (mix, "cabMix", this);
        mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, "cabMix", mix);
        load.onClick = std::move (loadIR);
        box.onChange = [this]
        {
            const int id = box.getSelectedId();
            const auto irs = CoroaAmpProcessor::embeddedIRs();
            if (id == 1)
                processor.clearCabIR();
            else if (id >= 100 && id - 100 < files.size())
                processor.loadCabIR (files[id - 100]);
            else if (id >= 2 && id - 2 < irs.size())
                processor.useEmbeddedIR (irs[id - 2]);
        };
        for (juce::Component* c : { (juce::Component*) &box, (juce::Component*) &load, (juce::Component*) &mix })
            addAndMakeVisible (c);
        timerCallback();
        startTimer (1000);
    }

    void timerCallback() override
    {
        if (box.isPopupActive())
            return;
        const auto irs = CoroaAmpProcessor::embeddedIRs();
        const auto choice = processor.getCabChoice();
        const bool userFile = choice.isNotEmpty() && ! choice.startsWith ("embutido:");
        files = CoroaAmpProcessor::irFiles();
        if (userFile)
            files.addIfNotAlreadyThere (processor.getCabIRFile());
        juce::String now = irs.joinIntoString ("|");
        for (const auto& f : files)
            now << "|" << f.getFullPathName();
        if (now != signature || box.getNumItems() == 0)
        {
            signature = now;
            box.clear (juce::dontSendNotification);
            box.addItem ("Caixa simples", 1);
            for (int i = 0; i < irs.size(); ++i)
                box.addItem (irs[i].upToLastOccurrenceOf (".", false, false), i + 2);
            for (int i = 0; i < files.size(); ++i)
                box.addItem (files[i].getFileNameWithoutExtension(), i + 100);
        }
        box.setSelectedId (userFile ? files.indexOf (processor.getCabIRFile()) + 100 : choice.isEmpty() ? 1
                             : irs.indexOf (choice.fromFirstOccurrenceOf (":", false, false)) + 2,
                           juce::dontSendNotification);
    }

    void resized() override
    {
        auto row = getLocalBounds().removeFromBottom (52).reduced (10, 2);
        load.setBounds (row.removeFromLeft (130).withSizeKeepingCentre (130, 30));
        row.removeFromLeft (10);
        mix.setBounds (row.removeFromRight (48));
        row.removeFromRight (80);
        box.setBounds (row.withSizeKeepingCentre (row.getWidth(), 30));
    }

    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (image, fit (getLocalBounds().withTrimmedBottom (54), (float) image.getWidth(), (float) image.getHeight()));
        g.setColour (cream);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("CAB MIX", mix.getBounds().translated (-70, 0).withWidth (66), juce::Justification::centredRight);
    }
};
} // namespace

struct CoroaAmpEditor::Impl
{
    CoroaLookAndFeel lnf;
    juce::Image amp = art (ArtData::amp_png, ArtData::amp_pngSize);
    juce::Image cabinet = art (ArtData::cab_png, ArtData::cab_pngSize);
    juce::Image back = art (ArtData::fundo_jpg, ArtData::fundo_jpgSize);
    juce::Image logo = art (ArtData::logo_png, ArtData::logo_pngSize);

    // amp: GAIN BASS MID TREBLE PRESENCE MASTER; barra: INPUT GATE; caixa: CAB MIX
    std::array<juce::Slider, 10> knobs;
    juce::Slider volume;
    juce::Label volumeLabel;
    std::array<juce::Label, 10> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> attachments;
    juce::ComboBox modelBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttachment;

    juce::TextButton prev { "<" }, next { ">" }, preset, saveButton { "SALVAR" };
    MidiButton mute { "MUTE" };
    TapButton tapButton, midiButton; // com a luzinha de tempo / de MIDI recebido
    RightClick rightClick;
    juce::TextButton loadNam { "Carregar captura" }, clearNam { "X" }, loadIr { "Carregar IR" };
    juce::Label namName;
    juce::ComboBox cabBox;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> nameWindow;

    std::unique_ptr<DelayPanel> delayPanel;
    std::unique_ptr<ModPanel> modPanel;
    std::unique_ptr<LiveView> live;
    MidiButton liveButton { "LIVE" }, gateButton { "GATE" };
    std::unique_ptr<PedalPanel> compPanel, drivePanel;
    std::unique_ptr<ReverbPanel> reverbPanel;
    std::array<ChainTile, 8> tiles; // indice = View
    std::array<juce::Rectangle<int>, 7> slots; // posicoes na tela, da esquerda para a direita
    juce::ComponentAnimator animator;  // os blocos deslizam ao trocar de lugar
    int dragTile = -1;                 // bloco sendo arrastado
    CoroaAmpProcessor::Order dragOrder {}; // ordem que vai valer se soltar agora
    std::array<Card, CoroaAmpProcessor::numScenes> scenes;
    Card tunerCard;
    juce::Array<juce::File> irFiles, shownIRs;
    juce::String irSignature;
    juce::uint32 irScan = 0;
};

static const char* const onParams[] = { nullptr, "compOn", "driveOn", "ampOn", "cabOn", "modOn", "delayOn", "reverbOn" };

namespace
{
// bloco da cadeia de cada tela (afinador: nenhum)
const int blockOfView[] = { -1, CoroaAmpProcessor::compBlock, CoroaAmpProcessor::driveBlock,
    CoroaAmpProcessor::ampBlock, CoroaAmpProcessor::ampBlock, CoroaAmpProcessor::modBlock,
    CoroaAmpProcessor::delayBlock, CoroaAmpProcessor::reverbBlock };

// telas na ordem em que aparecem na cadeia
std::array<int, 8> chainViews (const CoroaAmpProcessor::Order& order)
{
    std::array<int, 8> views { 0 };
    size_t n = 1;
    for (int block : order)
        for (int v = 1; v < 8; ++v)
            if (blockOfView[v] == block)
                views[n++] = v;
    return views;
}
}

namespace
{
// O Android nao filtra por extensoes que ele nao conhece (.nam): mostra tudo.
juce::String anyOnAndroid (const char* pattern)
{
   #if JUCE_ANDROID
    juce::ignoreUnused (pattern);
    return "*";
   #else
    return pattern;
   #endif
}

// O Android devolve um endereco (content://), nao um arquivo: copia para a pasta do app.
juce::File pickedFile (const juce::FileChooser& chooser, const juce::File& folder)
{
   #if JUCE_ANDROID
    const auto url = chooser.getURLResult();
    if (url.isEmpty())
        return {};
    auto name = url.getFileName();
    if (const auto document = juce::AndroidDocument::fromDocument (url))
        name = document.getInfo().getName();
    auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress));
    if (in == nullptr || name.isEmpty())
        return {};
    folder.createDirectory();
    const auto target = folder.getChildFile (juce::File::createLegalFileName (name));
    juce::MemoryBlock data;
    in->readIntoMemoryBlock (data);
    return target.replaceWithData (data.getData(), data.getSize()) ? target : juce::File();
   #else
    juce::ignoreUnused (folder);
    return chooser.getResult();
   #endif
}
}

CoroaAmpEditor::CoroaAmpEditor (CoroaAmpProcessor& p)
    : AudioProcessorEditor (&p), processor (p), impl (std::make_unique<Impl>())
{
    setLookAndFeel (&impl->lnf);
    impl->lnf.setColour (juce::TextButton::buttonColourId, panelDark);
    impl->lnf.setColour (juce::TextButton::textColourOffId, cream);
    impl->lnf.setColour (juce::TextButton::textColourOnId, bgDark);
    impl->lnf.setColour (juce::TextButton::buttonOnColourId, gold);
    impl->lnf.setColour (juce::ComboBox::backgroundColourId, panelDark);
    impl->lnf.setColour (juce::ComboBox::textColourId, cream);
    impl->lnf.setColour (juce::PopupMenu::backgroundColourId, panelDark);

    const char* names[] = { "GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "MASTER", "INPUT", "GATE", "CAB MIX", "CUT" };
    const char* ids[] = { "ampGain", "bass", "mid", "treble", "presence", "outputGain", "inputGain", "gate", "cabMix", "cut" };
    for (size_t i = 0; i < 10; ++i)
    {
        auto& s = impl->knobs[i];
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.getProperties().set ("midi", ids[i]);
        addAndMakeVisible (s);
        impl->attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, ids[i], s);
        auto& l = impl->labels[i];
        l.setText (names[i], juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, i < 6 ? juce::Colour (0xff241a08) : cream);
        l.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    }

    impl->volume.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    impl->volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    impl->volume.setRange (CoroaAmpProcessor::minVolumeDb, CoroaAmpProcessor::maxVolumeDb, 0.5);
    impl->volume.setSkewFactorFromMidPoint (0.0); // 0 dB no meio do knob
    impl->volume.setTextValueSuffix (" dB");
    impl->volume.setDoubleClickReturnValue (true, 0.0);
    impl->volume.setPopupDisplayEnabled (true, true, this);
    impl->volume.setValue (processor.getVolume(), juce::dontSendNotification);
    impl->volume.onValueChange = [this] { processor.setVolume ((float) impl->volume.getValue()); };
    addAndMakeVisible (impl->volume);
    impl->volumeLabel.setText ("VOLUME", juce::dontSendNotification);
    impl->volumeLabel.setColour (juce::Label::textColourId, cream);
    impl->volumeLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    impl->volumeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (impl->volumeLabel);

    for (juce::Button* b : std::initializer_list<juce::Button*> { &impl->prev, &impl->next, &impl->preset, &impl->saveButton,
                             &impl->mute, &impl->liveButton, &impl->gateButton, &impl->loadNam, &impl->clearNam, &impl->loadIr, &impl->midiButton })
        addAndMakeVisible (*b);
    impl->prev.onClick = [this] { stepPreset (-1); };
    impl->next.onClick = [this] { stepPreset (1); };
    impl->preset.onClick = [this] { presetMenu(); };
    impl->saveButton.onClick = [this] { save (processor.getPresetName().isEmpty()); };
    impl->liveButton.onClick = [this] { setLive (true); };
    impl->gateButton.getProperties().set ("midi", "gateOn");
    impl->midiButton.setButtonText ("   MIDI");
    impl->midiButton.onClick = [this] { midiMapMenu(); };
    impl->tapButton.setTriggeredOnMouseDown (true); // marca o tempo na hora do toque
    impl->tapButton.onClick = [this] { processor.tap(); refresh(); };
    addAndMakeVisible (impl->tapButton);
    impl->mute.onClick = [this] { processor.muted = ! processor.muted.load(); refresh(); };
    impl->loadNam.onClick = [this] { chooseFile (true); };
    impl->clearNam.onClick = [this] { processor.clearCapture(); refresh(); };
    impl->loadIr.onClick = [this] { chooseFile (false); };
    impl->namName.setColour (juce::Label::textColourId, cream);
    impl->namName.setJustificationType (juce::Justification::centred);
    impl->namName.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (impl->namName);
    impl->modelBox.addItemList ({ "Captura", "Top Boost", "Clean Boutique", "Brit Chime" }, 1); // antes do attachment
    addAndMakeVisible (impl->modelBox);
    impl->modelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "ampModel", impl->modelBox);
    impl->cabBox.onChange = [this] { chooseCab(); };
    impl->mute.getProperties().set ("midi", "mute");
    impl->tapButton.getProperties().set ("midi", "tap");
    impl->rightClick.onClick = [this] (const juce::MouseEvent& e) { midiMenu (e.eventComponent, e.position); };
    addMouseListener (&impl->rightClick, true); // botao direito em qualquer controle
    addAndMakeVisible (impl->cabBox);

    auto toggle = [this] (const char* id)
    {
        if (auto* param = processor.apvts.getParameter (id))
            param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
        refresh();
    };
    impl->gateButton.onClick = [toggle] { toggle ("gateOn"); };

    impl->delayPanel = std::make_unique<DelayPanel> (processor);
    impl->modPanel = std::make_unique<ModPanel> (processor);
    addChildComponent (*impl->modPanel);
    impl->compPanel = makeCompPanel (processor);
    impl->drivePanel = makeDrivePanel (processor);
    addChildComponent (*impl->compPanel);
    impl->reverbPanel = std::make_unique<ReverbPanel> (processor);
    addChildComponent (*impl->delayPanel);
    addChildComponent (*impl->drivePanel);
    addChildComponent (*impl->reverbPanel);

    const char* tileNames[] = { "AFINADOR", "COMP", "DRIVE", "AMP", "CAB", "MOD", "DELAY", "REVERB" };
    const juce::Image thumbs[] = { {}, art (ArtData::pedal_comp_png, ArtData::pedal_comp_pngSize),
        art (ArtData::pedal_drive_png, ArtData::pedal_drive_pngSize), impl->amp,
        impl->cabinet, art (ArtData::pedal_mod_png, ArtData::pedal_mod_pngSize), art (ArtData::pedal_delay_png, ArtData::pedal_delay_pngSize),
        art (ArtData::pedal_reverb_png, ArtData::pedal_reverb_pngSize) };
    for (size_t i = 0; i < 8; ++i)
    {
        auto& t = impl->tiles[i];
        t.name = tileNames[i];
        t.image = thumbs[i];
        t.onOpen = [this, i] { showView ((View) i); };
        t.onToggle = [this, toggle, i]
        {
            if (i == 0) { processor.tuning = ! processor.tuning.load(); showView (View::tuner); }
            else toggle (onParams[i]);
        };
        t.getProperties().set ("midi", i == 0 ? "tuner" : onParams[i]);
        if (i > 0)
        {
            t.onGrab = [this] { impl->animator.cancelAllAnimations (true); };
            t.onDrag = [this, i] { previewDrag ((int) i); };
            t.onDrop = [this, i] { dropBlock ((int) i); };
        }
        addAndMakeVisible (t);
        t.setVisible (i > 0); // o afinador nao faz parte da cadeia
    }
    auto dot = [this] (size_t tile, float x, float y, float size, const char* id, bool pedal)
    {
        auto& t = impl->tiles[tile];
        t.dotImage = pedal ? impl->lnf.pedalKnob : impl->lnf.knobImage;
        t.dots.push_back ({ x, y, size, processor.apvts.getParameter (id) });
    };
    dot (1, 162, 142, 150, "compSustain", true);
    dot (1, 438, 142, 150, "compLevel", true);
    dot (1, 162, 372, 150, "compAttack", true);
    dot (1, 438, 372, 150, "compBlend", true);
    dot (2, 162, 160, 150, "drive", true);
    dot (2, 438, 160, 150, "driveLevel", true);
    dot (2, 300, 330, 150, "driveTone", true);
    const char* ampIds[] = { "ampGain", "bass", "mid", "treble", "presence", "outputGain" };
    for (int i = 0; i < 6; ++i)
        dot (3, 225.0f + 90.0f * (float) i, 377.0f, 76.0f, ampIds[i], false);
    dot (6, 140, 188, 150, "delayTime", true);
    dot (6, 367, 188, 150, "delayFeedback", true);
    dot (6, 594, 188, 150, "delayMix", true);
    dot (6, 820, 188, 150, "delayTone", true);
    dot (5, 162, 142, 150, "chorusRate", true);
    dot (5, 438, 142, 150, "chorusDepth", true);
    dot (5, 300, 270, 150, "chorusMix", true);
    dot (7, 140, 188, 150, "reverbMix", true);
    dot (7, 367, 188, 150, "reverbSize", true);
    dot (7, 594, 188, 150, "reverbTone", true);
    dot (7, 820, 188, 150, "reverbPreDelay", true);

    for (int i = 0; i < CoroaAmpProcessor::numScenes; ++i)
    {
        auto& c = impl->scenes[(size_t) i];
        c.mark = juce::String::charToString ((juce::juce_wchar) ('A' + i));
        c.title = sceneNames[i];
        c.getProperties().set ("midi", "scene:" + juce::String (i));
        c.onClick = [this, i] { processor.applyScene (i); refresh(); };
        addAndMakeVisible (c);
    }
    impl->tunerCard.getProperties().set ("midi", "tuner");
    impl->tunerCard.onClick = [this] { processor.tuning = ! processor.tuning.load();
                                       showView (processor.tuning.load() ? View::tuner : View::amp); };
    addAndMakeVisible (impl->tunerCard);

    setResizable (true, true);
    setResizeLimits (1040, 720, 1600, 1080);
    setSize (1180, 800);
    showView (View::amp);
    if (processor.liveView)
        setLive (true);
   #if JUCE_ANDROID
    startTimerHz (12); // menos redesenho, sobra processador para o som
   #else
    startTimerHz (20);
   #endif
}

CoroaAmpEditor::~CoroaAmpEditor()
{
    processor.tuning = false; // nunca deixar o audio mudo com a janela fechada
    processor.muted = false;
    setLookAndFeel (nullptr);
}

void CoroaAmpEditor::showView (View next)
{
    view = next;
    if (view != View::tuner)
        processor.tuning = false;
    const bool amp = view == View::amp;
    for (size_t i = 0; i < 6; ++i) { impl->knobs[i].setVisible (amp); impl->labels[i].setVisible (amp); }
    for (juce::Component* c : { (juce::Component*) &impl->loadNam, (juce::Component*) &impl->clearNam, (juce::Component*) &impl->namName })
        c->setVisible (amp);
    impl->modelBox.setVisible (amp);
    impl->cabBox.setVisible (view == View::cab);
    impl->knobs[8].setVisible (view == View::cab);
    impl->labels[8].setVisible (view == View::cab);
    impl->loadIr.setVisible (view == View::cab);
    impl->compPanel->setVisible (view == View::comp);
    impl->drivePanel->setVisible (view == View::drive);
    impl->delayPanel->setVisible (view == View::delay);
    impl->modPanel->setVisible (view == View::mod);
    impl->reverbPanel->setVisible (view == View::reverb);
    refresh();
}

void CoroaAmpEditor::timerCallback()
{
    if (processor.tuning.load() && ++ticks % 2 == 0)
    {
        const float f = processor.detectPitch();
        pitch = f;
    }
    if (processor.liveView && impl->live != nullptr)
        impl->live->refresh (pitch); // o STUDIO fica escondido atras: nao redesenha
    else
        refresh();
}

// Sincroniza a interface com o estado do plugin.
void CoroaAmpEditor::refresh()
{
    auto on = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load() > 0.5f; };
    const bool tuning = processor.tuning.load();
    auto capture = processor.getCaptureFile();
    const auto builtIn = CoroaAmpProcessor::embeddedCapture();
    juce::String captureName = capture != juce::File() ? capture.getFileNameWithoutExtension()
                             : builtIn.isNotEmpty() ? builtIn.upToLastOccurrenceOf (".", false, false)
                             : juce::String ("Amp embutido");
    if (capture != juce::File() && ! capture.existsAsFile())
        captureName = "NAO ENCONTRADO: " + captureName;
    const double rate = processor.getCaptureSampleRate();
    const bool wrongRate = rate > 0.0 && processor.getSampleRate() > 0.0 && std::abs (rate - processor.getSampleRate()) > 1.0;
    impl->namName.setText (wrongRate ? "AJUSTE O AUDIO PARA " + juce::String (juce::roundToInt (rate)) + " Hz" : captureName,
                           juce::dontSendNotification);

    const int model = juce::roundToInt (processor.apvts.getRawParameterValue ("ampModel")->load());
    const bool topBoost = model == 1;
    if (model != 0)
    {
        captureName = impl->modelBox.getItemText (model);
        impl->namName.setText (captureName + " (captura nao usada)", juce::dontSendNotification);
    }
    impl->knobs[9].setVisible (view == View::amp && topBoost);
    impl->labels[9].setVisible (view == View::amp && topBoost);

    const char* prefixes[] = { "chorus", "detune", "rotary", "tremolo" };
    juce::StringArray mods;
    for (int t = 0; t < 4; ++t)
        if (on ((juce::String (prefixes[t]) + "On").toRawUTF8()))
            mods.add (processor.apvts.getParameter (juce::String (prefixes[t]) + "On")->getName (20));
    const juce::String modDetail = mods.size() > 1 ? juce::String (mods.size()) + " efeitos"
                                 : mods.isEmpty() ? juce::String ("nenhum") : mods[0];
    const juce::String edited (prefixes[impl->modPanel->selectedType()]);
    auto& modDots = impl->tiles[5].dots;
    modDots[0].param = processor.apvts.getParameter (edited + "Rate");
    modDots[1].param = processor.apvts.getParameter (edited + "Depth");
    modDots[2].param = processor.apvts.getParameter (edited + "Mix");

    const juce::String details[] = {
        tuning ? "mudo" : "desligado",
        juce::String (juce::roundToInt (processor.apvts.getRawParameterValue ("compSustain")->load())) + "%",
        processor.apvts.getParameter ("driveType")->getCurrentValueAsText().replace ("Overdrive", "Drive").replace ("Distortion", "Dist")
            + " " + juce::String (juce::roundToInt (processor.apvts.getRawParameterValue ("drive")->load())) + "%",
        captureName,
        processor.getCabChoice().isEmpty() ? "simples" : "IR",
        modDetail,
        juce::String (juce::roundToInt (processor.currentDelayMs.load())) + " ms",
        juce::String (on ("reverbSwell") ? "Swell + " : "") + processor.apvts.getParameter ("reverbType")->getCurrentValueAsText() + " "
            + juce::String (juce::roundToInt (processor.apvts.getRawParameterValue ("reverbMix")->load())) + "%" };
    for (size_t i = 0; i < 8; ++i)
    {
        auto& t = impl->tiles[i];
        t.on = i == 0 ? tuning : on (onParams[i]);
        t.selected = (int) view == (int) i;
        t.detail = details[i];
        t.repaint();
    }

    const bool gateOn = on ("gateOn");
    impl->gateButton.setToggleState (gateOn, juce::dontSendNotification);
    impl->knobs[7].setAlpha (gateOn ? 1.0f : 0.4f);
    impl->volume.setValue (processor.getVolume(), juce::dontSendNotification);
    impl->mute.setToggleState (processor.muted.load(), juce::dontSendNotification);
    const double bpm = processor.currentBpm.load(); // pisca no tempo
    impl->tapButton.setButtonText ("   TAP  " + juce::String (juce::roundToInt (bpm)));
    impl->tapButton.beat = std::fmod (juce::Time::getMillisecondCounterHiRes(), 60000.0 / bpm) < 90.0;
    impl->tapButton.repaint();
    impl->midiButton.setToggleState (processor.midiLearnTarget().isNotEmpty(), juce::dontSendNotification);
    impl->midiButton.beat = processor.midiStatusTime != 0 // pisca a cada mensagem do controlador
                         && juce::Time::getMillisecondCounter() - processor.midiStatusTime < 150;
    impl->midiButton.repaint();

    const auto files = CoroaAmpProcessor::presetFiles();
    const auto name = processor.getPresetName();
    int index = -1;
    for (int i = 0; i < files.size(); ++i)
        if (files[i].getFileNameWithoutExtension() == name)
            index = i;
    impl->preset.setButtonText (index < 0 ? juce::String ("Sem preset (toque para escolher)")
                                          : juce::String (index + 1).paddedLeft ('0', 2) + "  " + name);

    for (int i = 0; i < CoroaAmpProcessor::numScenes; ++i)
    {
        impl->scenes[(size_t) i].active = i == processor.getCurrentScene();
        impl->scenes[(size_t) i].repaint();
    }
    impl->tunerCard.mark = "AF";
    impl->tunerCard.title = "AFINADOR";
    impl->tunerCard.detail = tuning ? "ligado (mudo)" : "desligado";
    impl->tunerCard.active = tuning;
    impl->tunerCard.repaint();

    // lista de caixas: embutidas + arquivos das pastas (relidas a cada 2 s)
    auto& box = impl->cabBox;
    if (view == View::cab && ! box.isPopupActive())
    {
        const auto irs = CoroaAmpProcessor::embeddedIRs();
        const auto choice = processor.getCabChoice();
        const bool userFile = choice.isNotEmpty() && ! choice.startsWith ("embutido:");
        const auto current = processor.getCabIRFile();
        const auto now = juce::Time::getMillisecondCounter();
        if (now - impl->irScan > 2000 || box.getNumItems() == 0)
        {
            impl->irScan = now;
            impl->irFiles = CoroaAmpProcessor::irFiles();
        }
        auto listed = impl->irFiles;
        if (userFile)
            listed.addIfNotAlreadyThere (current);
        juce::String signature = irs.joinIntoString ("|");
        for (const auto& f : listed)
            signature << "|" << f.getFullPathName();
        if (signature != impl->irSignature || box.getNumItems() == 0)
        {
            impl->irSignature = signature;
            box.clear (juce::dontSendNotification);
            box.addItem ("Caixa simples", 1);
            for (int i = 0; i < irs.size(); ++i)
                box.addItem (irs[i].upToLastOccurrenceOf (".", false, false), i + 2);
            for (int i = 0; i < listed.size(); ++i)
                box.addItem (listed[i].getFileNameWithoutExtension(), i + 100);
            box.addSeparator();
            box.addItem ("Abrir a pasta de IRs...", 2000);
        }
        box.setSelectedId (userFile ? listed.indexOf (current) + 100 : choice.isEmpty() ? 1
                             : irs.indexOf (choice.fromFirstOccurrenceOf (":", false, false)) + 2,
                           juce::dontSendNotification);
        impl->shownIRs = listed;
    }
    layoutChain(); // a ordem pode mudar (preset ou projeto aberto)
    repaint (chainArea);
    repaint (headerArea);
    repaint (mainArea);
}

void CoroaAmpEditor::chooseCab()
{
    const int id = impl->cabBox.getSelectedId();
    const auto irs = CoroaAmpProcessor::embeddedIRs();
    if (id == 1)
        processor.clearCabIR();
    else if (id == 2000)
    {
        CoroaAmpProcessor::irFolder().createDirectory();
        CoroaAmpProcessor::irFolder().revealToUser();
    }
    else if (id >= 100 && id - 100 < impl->shownIRs.size())
        showError (processor.loadCabIR (impl->shownIRs[id - 100]));
    else if (id >= 2 && id - 2 < irs.size())
        showError (processor.useEmbeddedIR (irs[id - 2]));
    refresh();
}

// Menu do botao direito: aprender ou remover o MIDI de um controle.
void CoroaAmpEditor::openMidiMenuAt (juce::Point<int> point)
{
    auto* c = getComponentAt (point);
    if (c == nullptr)
        c = this;
    midiMenu (c, c->getLocalPoint (this, point.toFloat()));
}

void CoroaAmpEditor::midiMenu (juce::Component* clicked, juce::Point<float> position)
{
    juce::String target;
    std::function<void()> remove; // pedal do Modo Live: "excluir" no mesmo menu
    for (auto* c = clicked; c != nullptr && c != this && ! remove; c = c->getParentComponent())
        if (auto* pedal = dynamic_cast<RemovablePedal*> (c))
            remove = pedal->remover (clicked);
    for (auto* c = clicked; c != nullptr && c != this && target.isEmpty(); c = c->getParentComponent())
    {
        if (auto* painted = dynamic_cast<MidiTargets*> (c))
            target = painted->midiTargetAt (c->getLocalPoint (clicked, position));
        if (target.isEmpty())
            target = c->getProperties()["midi"].toString();
    }
    if (target.isEmpty() && ! remove)
    {
        if (processor.midiLearnTarget().isNotEmpty())
            processor.midiLearn ({});
        else
            midiMapMenu(); // botao direito no fundo
        return;
    }

    juce::PopupMenu menu;
    if (remove)
        menu.addItem (20, "Excluir pedal da cadeia");
    if (target.isEmpty())
    {
        menu.addItem (21, "Mapear MIDI...");
        menu.showMenuAsync (juce::PopupMenu::Options(),
            [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), remove] (int choice)
            {
                if (choice == 20) remove();
                if (choice == 21 && safe != nullptr) safe->midiMapMenu();
            });
        return;
    }
    if (remove)
        menu.addSeparator();
    menu.addSectionHeader (midiName (target));
    if (processor.midiLearnTarget() == target)
        menu.addItem (1, "Cancelar MIDI Learn");
    else
        menu.addItem (2, "MIDI Learn");
    const auto mapped = processor.midiDescription (target);
    if (mapped.isNotEmpty())
    {
        menu.addItem (3, "Remover MIDI (" + mapped + ")");
        auto* param = processor.apvts.getParameter (target);
        if (processor.midiUsesCC (target) && dynamic_cast<juce::AudioParameterFloat*> (param) == nullptr)
        {
            const int mode = processor.midiMode (target);
            juce::PopupMenu how;
            how.addItem (10, "So quando manda valor alto (solta mandando 0)", true, mode == CoroaAmpProcessor::midiPress);
            how.addItem (11, "Toda mensagem alterna", true, mode == CoroaAmpProcessor::midiAny);
            if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
                how.addItem (12, "Segue o valor (127 liga, 0 desliga)", true, mode == CoroaAmpProcessor::midiFollow);
            menu.addSubMenu ("Como o botao responde", how);
        }
    }
    menu.addSeparator();
    menu.addItem (5, "Limpar todo o MIDI");
    menu.showMenuAsync (juce::PopupMenu::Options(),
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), target, remove] (int choice)
        {
            if (safe == nullptr || choice == 0)
                return;
            if (choice == 20)
            {
                remove();
                return;
            }
            auto& p = safe->processor;
            if (choice == 1) p.midiLearn ({});
            if (choice == 2) p.midiLearn (target);
            if (choice == 3) p.midiForget (target);
            if (choice >= 10) p.setMidiMode (target, choice - 10);
            if (choice == 5) p.midiForgetAll();
            safe->refresh();
        });
}

// Botao MIDI: salvar e abrir o mapeamento, e ver o que esta mapeado.
void CoroaAmpEditor::midiMapMenu()
{
    const auto targets = processor.midiTargets();
    juce::PopupMenu menu;
    menu.addSectionHeader ("Mapeamento MIDI (guardado neste computador)");
    menu.addItem (1, "Salvar em arquivo...", ! targets.isEmpty());
    menu.addItem (2, "Abrir de um arquivo...");
    menu.addSeparator();
    if (targets.isEmpty())
        menu.addItem (3, "Nada mapeado: botao direito em um controle", false);
    for (int i = 0; i < targets.size(); ++i)
    {
        juce::PopupMenu item;
        item.addItem (100 + i, "Remover");
        menu.addSubMenu (midiName (targets[i]) + "  -  " + processor.midiDescription (targets[i]), item);
    }
    menu.addSeparator();
    menu.addItem (4, "Limpar tudo", ! targets.isEmpty());
    menu.showMenuAsync (juce::PopupMenu::Options(),
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), targets] (int choice)
        {
            if (safe == nullptr || choice == 0)
                return;
            if (choice == 1) safe->midiFile (true);
            if (choice == 2) safe->midiFile (false);
            if (choice == 4) safe->processor.midiForgetAll();
            if (choice >= 100) safe->processor.midiForget (targets[choice - 100]);
            safe->refresh();
        });
}

void CoroaAmpEditor::midiFile (bool saving)
{
    const auto folder = CoroaAmpProcessor::midiFolder();
    folder.createDirectory();
    impl->chooser = std::make_unique<juce::FileChooser> (saving ? "Salvar mapeamento MIDI" : "Abrir mapeamento MIDI",
        saving ? folder.getChildFile ("Meu controlador.coroamidi") : folder, anyOnAndroid ("*.coroamidi"));
    const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
                    | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode);
    impl->chooser->launchAsync (chooserFlags,
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), saving, folder] (const juce::FileChooser& fc)
        {
            if (safe == nullptr)
                return;
            if (saving)
            {
               #if JUCE_ANDROID
                const auto url = fc.getURLResult();
                if (url.isEmpty())
                    return;
                const auto temp = folder.getChildFile ("exportado.coroamidi");
                auto stream = url.createOutputStream();
                if (! safe->processor.exportMidiMap (temp) || stream == nullptr
                    || ! stream->writeText (temp.loadFileAsString(), false, false, nullptr))
                    safe->showError (juce::Result::fail ("Nao consegui salvar o arquivo."));
               #else
                const auto file = fc.getResult();
                if (file != juce::File() && ! safe->processor.exportMidiMap (file.withFileExtension ("coroamidi")))
                    safe->showError (juce::Result::fail ("Nao consegui salvar o arquivo."));
               #endif
            }
            else
            {
                const auto file = pickedFile (fc, folder);
                if (file != juce::File() && ! safe->processor.importMidiMap (file))
                    safe->showError (juce::Result::fail ("Esse arquivo nao e um mapeamento MIDI do Coroa Amp."));
            }
            safe->refresh();
        });
}

juce::String CoroaAmpEditor::midiName (const juce::String& target) const
{
    if (target.startsWith ("scene:"))
        return "Cena " + juce::String::charToString ((juce::juce_wchar) ('A' + target.getTrailingIntValue()));
    if (target == "tap")   return "Tap tempo";
    if (target == "tuner") return "Afinador";
    if (target == "mute")  return "Mute";
    if (auto* p = processor.apvts.getParameter (target))
        return p->getName (40);
    return target;
}

void CoroaAmpEditor::showError (const juce::Result& result)
{
    if (result.failed())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Coroa Amp", result.getErrorMessage());
}

void CoroaAmpEditor::chooseFile (bool capture)
{
    impl->chooser = std::make_unique<juce::FileChooser> (capture ? "Escolha a captura NAM" : "Escolha o IR da caixa",
        capture ? processor.getCaptureFile() : processor.getCabIRFile(),
        anyOnAndroid (capture ? "*.nam" : "*.wav;*.aif;*.aiff"));
    impl->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), capture] (const juce::FileChooser& fc)
        {
            const auto file = pickedFile (fc, capture ? CoroaAmpProcessor::capturesFolder()
                                                      : CoroaAmpProcessor::irFolder());
            if (safe == nullptr || file == juce::File())
                return;
            safe->showError (capture ? safe->processor.loadCapture (file) : safe->processor.loadCabIR (file));
            safe->refresh();
        });
}

// Traz um .coroa de outro lugar para a pasta de presets e ja abre.
void CoroaAmpEditor::importPreset()
{
    impl->chooser = std::make_unique<juce::FileChooser> ("Escolha o preset", juce::File(), anyOnAndroid ("*.coroa"));
    impl->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this)] (const juce::FileChooser& fc)
        {
            auto file = pickedFile (fc, CoroaAmpProcessor::presetFolder());
            if (safe == nullptr || file == juce::File())
                return;
            const auto target = CoroaAmpProcessor::presetFolder().getChildFile (file.getFileName());
            if (file != target)
            {
                target.getParentDirectory().createDirectory();
                if (! file.copyFileTo (target))
                    return safe->showError (juce::Result::fail ("Nao consegui copiar o preset."));
            }
            safe->loadPreset (target);
        });
}

void CoroaAmpEditor::loadPreset (const juce::File& file)
{
    showError (processor.loadPreset (file));
    refresh();
}

void CoroaAmpEditor::stepPreset (int delta)
{
    const auto files = CoroaAmpProcessor::presetFiles();
    if (files.isEmpty())
        return;
    int index = delta > 0 ? -1 : 0;
    for (int i = 0; i < files.size(); ++i)
        if (files[i].getFileNameWithoutExtension() == processor.getPresetName())
            index = i;
    loadPreset (files[(index + delta + files.size()) % files.size()]);
}

void CoroaAmpEditor::presetMenu()
{
    const auto files = CoroaAmpProcessor::presetFiles();
    juce::PopupMenu menu;
    for (int i = 0; i < files.size(); ++i)
        menu.addItem (i + 1, files[i].getFileNameWithoutExtension(), true,
                      files[i].getFileNameWithoutExtension() == processor.getPresetName());
    menu.addSeparator();
    menu.addItem (1000, "Salvar como novo...");
    menu.addItem (1002, "Importar preset...");
    menu.addItem (1001, "Excluir preset atual", processor.getPresetName().isNotEmpty());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (impl->preset),
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), files] (int id)
        {
            if (safe == nullptr || id == 0)
                return;
            if (id == 1000)
                safe->save (true);
            else if (id == 1002)
                safe->importPreset();
            else if (id == 1001) // vai para a Lixeira, da para recuperar
            {
                auto& proc = safe->processor;
                CoroaAmpProcessor::presetFolder().getChildFile (proc.getPresetName() + ".coroa").moveToTrash();
                proc.apvts.state.removeProperty ("presetName", nullptr);
                safe->refresh();
            }
            else
                safe->loadPreset (files[id - 1]);
        });
}

// SALVAR grava a cena atual dentro do preset.
void CoroaAmpEditor::save (bool askName)
{
    if (! askName)
    {
        showError (processor.savePreset (processor.getPresetName()));
        refresh();
        return;
    }
    impl->nameWindow = std::make_unique<juce::AlertWindow> ("Salvar preset", "Nome do preset:", juce::MessageBoxIconType::NoIcon, this);
    impl->nameWindow->addTextEditor ("name", processor.getPresetName());
    impl->nameWindow->addButton ("Salvar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    impl->nameWindow->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    impl->nameWindow->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this)] (int button)
        {
            if (safe == nullptr)
                return;
            const auto name = safe->impl->nameWindow->getTextEditorContents ("name");
            safe->impl->nameWindow->setVisible (false);
            if (button == 1)
                safe->showError (safe->processor.savePreset (name));
            safe->refresh();
        }));
}

void CoroaAmpEditor::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (62);
    chainArea  = area.removeFromTop (138);
    scenesArea = area.removeFromBottom (96);
    ioArea     = area.removeFromBottom (64);
    mainArea   = area;

    // topo: navegacao de presets, salvar, mute
    auto top = headerArea.withTrimmedLeft (230).reduced (0, 14);
    impl->prev.setBounds (top.removeFromLeft (40));
    impl->preset.setBounds (top.removeFromLeft (170));
    impl->next.setBounds (top.removeFromLeft (40));
    top.removeFromLeft (16);
    impl->saveButton.setBounds (top.removeFromLeft (78));
    top.removeFromLeft (8);
    impl->mute.setBounds (top.removeFromLeft (62));
    top.removeFromLeft (8);
    impl->tapButton.setBounds (top.removeFromLeft (86));
    top.removeFromLeft (8);
    impl->midiButton.setBounds (top.removeFromLeft (64));
    top.removeFromLeft (8);
    impl->liveButton.setBounds (top.removeFromLeft (64));

    auto chain = chainArea.reduced (60, 0).withTrimmedTop (24);
    const int gap = 20, w = juce::jmin (108, (chain.getWidth() - 6 * gap) / 7);
    chain = chain.withSizeKeepingCentre (w * 7 + gap * 6, chain.getHeight());
    for (auto& slot : impl->slots)
    {
        slot = chain.removeFromLeft (w);
        chain.removeFromLeft (gap);
    }
    layoutChain();

    // modelo do amp e CUT no canto da area central
    auto corner = mainArea.withHeight (44).reduced (16, 8);
    impl->modelBox.setBounds (corner.removeFromLeft (180));
    corner.removeFromLeft (16);
    impl->labels[9].setBounds (corner.removeFromLeft (46));
    impl->knobs[9].setBounds (corner.removeFromLeft (44));

    const auto amp = fit (mainArea, 1040.0f, 484.0f);
    auto panel = onAmp (amp, 180, 312, 540, 108);
    const int column = panel.getWidth() / 6;
    for (size_t i = 0; i < 6; ++i)
    {
        auto col = panel.removeFromLeft (column);
        impl->labels[i].setBounds (col.removeFromTop (16));
        const int k = juce::jmin (col.getWidth(), col.getHeight(), 84);
        impl->knobs[i].setBounds (col.withSizeKeepingCentre (k, k));
    }
    impl->delayPanel->setBounds (mainArea);
    impl->modPanel->setBounds (mainArea);
    impl->compPanel->setBounds (mainArea);
    impl->drivePanel->setBounds (mainArea);
    impl->reverbPanel->setBounds (mainArea);

    // barra de baixo: INPUT | captura ou IR | GATE e VOLUME
    auto io = ioArea.reduced (60, 6);
    auto volume = io.removeFromRight (120);
    impl->volumeLabel.setBounds (volume.removeFromLeft (62));
    impl->volume.setBounds (volume.removeFromLeft (52));
    auto placeKnob = [this] (size_t i, juce::Rectangle<int> r)
    {
        impl->labels[i].setBounds (r.removeFromLeft (52));
        impl->knobs[i].setBounds (r.removeFromLeft (52));
    };
    placeKnob (6, io.removeFromLeft (110));
    {
        auto gateArea = io.removeFromRight (118);
        impl->labels[7].setVisible (false); // o proprio botao diz GATE e liga/desliga
        impl->gateButton.setBounds (gateArea.removeFromLeft (64).withSizeKeepingCentre (60, 28));
        impl->knobs[7].setBounds (gateArea.removeFromLeft (52));
    }
    auto files = io.withSizeKeepingCentre (juce::jmin (560, io.getWidth()), 30);
    auto ir = files;
    impl->loadNam.setBounds (files.removeFromLeft (150));
    impl->clearNam.setBounds (files.removeFromRight (34));
    impl->namName.setBounds (files.reduced (8, 0));
    impl->loadIr.setBounds (ir.removeFromLeft (150));
    auto mixArea = ir.removeFromRight (126).withSizeKeepingCentre (126, 52);
    impl->labels[8].setBounds (mixArea.removeFromLeft (72));
    impl->knobs[8].setBounds (mixArea.removeFromLeft (52));
    impl->cabBox.setBounds (ir.withTrimmedLeft (8));

    auto row = scenesArea.reduced (60, 5);
    const int cards = CoroaAmpProcessor::numScenes + 1;
    const int cw = juce::jmin (150, row.getWidth() / cards);
    row = row.withSizeKeepingCentre (cw * cards, row.getHeight());
    for (auto& c : impl->scenes)
        c.setBounds (row.removeFromLeft (cw));
    impl->tunerCard.setBounds (row.removeFromLeft (cw));
    if (impl->live != nullptr)
        impl->live->setBounds (getLocalBounds());
}

// STUDIO <-> LIVE: a mesma engine e os mesmos parametros, so muda a tela.
void CoroaAmpEditor::setLive (bool shouldBeLive)
{
    processor.liveView = shouldBeLive;
    if (shouldBeLive)
    {
        if (impl->live == nullptr)
        {
            LiveView::Actions actions;
            actions.stepPreset = [this] (int delta) { stepPreset (delta); };
            actions.presets = [this] { presetMenu(); };
            actions.menu = [this]
            {
                juce::PopupMenu menu;
                menu.addItem (1, "Salvar preset");
                menu.addItem (2, "Presets...");
                menu.addItem (3, "Mapear MIDI...");
                menu.addItem (4, "Voltar ao STUDIO");
                menu.showMenuAsync (juce::PopupMenu::Options(),
                    [safe = juce::Component::SafePointer<CoroaAmpEditor> (this)] (int choice)
                    {
                        if (safe == nullptr) return;
                        if (choice == 1) safe->save (safe->processor.getPresetName().isEmpty());
                        if (choice == 2) safe->presetMenu();
                        if (choice == 3) safe->midiMapMenu();
                        if (choice == 4) safe->setLive (false);
                    });
            };
            actions.studio = [this] { setLive (false); };
            for (int i = 0; i < CoroaAmpProcessor::numScenes; ++i)
                actions.sceneNames.add (sceneNames[i]);
            actions.zoom = [this] (int block, float& aspect) -> std::unique_ptr<juce::Component>
            {
                aspect = 600.0f / 820.0f;
                switch (block)
                {
                    case CoroaAmpProcessor::compBlock:  return makeCompPanel (processor);
                    case CoroaAmpProcessor::driveBlock: return makeDrivePanel (processor);
                    case CoroaAmpProcessor::modBlock:   return std::make_unique<ModPanel> (processor);
                    case CoroaAmpProcessor::delayBlock:  aspect = 960.0f / 820.0f; return std::make_unique<DelayPanel> (processor);
                    case CoroaAmpProcessor::reverbBlock: aspect = 960.0f / 820.0f; return std::make_unique<ReverbPanel> (processor);
                    case CoroaAmpProcessor::ampBlock:    aspect = 1040.0f / 580.0f;
                        return std::make_unique<AmpZoom> (processor, [this] { chooseFile (true); });
                    default: aspect = 891.0f / 700.0f;
                        return std::make_unique<CabZoom> (processor, [this] { chooseFile (false); });
                }
            };
            impl->live = std::make_unique<LiveView> (processor, std::move (actions));
            addChildComponent (*impl->live);
        }
        impl->live->setBounds (getLocalBounds());
        impl->live->refresh (pitch);
        impl->live->toFront (false);
        if (isShowing())
            impl->animator.fadeIn (impl->live.get(), 180);
        else
            impl->live->setVisible (true);
    }
    else if (impl->live != nullptr)
    {
        if (isShowing())
            impl->animator.fadeOut (impl->live.get(), 180);
        else
            impl->live->setVisible (false);
        if (processor.tuning.load())
            showView (View::tuner);
        else
            showView (view == View::tuner ? View::amp : view);
    }
}

// Faixa sobre o titulo da cadeia so enquanto aprende (e a confirmacao).
void CoroaAmpEditor::paintOverChildren (juce::Graphics& g)
{
    const auto target = processor.midiLearnTarget();
    juce::String message;
    if (target.isNotEmpty())
        message = "MIDI LEARN: pise no botao para \"" + midiName (target) + "\""
                + "  (botao direito cancela)";
    else if (processor.midiLearned.isNotEmpty() && juce::Time::getMillisecondCounter() - processor.midiStatusTime < 2500)
        message = "PRONTO: \"" + midiName (processor.midiLearned) + "\" ligado ao " + processor.midiStatus;
    if (message.isEmpty())
        return;
    const auto bar = chainArea.withHeight (24).reduced (16, 2);
    g.setColour (target.isNotEmpty() ? gold : panelMid);
    g.fillRoundedRectangle (bar.toFloat(), 5.0f);
    g.setColour (target.isNotEmpty() ? bgDark : cream);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (message, bar, juce::Justification::centred);
}

void CoroaAmpEditor::layoutChain()
{
    if (impl->dragTile >= 0) // durante o arraste quem posiciona e previewDrag
        return;
    const auto views = chainViews (processor.getOrder());
    for (size_t i = 1; i < 8; ++i)
    {
        auto& tile = impl->tiles[(size_t) views[i]];
        if (! tile.dragging && ! impl->animator.isAnimating (&tile))
            tile.setBounds (impl->slots[i - 1]);
    }
}

// Ordem se o bloco arrastado fosse solto onde esta. Amp e cab contam como um so.
CoroaAmpProcessor::Order CoroaAmpEditor::orderForDrag (int tile) const
{
    const int moved = blockOfView[tile];
    const auto order = processor.getOrder();
    const auto views = chainViews (order);
    const float width = (float) impl->slots[0].getWidth();
    float left = 1.0e6f, right = -1.0e6f;
    for (size_t i = 1; i < 8; ++i)
        if (blockOfView[views[i]] == moved)
        {
            // o par acompanha o bloco pego, na mesma distancia de antes
            const auto& t = impl->tiles[(size_t) tile];
            int home = 0, grabbed = 0;
            for (size_t j = 1; j < 8; ++j)
            {
                if (views[j] == views[i]) home = impl->slots[j - 1].getX();
                if (views[j] == tile)     grabbed = impl->slots[j - 1].getX();
            }
            left = juce::jmin (left, (float) (t.getX() + home - grabbed));
            right = juce::jmax (right, (float) (t.getX() + home - grabbed) + width);
        }

    std::vector<int> blocks;
    int position = 0;
    bool wasBefore = true; // o outro bloco estava antes do arrastado?
    for (int block : order)
    {
        if (block == moved)
        {
            wasBefore = false;
            continue;
        }
        float centre = 0.0f;
        int count = 0;
        for (size_t i = 1; i < 8; ++i)
            if (blockOfView[views[i]] == block)
            {
                centre += (float) impl->slots[i - 1].getCentreX();
                ++count;
            }
        centre /= (float) count;
        // troca quando o arrastado cobre pouco mais da metade do vizinho
        if (wasBefore ? left + 0.4f * width > centre : right - 0.4f * width > centre)
            ++position;
        blocks.push_back (block);
    }
    blocks.insert (blocks.begin() + position, moved);
    CoroaAmpProcessor::Order next {};
    std::copy (blocks.begin(), blocks.end(), next.begin());
    return next;
}

// Enquanto arrasta, os outros blocos ja abrem espaco.
void CoroaAmpEditor::previewDrag (int tile)
{
    { // o par do amp/cab tambem nao pode sair da tela
        const auto views = chainViews (processor.getOrder());
        int home = 0, lowest = 0, highest = 0;
        for (size_t i = 1; i < 8; ++i)
            if (views[i] == tile)
                home = impl->slots[i - 1].getX();
        for (size_t i = 1; i < 8; ++i)
            if (blockOfView[views[i]] == blockOfView[tile])
            {
                lowest = juce::jmin (lowest, impl->slots[i - 1].getX() - home);
                highest = juce::jmax (highest, impl->slots[i - 1].getX() - home);
            }
        auto& t = impl->tiles[(size_t) tile];
        t.setTopLeftPosition (juce::jlimit (-lowest, getWidth() - t.getWidth() - highest, t.getX()), t.getY());
    }

    const auto next = orderForDrag (tile);
    const bool changed = impl->dragTile < 0 || next != impl->dragOrder;
    impl->dragTile = tile;
    impl->dragOrder = next;

    const auto current = chainViews (processor.getOrder());
    const auto preview = chainViews (next);
    const auto& grabbed = impl->tiles[(size_t) tile];
    int grabbedSlot = 0;
    for (size_t i = 1; i < 8; ++i)
        if (current[i] == tile)
            grabbedSlot = impl->slots[i - 1].getX();

    for (size_t i = 1; i < 8; ++i)
    {
        if (current[i] != tile && blockOfView[current[i]] == blockOfView[tile]) // o par do amp/cab
        {
            auto& partner = impl->tiles[(size_t) current[i]];
            partner.setTopLeftPosition (grabbed.getX() + impl->slots[i - 1].getX() - grabbedSlot, grabbed.getY());
            partner.toFront (false);
        }
        const int view = preview[i];
        if (changed && blockOfView[view] != blockOfView[tile])
            impl->animator.animateComponent (&impl->tiles[(size_t) view], impl->slots[i - 1], 1.0f, 140, false, 1.0, 0.0);
    }
    if (changed)
        repaint (chainArea); // mostra o lugar onde vai cair
}

void CoroaAmpEditor::dropBlock (int tile)
{
    const auto next = orderForDrag (tile);
    impl->dragTile = -1;
    processor.setOrder (next);
    const auto views = chainViews (next);
    for (size_t i = 1; i < 8; ++i) // encaixa deslizando
        impl->animator.animateComponent (&impl->tiles[(size_t) views[i]], impl->slots[i - 1], 1.0f, 140, false, 1.0, 0.0);
    refresh();
    repaint (chainArea);
}

void CoroaAmpEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgDark);
    g.drawImage (impl->back, getLocalBounds().toFloat(), juce::RectanglePlacement::fillDestination);
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    for (auto r : { headerArea, ioArea })
        g.fillRect (r);
    g.setColour (goldDim.withAlpha (0.35f));
    for (auto r : { chainArea, ioArea, scenesArea })
        g.fillRect (r.withHeight (1));

    g.setColour (gold);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageWithin (impl->logo, headerArea.getX() + 18, headerArea.getY() + 3, 196, headerArea.getHeight() - 6,
                       juce::RectanglePlacement::centred);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("CADEIA DE SINAL", chainArea.withTrimmedLeft (22).withHeight (26), juce::Justification::centredLeft);

    // medidores
    auto meters = headerArea.withTrimmedLeft (juce::jmax (880, headerArea.getWidth() - 270)).reduced (14, 20);
    auto meter = [&g] (juce::Rectangle<int> r, const char* name, float level)
    {
        g.setColour (cream.withAlpha (0.8f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (name, r.removeFromLeft (30), juce::Justification::centredLeft);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        g.setColour (level > 0.9f ? juce::Colours::red : ledGreen);
        g.fillRoundedRectangle (r.toFloat().withWidth ((float) r.getWidth() * juce::jlimit (0.0f, 1.0f, level)), 3.0f);
    };
    meter (meters.removeFromTop (9), "IN", processor.inputLevel.load());
    meters.removeFromTop (5);
    meter (meters.removeFromTop (9), "OUT", processor.outputLevel.load());

    // ligacoes da cadeia: IN -> blocos -> OUT
    const int y = impl->slots[0].getY() + impl->tiles[1].box().getCentreY();
    g.setColour (goldDim);
    for (int i = 0; i <= 7; ++i)
    {
        const int from = i == 0 ? impl->slots[0].getX() - 26 : impl->slots[(size_t) i - 1].getRight();
        const int to = i == 7 ? impl->slots[6].getRight() + 26 : impl->slots[(size_t) i].getX();
        g.drawArrow ({ (float) from, (float) y, (float) to, (float) y }, 1.6f, 7.0f, 7.0f);
    }
    g.drawEllipse ((float) impl->slots[0].getX() - 46.0f, (float) y - 10.0f, 20.0f, 20.0f, 1.6f);
    g.drawEllipse ((float) impl->slots[6].getRight() + 26.0f, (float) y - 10.0f, 20.0f, 20.0f, 1.6f);
    if (impl->dragTile >= 0)
    {
        const auto views = chainViews (impl->dragOrder);
        for (size_t k = 1; k < 8; ++k)
            if (blockOfView[views[k]] == blockOfView[impl->dragTile])
            {
                const auto spot = impl->slots[k - 1].withTrimmedBottom (34).reduced (3).toFloat();
                g.setColour (gold.withAlpha (0.14f));
                g.fillRoundedRectangle (spot, 9.0f);
                g.setColour (gold);
                g.drawRoundedRectangle (spot, 9.0f, 2.0f);
            }
    }

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    if (view == View::amp)
    {
        const auto amp = fit (mainArea, 1040.0f, 484.0f);
        g.drawImage (impl->amp, amp);
        if (processor.apvts.getRawParameterValue ("ampOn")->load() < 0.5f) // apaga a luz piloto
        {
            const auto halo = onAmp (amp, 735.0f, 378.0f, 40.0f, 30.0f).toFloat(); // reflexo no metal
            const juce::Colour metal (0xffb59965);
            juce::ColourGradient fade (metal.withAlpha (0.9f), halo.getCentreX(), halo.getCentreY(),
                                       metal.withAlpha (0.0f), halo.getRight(), halo.getCentreY(), true);
            g.setGradientFill (fade);
            g.fillEllipse (halo);
            const auto lens = onAmp (amp, 755.0f - 15.0f, 368.0f - 15.0f, 30.0f, 30.0f).toFloat();
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a3a24), lens.getX() + lens.getWidth() * 0.35f,
                                                     lens.getY() + lens.getHeight() * 0.3f,
                                                     juce::Colour (0xff1d0e08), lens.getRight(), lens.getBottom(), true));
            g.fillEllipse (lens);
        }
    }
    else if (view == View::cab)
    {
        g.drawImage (impl->cabinet, fit (mainArea, (float) impl->cabinet.getWidth(), (float) impl->cabinet.getHeight()));
    }
    else if (view == View::tuner)
    {
        drawTuner (g, mainArea.withSizeKeepingCentre (520, juce::jmin (260, mainArea.getHeight() - 20)).toFloat(),
                   processor.tuning.load(), pitch);
    }
}
