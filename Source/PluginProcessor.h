// MBStudio91 Giovane6 - polifonico analogico a sei voci.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Synth.h"

namespace giovane6
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
struct Preset { juce::String name; std::function<void (juce::AudioProcessorValueTreeState&)> apply; };
std::vector<Preset> factoryPresets();
juce::File presetFolder();
}

class Giovane6Processor : public juce::AudioProcessor
{
public:
    Giovane6Processor();
    ~Giovane6Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Giovane6"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    void requestPanic() { panicRequested = true; }
    std::atomic<bool> lfoTriggerHeld { false };

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboardState;
    juce::String currentName { "INIT" };
    std::atomic<float> lfoShown { 0.f };
    std::atomic<int> voiceMask { 0 };

private:
    giovane6::Params readParams();
    void replaceAll (const juce::ValueTree&);

    giovane6::Synth synth;
    std::vector<giovane6::Preset> presets;
    int current = 0;
    std::atomic<bool> panicRequested { false };
    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<float>* p (const char* id) const { return raw.at (id); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Giovane6Processor)
};
