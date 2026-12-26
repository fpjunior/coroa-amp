#include "PluginEditor.h"

namespace
{
const juce::Colour bgDark    { 0xff0c1d14 };
const juce::Colour panelDark { 0xff12291c };
const juce::Colour panelMid  { 0xff1a3527 };
const juce::Colour gold      { 0xffd4af37 };
const juce::Colour goldDim   { 0xff9a7f2e };
const juce::Colour cream     { 0xfff2ead2 };
const juce::Colour leather   { 0xff3d2b1a };
const juce::Colour ledGreen  { 0xff57e389 };

// Knob estilo amp: corpo escuro, anel dourado de valor, ponteiro creme.
struct CoroaLookAndFeel final : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override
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

        // corpo do knob com gradiente e borda dourada fina
        auto knob = juce::Rectangle<float> (radius * 1.55f, radius * 1.55f).withCentre (centre);
        juce::ColourGradient grad (juce::Colour (0xff2c2c2c), knob.getTopLeft(),
                                   juce::Colour (0xff0a0a0a), knob.getBottomRight(), false);
        g.setGradientFill (grad);
        g.fillEllipse (knob);
        g.setColour (goldDim.withAlpha (0.8f));
        g.drawEllipse (knob, 1.2f);

        // ponteiro
        juce::Path pointer;
        const float inner = radius * 0.28f, outer = radius * 0.68f;
        pointer.startNewSubPath (centre.x + inner * std::sin (angle), centre.y - inner * std::cos (angle));
        pointer.lineTo (centre.x + outer * std::sin (angle), centre.y - outer * std::cos (angle));
        g.setColour (cream);
        g.strokePath (pointer, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

// Bloco da cadeia de sinal: pedal/amp em miniatura, clicavel p/ ligar/desligar.
struct ChainBlock final : juce::Component
{
    juce::String name;
    juce::Colour body;
    bool toggleable = false;
    bool on = true;
    std::function<void()> onClick;

    void mouseDown (const juce::MouseEvent&) override
    {
        if (toggleable && onClick != nullptr)
            onClick();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (3.0f);
        const float alpha = on ? 1.0f : 0.38f;

        // sombra + corpo do pedal
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (area.translated (0.0f, 3.0f), 8.0f);
        juce::ColourGradient grad (body.brighter (0.25f).withAlpha (alpha), area.getTopLeft(),
                                   body.darker (0.35f).withAlpha (alpha), area.getBottomRight(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (area, 8.0f);
        g.setColour ((on ? gold : goldDim).withAlpha (alpha));
        g.drawRoundedRectangle (area, 8.0f, 1.4f);

        // LED
        auto led = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ area.getCentreX(), area.getY() + 13.0f });
        g.setColour (on ? ledGreen : juce::Colour (0xff33513f));
        g.fillEllipse (led);
        if (on)
        {
            g.setColour (ledGreen.withAlpha (0.25f));
            g.fillEllipse (led.expanded (4.0f));
        }

        // mini-knobs decorativos
        for (int i = 0; i < 3; ++i)
        {
            auto k = juce::Rectangle<float> (13.0f, 13.0f)
                         .withCentre ({ area.getCentreX() + (float) (i - 1) * 22.0f, area.getCentreY() - 2.0f });
            g.setColour (juce::Colour (0xff111111).withAlpha (alpha));
            g.fillEllipse (k);
            g.setColour (cream.withAlpha (0.75f * alpha));
            g.drawEllipse (k, 1.0f);
        }

        // footswitch
        auto sw = juce::Rectangle<float> (15.0f, 15.0f)
                      .withCentre ({ area.getCentreX(), area.getBottom() - 30.0f });
        g.setColour (juce::Colour (0xffc9c9c9).withAlpha (alpha));
        g.fillEllipse (sw);
        g.setColour (juce::Colour (0xff666666).withAlpha (alpha));
        g.drawEllipse (sw, 1.2f);

        g.setColour (cream.withAlpha (alpha));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (name, getLocalBounds().removeFromBottom (19).withTrimmedBottom (2), juce::Justification::centred, false);
    }
};

struct SceneButton final : juce::Component
{
    juce::String letter, name;
    bool active = false;
    std::function<void()> onClick;

    void mouseDown (const juce::MouseEvent&) override
    {
        if (onClick != nullptr)
            onClick();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (3.0f);
        g.setColour (active ? panelMid : panelDark);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (active ? gold : goldDim.withAlpha (0.45f));
        g.drawRoundedRectangle (area, 10.0f, active ? 2.2f : 1.1f);

        auto circle = juce::Rectangle<float> (34.0f, 34.0f)
                          .withCentre ({ area.getCentreX(), area.getY() + 30.0f });
        g.setColour (active ? gold : juce::Colours::transparentBlack);
        if (active) g.fillEllipse (circle);
        g.setColour (active ? bgDark : gold);
        g.drawEllipse (circle, 1.6f);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (letter, circle, juce::Justification::centred, false);

        g.setColour (active ? cream : cream.withAlpha (0.75f));
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (name, getLocalBounds().withTrimmedTop ((int) area.getHeight() - 30),
                    juce::Justification::centred, false);
    }
};
} // namespace

struct CoroaAmpEditor::Impl
{
    CoroaLookAndFeel lnf;
    juce::Slider input, gain, bass, mid, treble, presence, master, delay, reverb, gate, time;
    juce::Label inputL, gainL, bassL, midL, trebleL, presenceL, masterL, delayL, reverbL, gateL, timeL;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> inputA, gainA, bassA, midA, trebleA, presenceA, masterA, delayA, reverbA, gateA, timeA;
    juce::TextButton loadNam { "Carregar captura (.nam)" }, loadIr { "Carregar caixa (IR)" };
    juce::TextButton clearNam { "X" }, clearIr { "X" };
    juce::Label namName, irName;
    std::unique_ptr<juce::FileChooser> chooser;
    ChainBlock inBlock, driveBlock, ampBlock, cabBlock, delayBlock, reverbBlock, outBlock;
    SceneButton sceneButtons[5];
};

CoroaAmpEditor::CoroaAmpEditor (CoroaAmpProcessor& p)
    : AudioProcessorEditor (&p), processor (p), impl (std::make_unique<Impl>())
{
    setLookAndFeel (&impl->lnf);

    auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const char* name, const char* paramId)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.setNumDecimalPlacesToDisplay (1);
        addAndMakeVisible (s);
        l.setText (name, juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, cream.withAlpha (0.92f));
        l.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
        return std::make_unique<Impl::Att> (processor.apvts, paramId, s);
    };

    impl->inputA    = setupKnob (impl->input,    impl->inputL,    "INPUT",    "inputGain");
    impl->gainA     = setupKnob (impl->gain,     impl->gainL,     "GAIN",     "drive");
    impl->bassA     = setupKnob (impl->bass,     impl->bassL,     "BASS",     "bass");
    impl->midA      = setupKnob (impl->mid,      impl->midL,      "MID",      "mid");
    impl->trebleA   = setupKnob (impl->treble,   impl->trebleL,   "TREBLE",   "treble");
    impl->presenceA = setupKnob (impl->presence, impl->presenceL, "PRESENCE", "presence");
    impl->masterA   = setupKnob (impl->master,   impl->masterL,   "MASTER",   "outputGain");
    impl->delayA    = setupKnob (impl->delay,    impl->delayL,    "DELAY",    "delayMix");
    impl->reverbA   = setupKnob (impl->reverb,   impl->reverbL,   "REVERB",   "reverbMix");

    impl->gateA     = setupKnob (impl->gate,     impl->gateL,     "GATE",     "gate");
    impl->timeA     = setupKnob (impl->time,     impl->timeL,     "TEMPO ms", "delayTime");

    for (auto* b : { &impl->loadNam, &impl->loadIr, &impl->clearNam, &impl->clearIr })
    {
        b->setColour (juce::TextButton::buttonColourId, bgDark);
        b->setColour (juce::TextButton::textColourOffId, cream);
        addAndMakeVisible (*b);
    }
    for (auto* l : { &impl->namName, &impl->irName })
    {
        l->setColour (juce::Label::textColourId, cream);
        l->setColour (juce::Label::backgroundColourId, bgDark.withAlpha (0.88f));
        l->setJustificationType (juce::Justification::centred);
        l->setFont (juce::FontOptions (12.0f));
        addAndMakeVisible (*l);
    }
    impl->loadNam.onClick  = [this] { chooseFile (true); };
    impl->loadIr.onClick   = [this] { chooseFile (false); };
    impl->clearNam.onClick = [this] { processor.clearCapture(); refreshFileLabels(); };
    impl->clearIr.onClick  = [this] { processor.clearCabIR(); refreshFileLabels(); };

    auto setupBlock = [this] (ChainBlock& b, const char* name, juce::Colour body,
                              bool toggleable, const char* paramId)
    {
        b.name = name;
        b.body = body;
        b.toggleable = toggleable;
        if (toggleable)
            b.onClick = [this, paramId] { toggleBoolParam (paramId); repaint(); };
        addAndMakeVisible (b);
    };
    setupBlock (impl->inBlock,     "IN",     juce::Colour (0xff274435), false, nullptr);
    setupBlock (impl->driveBlock,  "DRIVE",  juce::Colour (0xff6e4a1f), true,  "driveOn");
    setupBlock (impl->ampBlock,    "AMP/EQ", juce::Colour (0xff1f4d33), false, nullptr);
    setupBlock (impl->cabBlock,    "CAB",    juce::Colour (0xff4a3a28), true,  "cabOn");
    setupBlock (impl->delayBlock,  "DELAY",  juce::Colour (0xff274b63), true,  "delayOn");
    setupBlock (impl->reverbBlock, "REVERB", juce::Colour (0xff3d2b57), true,  "reverbOn");
    setupBlock (impl->outBlock,    "OUT",    juce::Colour (0xff274435), false, nullptr);

    for (int i = 0; i < 5; ++i)
    {
        impl->sceneButtons[i].letter = scenes[i].letter;
        impl->sceneButtons[i].name = scenes[i].name;
        impl->sceneButtons[i].onClick = [this, i] { applyScene (i); };
        addAndMakeVisible (impl->sceneButtons[i]);
    }

    setResizable (true, true);
    setResizeLimits (940, 600, 1600, 1000);
    setSize (1180, 720);
    refreshFileLabels();
    startTimerHz (24); // medidores IN/OUT + LEDs da cadeia
}

