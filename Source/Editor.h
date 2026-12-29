#pragma once

#include "Plugin.h"

// The unit is a picture. The display, the lamps, the knob's mark and the key shading are drawn here.
class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum KeyIndex { levelKey, bodyKey, filterKey, outputKey, phaseKey, compareKey, numKeys };

    struct KnobLook : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };

    struct Key : juce::Button
    {
        explicit Key (const juce::String& name) : Button (name) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    // Everything that lights up: the screen and the lamp beside each key's name
    struct Lights : juce::Component
    {
        explicit Lights (PluginEditor& e) : editor (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        PluginEditor& editor;
    };

    void timerCallback() override;
    void assignKnob (bool toBody);
    void nextOutput();
    juce::Point<float> project (float x, float y, float height) const;                       // from plate millimetres
    juce::Rectangle<float> area (float x0, float y0, float x1, float y1, float height) const;
    float unit() const;                                                                      // pixels in a millimetre
    juce::Font font (float millimetres) const;

    PluginProcessor& processorRef;
    juce::Image picture, scaled;
    juce::Typeface::Ptr lettering, small;
    KnobLook knobLook;
    juce::Slider body, level;                                  // one knob: only the assigned one is visible
    Key keys[numKeys] { Key ("Level"), Key ("Body"), Key ("Filter"), Key ("Output"), Key ("Phase"), Key ("Compare") };
    Lights lights { *this };

    juce::SliderParameterAttachment bodyLink, levelLink;
    juce::ButtonParameterAttachment filterLink, phaseLink, compareLink;

    float shownDb[2] { -100.0f, -100.0f }, heldDb[2] { -100.0f, -100.0f };
    int holdFrames[2] { 0, 0 };
    juce::String lastShown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
