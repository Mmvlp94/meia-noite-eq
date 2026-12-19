#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "../MNKit/MNKit.h"

class EqCurve : public juce::Component,
                private juce::AudioProcessorValueTreeState::Listener,
                private juce::Timer
{
public:
    explicit EqCurve (MeiaNoiteEQProcessor&);
    ~EqCurve() override;
    void paint (juce::Graphics&) override;
    void resized() override { dirty = true; }

    // edicao direto no grafico: arrastar pontos, duplo clique, roda do mouse
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Point { const char* label; const char* freq; const char* gain; const char* q; const char* on; };
    static const Point points[6];
    juce::Point<float> pointPos (int i) const;
    int pointAt (juce::Point<float> p) const;
    void setParam (const char* id, float value);
    void gesture (int i, bool begin);
    double freqForX (float x) const;
    double dbForY (float y) const;
    int hovered = -1, dragging = -1;

    void parameterChanged (const juce::String&, float) override { dirty = true; }
    void timerCallback() override;
    void rebuild();
    float xForFreq (double f) const;
    float yForDb (double db) const;
    double sampleRate() const;

    MeiaNoiteEQProcessor& proc;
    juce::Path curve, fill;
    std::atomic<bool> dirty { true };
    static constexpr double kRangeDb = 24.0;
};

class MeiaNoiteEQEditor : public juce::AudioProcessorEditor
{
public:
    explicit MeiaNoiteEQEditor (MeiaNoiteEQProcessor&);
    ~MeiaNoiteEQEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::String caption;
        juce::Rectangle<int> captionArea;
        std::unique_ptr<SA> att;
    };
    struct Band
    {
        juce::String title;
        Knob* main = nullptr;               // knob grande (frequencia)
        std::vector<Knob*> small;           // knobs menores embaixo
        juce::ToggleButton* toggle = nullptr;
        juce::ComboBox* combo = nullptr;
        juce::Rectangle<int> area;
    };

    Knob* addKnob (const juce::String& paramId, const juce::String& caption);

    mn::LookAndFeel lnf;
    MeiaNoiteEQProcessor& proc;
    EqCurve curveView;

    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ToggleButton hpfOn { "ON" }, lpfOn { "ON" };
    juce::ComboBox hpfSlope, lpfSlope;
    std::unique_ptr<BA> hpfOnAtt, lpfOnAtt;
    std::unique_ptr<CA> hpfSlopeAtt, lpfSlopeAtt;
    std::vector<Band> bands;
    juce::Rectangle<int> curveFrame;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeiaNoiteEQEditor)
};
