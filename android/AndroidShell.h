// Tela do app no tablet: barra com audio/MIDI e, abaixo, a interface do plugin
// ajustada ao tamanho da tela.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginEditor.h"
#include "PluginProcessor.h"

class AndroidShell final : public juce::Component, private juce::Timer
{
public:
    static constexpr int barHeight = 48;

    AndroidShell (CoroaAmpProcessor& p, juce::AudioDeviceManager& d)
        : processor (p), devices (d), editor (p.createEditor())
    {
        jassert (editor != nullptr);
        editor->setResizable (false, false); // sem a alca de redimensionar no tablet
        addAndMakeVisible (*editor);
        for (auto* b : { &sound, &audio, &bluetooth, &mapping, &economy, &clean, &close })
        {
            b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1c2b20));
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff8a6d28));
            addAndMakeVisible (*b);
        }
        close.setVisible (false);
        sound.onClick = [this] { setSound (! soundOn); };
        audio.onClick = [this] { showAudioSettings(); };
        close.onClick = [this] { closeAudioSettings(); };
        bluetooth.onClick = [] { pairBluetoothMidi(); };
        mapping.setClickingTogglesState (true);
        mapping.onClick = [this] { catcher.setVisible (mapping.getToggleState()); };
        economy.setClickingTogglesState (true);
        economy.setToggleState (processor.economy.load(), juce::dontSendNotification);
        economy.onClick = [this] { processor.setEconomy (economy.getToggleState()); };
        catcher.onTap = [this] (juce::Point<int> point)
        {
            mapping.setToggleState (false, juce::dontSendNotification);
            catcher.setVisible (false);
            if (auto* e = dynamic_cast<CoroaAmpEditor*> (editor.get()))
                e->openMidiMenuAt (e->getLocalPoint (&catcher, point));
        };
        clean.setClickingTogglesState (true);
        clean.onClick = [this] { processor.cleanTest = clean.getToggleState(); };
        addChildComponent (catcher);
        setSound (false); // comeca mudo: microfone + alto-falante do tablet = microfonia
        startTimer (500);
    }

    ~AndroidShell() override { editor.reset(); }

    // false = o usuario ainda nao ligou o som
    bool isSoundOn() const { return soundOn; }

    // Fecha a tela de audio, se aberta (botao voltar).
    bool closeOverlay()
    {
        if (selector == nullptr)
            return false;
        closeAudioSettings();
        return true;
    }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b120d)); }

    void resized() override
    {
        // Tamanho logico: 800 de altura para o plugin, largura conforme a tela.
        const auto area = getLocalBounds();
        if (area.isEmpty())
            return;
        const float aspect = (float) area.getWidth() / (float) area.getHeight();
        const int width = juce::jlimit (1040, 1600, juce::roundToInt (aspect * (800 + barHeight)));
        const float scale = juce::jmin ((float) area.getWidth() / (float) width,
                                        (float) area.getHeight() / (float) (800 + barHeight));
        const auto transform = juce::AffineTransform::scale (scale)
                                   .translated (((float) area.getWidth() - scale * (float) width) * 0.5f,
                                                ((float) area.getHeight() - scale * (float) (800 + barHeight)) * 0.5f);

        juce::Component* const bar[] = { &sound, &audio, &bluetooth, &mapping, &economy, &clean };
        const int w = (width - 16) / 6;
        for (int i = 0; i < 6; ++i)
        {
            bar[i]->setBounds (8 + i * w, 6, w - 8, barHeight - 10);
            bar[i]->setTransform (transform);
        }
        editor->setBounds (0, barHeight, width, 800);
        editor->setTransform (transform);
        catcher.setBounds (0, barHeight, width, 800);
        catcher.setTransform (transform);
        if (selector != nullptr)
        {
            close.setBounds (width - 168, barHeight + 8, 160, 44);
            close.setTransform (transform);
            selector->setBounds (width / 2 - 330, barHeight + 60, 660, 720);
            selector->setTransform (transform);
        }
    }