CoroaAmpEditor::~CoroaAmpEditor()
{
    setLookAndFeel (nullptr);
}

void CoroaAmpEditor::setParam (const char* id, float value)
{
    if (auto* param = processor.apvts.getParameter (id))
        param->setValueNotifyingHost (param->convertTo0to1 (value));
}

bool CoroaAmpEditor::getBoolParam (const char* id) const
{
    return processor.apvts.getRawParameterValue (id)->load() > 0.5f;
}

void CoroaAmpEditor::toggleBoolParam (const char* id)
{
    setParam (id, getBoolParam (id) ? 0.0f : 1.0f);
}

void CoroaAmpEditor::chooseFile (bool capture)
{
    auto current = capture ? processor.getCaptureFile() : processor.getCabIRFile();
    impl->chooser = std::make_unique<juce::FileChooser> (
        capture ? "Escolha a captura NAM" : "Escolha o IR da caixa",
        current, capture ? "*.nam" : "*.wav;*.aif;*.aiff");

    impl->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<CoroaAmpEditor> (this), capture] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe == nullptr || file == juce::File())
                return;
            const auto result = capture ? safe->processor.loadCapture (file) : safe->processor.loadCabIR (file);
            if (result.failed())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                        "Coroa Amp", result.getErrorMessage());
            safe->refreshFileLabels();
        });
}

