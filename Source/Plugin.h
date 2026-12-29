#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class PluginProcessor : public juce::AudioProcessor
{
public:
    PluginProcessor();

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override          { run (b, false); }
    void processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override         { run (b, false); }
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override  { run (b, true); }
    void processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run (b, true); }
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    juce::AudioParameterChoice* filter = nullptr;              // minimum phase, linear phase
    juce::AudioParameterChoice* output = nullptr;              // headphone, line
    juce::AudioParameterBool* lcd5 = nullptr;                  // load and sound of the LCD-5, in place of the output above
    juce::AudioParameterBool* invert = nullptr;
    juce::AudioParameterBool* bypass = nullptr;
    juce::AudioParameterFloat* body = nullptr;                 // per cent
    juce::AudioParameterFloat* level = nullptr;                // dB

    esco::Output connected() const;                            // what the two parameters above add up to

    bool knobIsBody = false;                                   // which control the window's knob is assigned to

    // Read by the display
    std::atomic<double> currentRate { 0.0 };
    std::atomic<float> peak[2] { 0.0f, 0.0f };

private:
    template <typename Sample> void run (juce::AudioBuffer<Sample>&, bool hostBypass);
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    esco::Settings settings() const;

    esco::Engine engine;
    std::vector<std::array<double, 2>> dry;
    size_t dryIndex = 0;
    double dryMix = 0.0, dryStep = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