private:
    // Camada transparente: o proximo toque escolhe o controle a mapear.
    struct Catcher final : juce::Component
    {
        std::function<void (juce::Point<int>)> onTap;
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.18f));
            g.setColour (juce::Colour (0xfff2d27a));
            g.drawRect (getLocalBounds(), 4);
            g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
            g.drawText ("Toque no controle que quer ligar ao MIDI", getLocalBounds().removeFromTop (40),
                        juce::Justification::centred, false);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (onTap) onTap (e.getPosition()); }
    };

    void setSound (bool on)
    {
        soundOn = on;
        processor.outputEnabled = on;
        sound.setButtonText (on ? "SOM LIGADO" : "LIGAR SOM (use fone)");
        sound.setToggleState (on, juce::dontSendNotification);
    }

    void showAudioSettings()
    {
        if (selector != nullptr)
            return closeAudioSettings();
        selector = std::make_unique<juce::AudioDeviceSelectorComponent> (devices, 1, 2, 1, 2, true, false, true, false);
        selector->setOpaque (false);
        backdrop.setInterceptsMouseClicks (true, false);
        addAndMakeVisible (backdrop);
        addAndMakeVisible (*selector);
        close.setVisible (true);
        close.toFront (false);
        backdrop.setBounds (getLocalBounds().withTrimmedTop (juce::roundToInt (getHeight() * barHeight / 848.0f)));
        resized();
    }

    void closeAudioSettings()
    {
        selector.reset();
        close.setVisible (false);
        removeChildComponent (&backdrop);
    }

    static void pairBluetoothMidi()
    {
        juce::RuntimePermissions::request (juce::RuntimePermissions::bluetoothMidi, [] (bool granted)
        {
            if (granted && juce::BluetoothMidiDevicePairingDialogue::isAvailable())
                juce::BluetoothMidiDevicePairingDialogue::open();
        });
    }

    void timerCallback() override
    {
        economy.setToggleState (processor.economy.load(), juce::dontSendNotification);
        showLatency();
    }

    // Atraso informado pelo Android (entrada + saida), uso do processador pelo
    // som e falhas nos ultimos 5 segundos.
    void showLatency()
    {
        juce::String text = "AUDIO";
        if (auto* device = devices.getCurrentAudioDevice())
        {
            const double rate = device->getCurrentSampleRate();
            if (rate > 0)
            {
                int samples = device->getInputLatencyInSamples() + device->getOutputLatencyInSamples();
                if (samples <= 0)
                    samples = 2 * device->getCurrentBufferSizeSamples();
                // a medida do Android oscila: mostra a media
                const double ms = samples * 1000.0 / rate;
                latencyMs = latencyMs > 0 ? latencyMs + 0.15 * (ms - latencyMs) : ms;
                text << "  " << juce::roundToInt (latencyMs) << " ms";
            }
            text << "  bloco " << device->getCurrentBufferSizeSamples() << "  CPU " << juce::roundToInt (devices.getCpuUsage() * 100.0) << "%";
            const int total = juce::jmax (0, device->getXRunCount());
            xruns.add (total);
            if (xruns.size() > 11) // o relogio bate duas vezes por segundo
                xruns.remove (0);
            if (const int recent = total - xruns.getFirst(); recent > 0)
                text << "  falhas " << recent;
        }
        audio.setButtonText (text);
    }

    struct Backdrop final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xf20b120d)); }
    };

    CoroaAmpProcessor& processor;
    juce::AudioDeviceManager& devices;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::TextButton sound, audio { "AUDIO" }, bluetooth { "MIDI BLUETOOTH" }, mapping { "MAPEAR MIDI" },
        economy { "MODO ECONOMICO" }, clean { "TESTE LIMPO" }, close { "FECHAR" };
    Catcher catcher;
    Backdrop backdrop;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
    bool soundOn = false;
    juce::Array<int> xruns;
    double latencyMs = 0;
};