void CoroaAmpEditor::refreshFileLabels()
{
    auto describe = [] (const juce::File& f, const char* fallback)
    {
        if (f == juce::File()) return juce::String (fallback);
        if (! f.existsAsFile()) return "NAO ENCONTRADO: " + f.getFileName();
        return f.getFileNameWithoutExtension();
    };
    auto name = describe (processor.getCaptureFile(), "Amp embutido");
    const double rate = processor.getCaptureSampleRate();
    if (rate > 0.0 && processor.getSampleRate() > 0.0 && std::abs (rate - processor.getSampleRate()) > 1.0)
        name = "AJUSTE O AUDIO PARA " + juce::String (juce::roundToInt (rate)) + " Hz - " + name;
    impl->namName.setText (name, juce::dontSendNotification);
    impl->irName.setText (describe (processor.getCabIRFile(), "Caixa embutida"), juce::dontSendNotification);
}

void CoroaAmpEditor::applyScene (int index)
{
    const auto& s = scenes[index];
    currentScene = index;
    setParam ("inputGain", s.input);
    setParam ("drive", s.drive);
    setParam ("bass", s.bass);
    setParam ("mid", s.mid);
    setParam ("treble", s.treble);
    setParam ("presence", s.presence);
    setParam ("delayMix", s.delay);
    setParam ("reverbMix", s.reverb);
    setParam ("outputGain", s.output);
    setParam ("driveOn", 1.0f);
    setParam ("delayOn", 1.0f);
    setParam ("reverbOn", 1.0f);
    setParam ("cabOn", 1.0f);
    repaint();
}

