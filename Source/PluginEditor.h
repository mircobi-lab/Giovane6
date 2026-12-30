#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

class Giovane6Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Giovane6Editor (Giovane6Processor&);
    ~Giovane6Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Fader
    {
        juce::Slider s { juce::Slider::LinearVertical, juce::Slider::TextBoxBelow };
        juce::String label;
        std::unique_ptr<APVTS::SliderAttachment> a;
    };
    struct Toggle
    {
        juce::TextButton b;
        std::unique_ptr<APVTS::ButtonAttachment> a;
    };
    struct Choice
    {
        juce::ComboBox c;
        juce::String label;
        std::unique_ptr<APVTS::ComboBoxAttachment> a;
    };
    struct Section { juce::String title; juce::Rectangle<int> area; std::vector<Fader*> faders; std::vector<juce::Component*> top; };

    void timerCallback() override;
    Fader& fader (const char* id, const char* label);
    Toggle& toggle (const char* id, const char* text, const char* led = "ff3ee05c");
    Choice& choice (const char* id, const char* label);
    void refreshPresets();

    Giovane6Processor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;
    juce::OwnedArray<Fader> faders;
    juce::OwnedArray<Toggle> toggles;
    juce::OwnedArray<Choice> choices;
    std::vector<Section> sections;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<APVTS::SliderAttachment> knobA;
    juce::StringArray knobLabels;
    Choice* octaveChoice = nullptr; Choice* voicesChoice = nullptr;

    std::vector<Choice*> p8Choices; juce::Component* p8Toggle = nullptr; int p8From = 0; juce::Rectangle<int> p8Area;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, loadButton { "CARICA" }, saveButton { "SALVA" }, panicButton { "PANIC" };
    juce::TextButton chorusI { "I" }, chorusII { "II" }, lfoTrig { "TRIGGER" };
    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> header, controlsArea, ledArea;
    int panicFlash = 0, lastMask = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Giovane6Editor)
};
