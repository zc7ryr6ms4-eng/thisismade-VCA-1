#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

/** Farben und Zeichenroutinen im thisismade-Design (wie CLA-1 / CDP-2). */
namespace pal
{
    const juce::Colour frame     { 0xff000000 };
    const juce::Colour panel     { 0xfff3f3f1 };
    const juce::Colour panelEdge { 0xffd9d9d7 };
    const juce::Colour dot       { 0xffd2d2d0 };
    const juce::Colour line      { 0xffc9c9c7 };
    const juce::Colour ink       { 0xff1c1c1e };
    const juce::Colour label     { 0xff7c7c7a };
    const juce::Colour button    { 0xfffbfbf9 };
    const juce::Colour buttonDown{ 0xffe9e9e7 };
    const juce::Colour border    { 0xffd3d3d1 };
    const juce::Colour orange    { 0xfffd6900 };
    const juce::Colour ledOff    { 0xffdacabd };
    const juce::Colour tickOff   { 0xffbdbdbb };
    const juce::Colour display   { 0xff100c0b };
    const juce::Colour red       { 0xffff2014 };
    const juce::Colour redDim    { 0xff8e1713 };
}

juce::Font vcaSans (float height, bool bold = false);
juce::Font vcaMono (float height);

class Vca1LookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
};

/** Zeigerinstrument für die Gain Reduction, 0 bis 20 dB. */
class VuMeter : public juce::Component
{
public:
    void setValue (float gainReductionDb);
    void paint (juce::Graphics&) override;

private:
    float value = 0.0f;
};

class Vca1Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Vca1Editor (Vca1Processor&);
    ~Vca1Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int editorWidth = 700;
    static constexpr int editorHeight = 700;

private:
    struct Tick { float value; const char* text; };
    struct Knob
    {
        juce::String paramId, label;
        std::vector<Tick> ticks;
        juce::Rectangle<int> cell;
        float sweepDeg = 135.0f;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    void addKnob (const juce::String& paramId, const juce::String& label, std::vector<Tick> ticks,
                  juce::Rectangle<int> cell, float sweepDeg = 135.0f);
    void paintKnobScale (juce::Graphics&, const Knob&);
    void showPresetMenu();
    void stepPreset (int delta);

    Vca1Processor& proc;
    Vca1LookAndFeel lnf;

    std::vector<std::unique_ptr<Knob>> knobs;
    VuMeter meter;
    float meterSmoothed = 0.0f;

    juce::TextButton inButton { "in" }, extScButton { "external s/c" }, fadeButton { "fade out" };
    juce::TextButton undoButton { "undo" }, redoButton { "redo" }, aButton { "a" }, bButton { "b" };
    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton { "default" };

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<ButtonAttachment> inAttachment, extScAttachment, fadeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vca1Editor)
};