void CoroaAmpEditor::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (64);
    chainArea  = area.removeFromTop (132);
    scenesArea = area.removeFromBottom (104);
    ampArea    = area;

    // INPUT pequeno no topo, a direita dos medidores
    auto headerRight = headerArea.withTrimmedLeft (headerArea.getWidth() - 92).reduced (6, 2);
    impl->inputL.setBounds (headerRight.removeFromBottom (16));
    impl->input.setBounds (headerRight);

    // cadeia: 6 blocos com setas entre eles (setas desenhadas no paint)
    auto chain = chainArea.reduced (28, 26);
    const int blockW = juce::jmin (132, (chain.getWidth() - 6 * 34) / 7);
    const int totalW = blockW * 7 + 6 * 34;
    chain = chain.withSizeKeepingCentre (totalW, chain.getHeight());
    ChainBlock* blocks[7] = { &impl->inBlock, &impl->driveBlock, &impl->ampBlock, &impl->cabBlock,
                              &impl->delayBlock, &impl->reverbBlock, &impl->outBlock };
    for (auto* b : blocks)
    {
        b->setBounds (chain.removeFromLeft (blockW));
        chain.removeFromLeft (34);
    }

    // knobs do painel do amp: GAIN BASS MID TREBLE PRESENCE MASTER
    auto amp = ampArea.reduced (24, 14);
    const int ampW = juce::jmin (amp.getWidth() - 220, 780);
    auto ampBox = amp.withSizeKeepingCentre (ampW, juce::jmin (amp.getHeight(), 372));
    auto panel = ampBox.withHeight (104).reduced (26, 8);
    juce::Slider* knobs[6] = { &impl->gain, &impl->bass, &impl->mid,
                               &impl->treble, &impl->presence, &impl->master };
    juce::Label* labels[6] = { &impl->gainL, &impl->bassL, &impl->midL,
                               &impl->trebleL, &impl->presenceL, &impl->masterL };
    const int kw = panel.getWidth() / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto col = panel.removeFromLeft (kw);
        labels[i]->setBounds (col.removeFromTop (16));
        knobs[i]->setBounds (col.withSizeKeepingCentre (juce::jmin (col.getWidth(), 76), 70));
    }

    // DELAY/REVERB: knobs pequenos nas laterais do amp
    auto sideL = ampArea.withWidth (104).withSizeKeepingCentre (104, 220);
    auto gateArea = sideL.removeFromTop (110);
    impl->gateL.setBounds (gateArea.removeFromTop (16));
    impl->gate.setBounds (gateArea.withSizeKeepingCentre (76, 76));
    impl->delayL.setBounds (sideL.removeFromTop (16));
    impl->delay.setBounds (sideL.withSizeKeepingCentre (76, 76));
    auto sideR = ampArea.withTrimmedLeft (ampArea.getWidth() - 104).withSizeKeepingCentre (104, 220);
    auto timeArea = sideR.removeFromTop (110);
    impl->timeL.setBounds (timeArea.removeFromTop (16));
    impl->time.setBounds (timeArea.withSizeKeepingCentre (76, 76));
    impl->reverbL.setBounds (sideR.removeFromTop (16));
    impl->reverb.setBounds (sideR.withSizeKeepingCentre (76, 76));

    // arquivos de captura e IR, sobre a grade do falante
    auto grille = ampBox.withTrimmedTop (118).reduced (18, 14);
    auto files = grille.withTrimmedTop (44).withSizeKeepingCentre (juce::jmin (440, grille.getWidth() - 20), 68)
                     .withBottomY (grille.getBottom() - 10);
    auto row = [&files] (juce::TextButton& load, juce::Label& label, juce::TextButton& clear)
    {
        auto r = files.removeFromTop (30);
        load.setBounds (r.removeFromLeft (170));
        clear.setBounds (r.removeFromRight (30));
        label.setBounds (r.reduced (6, 0));
        files.removeFromTop (6);
    };
    row (impl->loadNam, impl->namName, impl->clearNam);
    row (impl->loadIr, impl->irName, impl->clearIr);

    // cenas A-E
    auto scenesRow = scenesArea.reduced (28, 12);
    const int sw = juce::jmin (170, scenesRow.getWidth() / 5);
    scenesRow = scenesRow.withSizeKeepingCentre (sw * 5, scenesRow.getHeight());
    for (auto& b : impl->sceneButtons)
        b.setBounds (scenesRow.removeFromLeft (sw));
}

