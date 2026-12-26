#include "PluginEditor.h"

CoroaAmpEditor::CoroaAmpEditor (CoroaAmpProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& name)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        s.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff1a3527));
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xffd4af37).withAlpha (0.4f));
        s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffd4af37));
        addAndMakeVisible (s);
        l.setText (name, juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.9f));
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };

    setup (inputSlider,  inputLabel,  "INPUT");
    setup (driveSlider,  driveLabel,  "DRIVE");
    setup (bassSlider, bassLabel, "BASS");
    setup (midSlider, midLabel, "MID");
    setup (trebleSlider, trebleLabel, "TREBLE");
    setup (delaySlider, delayLabel, "DELAY");
    setup (reverbSlider, reverbLabel, "REVERB");
    setup (outputSlider, outputLabel, "OUTPUT");

    inputAtt  = std::make_unique<SliderAttachment> (processor.apvts, "inputGain",  inputSlider);
    driveAtt  = std::make_unique<SliderAttachment> (processor.apvts, "drive",      driveSlider);
    bassAtt = std::make_unique<SliderAttachment> (processor.apvts, "bass", bassSlider);
    midAtt = std::make_unique<SliderAttachment> (processor.apvts, "mid", midSlider);
    trebleAtt = std::make_unique<SliderAttachment> (processor.apvts, "treble", trebleSlider);
    delayAtt = std::make_unique<SliderAttachment> (processor.apvts, "delayMix", delaySlider);
    reverbAtt = std::make_unique<SliderAttachment> (processor.apvts, "reverbMix", reverbSlider);
    outputAtt = std::make_unique<SliderAttachment> (processor.apvts, "outputGain", outputSlider);

    setSize (920, 340);
    startTimerHz (24); // medidores de entrada/saida
}

void CoroaAmpEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff10241a)); // verde escuro, cara de passaporte/estrada
    g.setColour (juce::Colour (0xffd4af37)); // dourado
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("COROA AMP", getLocalBounds().removeFromTop (64),
                juce::Justification::centred, false);
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawText ("timbres do Junior Coroa para culto e palco",
                getLocalBounds().withTrimmedTop (52).removeFromTop (24),
                juce::Justification::centred, false);

    // Medidores IN/OUT: se o IN nao mexer, o sinal nao esta chegando ao plugin.
    auto meter = [&g] (juce::Rectangle<int> area, const char* name, float level)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (name, area.removeFromLeft (34), juce::Justification::centredRight, false);
        area.removeFromLeft (6);
        g.setColour (juce::Colour (0xff1a3527));
        g.fillRoundedRectangle (area.toFloat(), 3.0f);
        const float shown = juce::jlimit (0.0f, 1.0f, level);
        if (shown > 0.001f)
        {
            g.setColour (shown > 0.9f ? juce::Colours::red : juce::Colour (0xffd4af37));
            g.fillRoundedRectangle (area.withWidth (juce::jmax (3, (int) (area.getWidth() * shown))).toFloat(), 3.0f);
        }
    };
    auto meters = getLocalBounds().removeFromBottom (34).reduced (30, 0);
    meter (meters.removeFromTop (14), "IN", processor.inputLevel.load());
    meter (meters.removeFromTop (14).withTrimmedTop (2), "OUT", processor.outputLevel.load());
}

void CoroaAmpEditor::resized()
{
    auto area = getLocalBounds().withTrimmedTop (90).reduced (30, 10);
    const int w = area.getWidth() / 8;
    auto place = [&] (juce::Slider& s, juce::Label& l)
    {
        auto col = area.removeFromLeft (w);
        l.setBounds (col.removeFromBottom (24));
        s.setBounds (col);
    };
    place (inputSlider, inputLabel);
    place (driveSlider, driveLabel);
    place (bassSlider, bassLabel);
    place (midSlider, midLabel);
    place (trebleSlider, trebleLabel);
    place (delaySlider, delayLabel);
    place (reverbSlider, reverbLabel);
    place (outputSlider, outputLabel);
}
