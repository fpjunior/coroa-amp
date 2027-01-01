// App do Coroa Amp para Android: liga o processador ao audio e ao MIDI do tablet.
#include <juce_audio_utils/juce_audio_utils.h>
#include "AndroidShell.h"
#include "ArtData.h"

class CoroaAndroidApp final : public juce::JUCEApplication, private juce::Timer
{
public:
    const juce::String getApplicationName() override    { return "Coroa Amp"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        installPresets();
        processor = std::make_unique<CoroaAmpProcessor>();
        loadState();
        window = std::make_unique<Window> (*processor, devices);
        juce::Desktop::getInstance().setScreenSaverEnabled (false); // tela acesa no palco
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio, [this] (bool) { startAudio(); });
    }

    void shutdown() override
    {
        stopTimer();
        saveState();
        devices.removeAudioCallback (&player);
        devices.removeMidiInputDeviceCallback ({}, &player);
        player.setProcessor (nullptr);
        window.reset(); // a tela antes do processador
        processor.reset();
    }

    void suspended() override { saveState(); } // o Android pode encerrar o app a qualquer hora

    bool backButtonPressed() override
    {
        if (window != nullptr && ! window->shell().closeOverlay())
            saveState(); // voltar nao fecha o app no meio de um show
        return true;
    }

private:
    class Window final : public juce::DocumentWindow
    {
    public:
        Window (CoroaAmpProcessor& p, juce::AudioDeviceManager& d)
            : DocumentWindow ("Coroa Amp", juce::Colours::black, 0)
        {
            setUsingNativeTitleBar (false);
            setTitleBarHeight (0);
            setContentOwned (new AndroidShell (p, d), false);
            setFullScreen (true);
            setVisible (true);
            juce::Desktop::getInstance().setKioskModeComponent (this, false);
        }
        ~Window() override { juce::Desktop::getInstance().setKioskModeComponent (nullptr); }
        AndroidShell& shell() { return *static_cast<AndroidShell*> (getContentComponent()); }
    };

    static juce::File appFile (const char* name)
    {
        return CoroaAmpProcessor::presetFolder().getParentDirectory().getChildFile (name);
    }

    // Copia os presets do APK uma vez so: o que o usuario mudar ou apagar fica assim.
    static void installPresets()
    {
        const auto list = appFile ("presets_instalados.txt");
        auto installed = juce::StringArray::fromLines (list.loadFileAsString());
        const auto folder = CoroaAmpProcessor::presetFolder();
        folder.createDirectory();
        for (int i = 0; i < ArtData::namedResourceListSize; ++i)
        {
            const auto name = juce::String::fromUTF8 (ArtData::getNamedResourceOriginalFilename (ArtData::namedResourceList[i]));
            if (! name.endsWithIgnoreCase (".coroa") || installed.contains (name))
                continue;
            int size = 0;
            const auto* data = ArtData::getNamedResource (ArtData::namedResourceList[i], size);
            const auto file = folder.getChildFile (name);
            if (file.existsAsFile() || file.replaceWithData (data, (size_t) size))
                installed.add (name);
        }
        installed.removeEmptyStrings();
        list.replaceWithText (installed.joinIntoString ("\n"));
    }

    void startAudio()
    {
        const auto saved = juce::XmlDocument::parse (appFile ("audio3.xml"));
        devices.initialise (1, 2, saved.get(), true);
        if (saved == nullptr) // primeira vez: bloco pequeno, mas com folga para nao falhar
            if (auto* device = devices.getCurrentAudioDevice())
            {
                auto setup = devices.getAudioDeviceSetup();
                const auto sizes = device->getAvailableBufferSizes();
                for (int i = 1; i < sizes.size(); ++i) // pelo menos 2 blocos do aparelho
                    if (sizes[i] >= 256) { setup.bufferSize = sizes[i]; break; }
                devices.setAudioDeviceSetup (setup, true);
            }
        player.setProcessor (processor.get());
        devices.addAudioCallback (&player);
        devices.addMidiInputDeviceCallback ({}, &player);
        enableMidi();
        startTimer (3000);
    }

    // Controladores ligados depois do app aberto entram sozinhos.
    void enableMidi()
    {
        for (const auto& input : juce::MidiInput::getAvailableDevices())
            if (! devices.isMidiInputDeviceEnabled (input.identifier))
                devices.setMidiInputDeviceEnabled (input.identifier, true);
    }

    void timerCallback() override
    {
        enableMidi();
        if (++ticks % 5 == 0)
            saveState();
    }

    void loadState()
    {
        juce::MemoryBlock data;
        if (appFile ("estado.bin").loadFileAsData (data) && data.getSize() > 0)
            processor->setStateInformation (data.getData(), (int) data.getSize());
        // nos tablets o modo economico vem ligado; so o "0" gravado desliga
        processor->setEconomy (appFile ("modo_leve").loadFileAsString() != "0");
    }

    void saveState()
    {
        if (processor == nullptr)
            return;
        juce::MemoryBlock data;
        processor->getStateInformation (data);
        appFile ("estado.bin").getParentDirectory().createDirectory();
        appFile ("estado.bin").replaceWithData (data.getData(), data.getSize());
        appFile ("modo_leve").replaceWithText (processor->economy.load() ? "1" : "0");
        if (auto xml = devices.createStateXml())
            xml->writeTo (appFile ("audio3.xml"));
    }

    std::unique_ptr<CoroaAmpProcessor> processor;
    juce::AudioDeviceManager devices;
    juce::AudioProcessorPlayer player;
    std::unique_ptr<Window> window;
    int ticks = 0;
};

START_JUCE_APPLICATION (CoroaAndroidApp)