void CoroaAmpEditor::paint (juce::Graphics& g)
{
    // sincroniza LEDs/destaques com os parametros
    impl->driveBlock.on  = getBoolParam ("driveOn");
    impl->cabBlock.on    = getBoolParam ("cabOn");
    impl->delayBlock.on  = getBoolParam ("delayOn");
    impl->reverbBlock.on = getBoolParam ("reverbOn");
    for (int i = 0; i < 5; ++i)
        impl->sceneButtons[i].active = (i == currentScene);

    g.fillAll (bgDark);

    // ---------- topo ----------
    g.setColour (panelDark);
    g.fillRect (headerArea);
    g.setColour (goldDim.withAlpha (0.6f));
    g.fillRect (headerArea.withTop (headerArea.getBottom() - 1));

    g.setColour (gold);
    g.setFont (juce::FontOptions (27.0f, juce::Font::bold));
    g.drawText ("COROA AMP", headerArea.withWidth (250).reduced (22, 0),
                juce::Justification::centredLeft, false);
    g.setColour (cream.withAlpha (0.65f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("timbres do Junior Coroa - culto e estrada",
                headerArea.withWidth (330).withTrimmedTop (38).reduced (22, 0),
                juce::Justification::centredLeft, false);

    // cena atual no centro
    auto presetBox = juce::Rectangle<int> (300, 40).withCentre (headerArea.getCentre());
    g.setColour (bgDark);
    g.fillRoundedRectangle (presetBox.toFloat(), 8.0f);
    g.setColour (goldDim);
    g.drawRoundedRectangle (presetBox.toFloat(), 8.0f, 1.2f);
    g.setColour (cream);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText (juce::String ("CENA ") + scenes[currentScene].letter + "  -  " + scenes[currentScene].name,
                presetBox, juce::Justification::centred, false);

    // medidores IN/OUT compactos
    auto meter = [&g] (juce::Rectangle<int> area, const char* name, float level)
    {
        g.setColour (cream.withAlpha (0.8f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (name, area.removeFromLeft (30), juce::Justification::centredRight, false);
        area.removeFromLeft (5);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (area.toFloat(), 3.0f);
        const float shown = juce::jlimit (0.0f, 1.0f, level);
        if (shown > 0.001f)
        {
            g.setColour (shown > 0.9f ? juce::Colours::red : ledGreen);
            g.fillRoundedRectangle (area.withWidth (juce::jmax (3, (int) (area.getWidth() * shown))).toFloat(), 3.0f);
        }
    };
    auto meters = headerArea.withTrimmedLeft (headerArea.getWidth() - 330).withWidth (225)
                      .withSizeKeepingCentre (225, 34);
    meter (meters.removeFromTop (15), "IN", processor.inputLevel.load());
    meter (meters.removeFromTop (15).withTrimmedTop (3), "OUT", processor.outputLevel.load());

    // ---------- cadeia de sinal ----------
    g.setColour (gold);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("CADEIA DE SINAL  (clique num pedal para ligar/desligar)",
                chainArea.reduced (28, 4).withHeight (20), juce::Justification::centredLeft, false);

    ChainBlock* blocks[7] = { &impl->inBlock, &impl->driveBlock, &impl->ampBlock, &impl->cabBlock,
                              &impl->delayBlock, &impl->reverbBlock, &impl->outBlock };
    g.setColour (goldDim);
    for (int i = 0; i < 6; ++i)
    {
        const auto a = blocks[i]->getBounds();
        const auto b = blocks[i + 1]->getBounds();
        const int y = a.getCentreY();
        juce::Path arrow;
        arrow.startNewSubPath ((float) a.getRight() + 4.0f, (float) y);
        arrow.lineTo ((float) b.getX() - 10.0f, (float) y);
        arrow.lineTo ((float) b.getX() - 18.0f, (float) y - 5.0f);
        arrow.startNewSubPath ((float) b.getX() - 10.0f, (float) y);
        arrow.lineTo ((float) b.getX() - 18.0f, (float) y + 5.0f);
        g.strokePath (arrow, juce::PathStrokeType (2.0f));
    }

    // ---------- amplificador ----------
    auto amp = ampArea.reduced (24, 14);
    const int ampW = juce::jmin (amp.getWidth() - 220, 780);
    auto ampBox = amp.withSizeKeepingCentre (ampW, juce::jmin (amp.getHeight(), 372)).toFloat();

    // caixa de madeira/couro com cantos e filete dourado
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (ampBox.translated (0.0f, 6.0f), 14.0f);
    juce::ColourGradient cabGrad (leather.brighter (0.35f), ampBox.getTopLeft(),
                                  leather.darker (0.4f), ampBox.getBottomRight(), false);
    g.setGradientFill (cabGrad);
    g.fillRoundedRectangle (ampBox, 14.0f);
    g.setColour (goldDim);
    g.drawRoundedRectangle (ampBox.reduced (5.0f), 11.0f, 1.6f);

    // alca no topo
    auto handle = juce::Rectangle<float> (150.0f, 16.0f)
                      .withCentre ({ ampBox.getCentreX(), ampBox.getY() + 2.0f });
    g.setColour (juce::Colour (0xff241708));
    g.fillRoundedRectangle (handle, 8.0f);
    g.setColour (goldDim.withAlpha (0.7f));
    g.drawRoundedRectangle (handle, 8.0f, 1.2f);

    // painel dos knobs
    auto panel = ampBox.withHeight (104.0f).reduced (14.0f, 10.0f);
    g.setColour (juce::Colour (0xff101010));
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (goldDim.withAlpha (0.55f));
    g.drawRoundedRectangle (panel, 8.0f, 1.0f);

    // grade do falante: tecido verde com padrao proprio (losangos dourados)
    auto grille = ampBox.withTrimmedTop (118.0f).reduced (18.0f, 14.0f);
    g.setColour (juce::Colour (0xff17301f));
    g.fillRoundedRectangle (grille, 8.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (grille, 8.0f);
        g.reduceClipRegion (clip);
        const float step = 26.0f;
        g.setColour (gold.withAlpha (0.16f));
        for (float x = grille.getX() - grille.getHeight(); x < grille.getRight(); x += step)
        {
            g.drawLine (x, grille.getBottom(), x + grille.getHeight(), grille.getY(), 1.4f);
            g.drawLine (x, grille.getY(), x + grille.getHeight(), grille.getBottom(), 1.4f);
        }
        // falante atras do tecido
        auto speaker = juce::Rectangle<float> (grille.getHeight() * 0.92f, grille.getHeight() * 0.92f)
                           .withCentre (grille.getCentre());
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (speaker);
        g.drawEllipse (speaker.reduced (speaker.getWidth() * 0.18f), 2.0f);
        g.fillEllipse (speaker.withSizeKeepingCentre (speaker.getWidth() * 0.22f, speaker.getHeight() * 0.22f));
    }
    g.setColour (goldDim.withAlpha (0.7f));
    g.drawRoundedRectangle (grille, 8.0f, 1.2f);

    // placa da marca na grade
    auto plate = juce::Rectangle<float> (170.0f, 26.0f)
                     .withCentre ({ grille.getCentreX(), grille.getY() + 24.0f });
    g.setColour (bgDark.withAlpha (0.88f));
    g.fillRoundedRectangle (plate, 13.0f);
    g.setColour (gold);
    g.drawRoundedRectangle (plate, 13.0f, 1.2f);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("COROA AMP", plate, juce::Justification::centred, false);

    // ---------- cenas ----------
    g.setColour (goldDim.withAlpha (0.6f));
    g.fillRect (scenesArea.withHeight (1));
    g.setColour (gold);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("CENAS", scenesArea.reduced (28, 2).withHeight (18),
                juce::Justification::centredLeft, false);
}
