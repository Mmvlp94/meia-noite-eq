#pragma once
#include <JuceHeader.h>
#include "EqDsp.h"

class MeiaNoiteEQProcessor : public juce::AudioProcessor
{
public:
    MeiaNoiteEQProcessor();
    ~MeiaNoiteEQProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Resposta total (dB) com os valores atuais dos parametros — usada pela curva da tela
    double responseDb (double freq, double sampleRate) const;
    double getCurrentSampleRate() const { return currentSampleRate; }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    template <typename T> void processInternal (juce::AudioBuffer<T>& buffer);
    void updateCoeffs (int step);

    static constexpr int kMaxCh = 2;
    static constexpr int kStep = 16; // recalcula coeficientes a cada 16 amostras
    static constexpr double kShelfQ = 0.70710678;

    double currentSampleRate = 44100.0;

    // parametros (ponteiros atomicos)
    std::atomic<float> *hpfOn, *hpfFreq, *hpfSlope, *lowFreq, *lowGain,
                       *p1Freq, *p1Gain, *p1Q, *p2Freq, *p2Gain, *p2Q,
                       *highFreq, *highGain, *lpfOn, *lpfFreq, *lpfSlope, *outGain;

    using SmoothM = juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative>;
    using SmoothL = juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear>;
    SmoothM sHpfF, sLowF, sP1F, sP1Q, sP2F, sP2Q, sHighF, sLpfF;
    SmoothL sLowG, sP1G, sP2G, sHighG, sOut, sHpfMix, sLpfMix;

    int hpfStages = 2, lpfStages = 2;
    std::array<mneq::Coeffs, 4> cHpf, cLpf;
    mneq::Coeffs cLow, cP1, cP2, cHigh;

    struct ChannelState
    {
        std::array<mneq::Svf, 4> hpf, lpf;
        mneq::Svf low, p1, p2, high;
        void reset()
        {
            for (auto& f : hpf) f.reset();
            for (auto& f : lpf) f.reset();
            low.reset(); p1.reset(); p2.reset(); high.reset();
        }
    };
    std::array<ChannelState, kMaxCh> state;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeiaNoiteEQProcessor)
};
