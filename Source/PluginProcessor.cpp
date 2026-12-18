#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mneq;

static juce::NormalisableRange<float> freqRange (float lo, float hi)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (std::sqrt (lo * hi)); // escala logaritmica aproximada
    return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout MeiaNoiteEQProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const StringArray slopes { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" };
    auto hz = AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (
        [] (float v, int) { return v < 1000.f ? String (juce::roundToInt (v)) + " Hz"
                                              : String (v / 1000.f, 2) + " kHz"; });
    auto db = AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
        [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; });
    NormalisableRange<float> gainR (-18.f, 18.f, 0.1f);
    NormalisableRange<float> qR (0.1f, 10.f, 0.01f); qR.setSkewForCentre (1.0f);

    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "hpf_on", 1 }, "HPF On", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "hpf_freq", 1 }, "HPF Freq", freqRange (20.f, 1000.f), 30.f, hz));
    p.push_back (std::make_unique<AudioParameterChoice>(ParameterID { "hpf_slope", 1 }, "HPF Slope", slopes, 1));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "low_freq", 1 }, "Low Freq", freqRange (20.f, 1000.f), 100.f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "low_gain", 1 }, "Low Gain", gainR, 0.f, db));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "p1_freq", 1 }, "Mid 1 Freq", freqRange (20.f, 20000.f), 400.f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "p1_gain", 1 }, "Mid 1 Gain", gainR, 0.f, db));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "p1_q", 1 }, "Mid 1 Q", qR, 1.f));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "p2_freq", 1 }, "Mid 2 Freq", freqRange (20.f, 20000.f), 3000.f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "p2_gain", 1 }, "Mid 2 Gain", gainR, 0.f, db));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "p2_q", 1 }, "Mid 2 Q", qR, 1.f));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "high_freq", 1 }, "High Freq", freqRange (1000.f, 20000.f), 8000.f, hz));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "high_gain", 1 }, "High Gain", gainR, 0.f, db));

    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "lpf_on", 1 }, "LPF On", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lpf_freq", 1 }, "LPF Freq", freqRange (1000.f, 20000.f), 18000.f, hz));
    p.push_back (std::make_unique<AudioParameterChoice>(ParameterID { "lpf_slope", 1 }, "LPF Slope", slopes, 1));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", gainR, 0.f, db));
    return { p.begin(), p.end() };
}

MeiaNoiteEQProcessor::MeiaNoiteEQProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MeiaNoiteEQ", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    hpfOn = get ("hpf_on"); hpfFreq = get ("hpf_freq"); hpfSlope = get ("hpf_slope");
    lowFreq = get ("low_freq"); lowGain = get ("low_gain");
    p1Freq = get ("p1_freq"); p1Gain = get ("p1_gain"); p1Q = get ("p1_q");
    p2Freq = get ("p2_freq"); p2Gain = get ("p2_gain"); p2Q = get ("p2_q");
    highFreq = get ("high_freq"); highGain = get ("high_gain");
    lpfOn = get ("lpf_on"); lpfFreq = get ("lpf_freq"); lpfSlope = get ("lpf_slope");
    outGain = get ("output");
}

bool MeiaNoiteEQProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void MeiaNoiteEQProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    const double t = 0.03; // 30 ms de suavizacao
    for (auto* s : { &sHpfF, &sLowF, &sP1F, &sP1Q, &sP2F, &sP2Q, &sHighF, &sLpfF })
        s->reset (sampleRate, t);
    for (auto* s : { &sLowG, &sP1G, &sP2G, &sHighG, &sOut, &sHpfMix, &sLpfMix })
        s->reset (sampleRate, t);

    sHpfF.setCurrentAndTargetValue (*hpfFreq);  sLowF.setCurrentAndTargetValue (*lowFreq);
    sP1F.setCurrentAndTargetValue (*p1Freq);    sP1Q.setCurrentAndTargetValue (*p1Q);
    sP2F.setCurrentAndTargetValue (*p2Freq);    sP2Q.setCurrentAndTargetValue (*p2Q);
    sHighF.setCurrentAndTargetValue (*highFreq); sLpfF.setCurrentAndTargetValue (*lpfFreq);
    sLowG.setCurrentAndTargetValue (*lowGain);  sP1G.setCurrentAndTargetValue (*p1Gain);
    sP2G.setCurrentAndTargetValue (*p2Gain);    sHighG.setCurrentAndTargetValue (*highGain);
    sOut.setCurrentAndTargetValue (*outGain);
    sHpfMix.setCurrentAndTargetValue (*hpfOn > 0.5f ? 1.0 : 0.0);
    sLpfMix.setCurrentAndTargetValue (*lpfOn > 0.5f ? 1.0 : 0.0);

    for (auto& s : state) s.reset();
    updateCoeffs (0);
}

void MeiaNoiteEQProcessor::updateCoeffs (int step)
{
    const double sr = currentSampleRate;
    auto adv = [step] (auto& s) { return step > 0 ? s.skip (step) : s.getCurrentValue(); };

    int n; const double* qs = butterQs ((int) *hpfSlope, n);
    if (n > hpfStages) for (auto& s : state) for (int i = hpfStages; i < n; ++i) s.hpf[(size_t) i].reset();
    hpfStages = n;
    const double hf = adv (sHpfF);
    for (int i = 0; i < n; ++i) cHpf[(size_t) i] = Coeffs::make (Type::HighPass, hf, qs[i], 0, sr);

    qs = butterQs ((int) *lpfSlope, n);
    if (n > lpfStages) for (auto& s : state) for (int i = lpfStages; i < n; ++i) s.lpf[(size_t) i].reset();
    lpfStages = n;
    const double lf = adv (sLpfF);
    for (int i = 0; i < n; ++i) cLpf[(size_t) i] = Coeffs::make (Type::LowPass, lf, qs[i], 0, sr);

    cLow  = Coeffs::make (Type::LowShelf,  adv (sLowF),  kShelfQ,     adv (sLowG),  sr);
    cP1   = Coeffs::make (Type::Bell,      adv (sP1F),   adv (sP1Q),  adv (sP1G),   sr);
    cP2   = Coeffs::make (Type::Bell,      adv (sP2F),   adv (sP2Q),  adv (sP2G),   sr);
    cHigh = Coeffs::make (Type::HighShelf, adv (sHighF), kShelfQ,     adv (sHighG), sr);
}

void MeiaNoiteEQProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)  { processInternal (b); }
void MeiaNoiteEQProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) { processInternal (b); }

template <typename T>
void MeiaNoiteEQProcessor::processInternal (juce::AudioBuffer<T>& buffer)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), kMaxCh);
    const int numSamples = buffer.getNumSamples();

    sHpfF.setTargetValue (*hpfFreq);  sLowF.setTargetValue (*lowFreq);
    sP1F.setTargetValue (*p1Freq);    sP1Q.setTargetValue (*p1Q);
    sP2F.setTargetValue (*p2Freq);    sP2Q.setTargetValue (*p2Q);
    sHighF.setTargetValue (*highFreq); sLpfF.setTargetValue (*lpfFreq);
    sLowG.setTargetValue (*lowGain);  sP1G.setTargetValue (*p1Gain);
    sP2G.setTargetValue (*p2Gain);    sHighG.setTargetValue (*highGain);
    sOut.setTargetValue (*outGain);
    sHpfMix.setTargetValue (*hpfOn > 0.5f ? 1.0 : 0.0);
    sLpfMix.setTargetValue (*lpfOn > 0.5f ? 1.0 : 0.0);

    for (int start = 0; start < numSamples; start += kStep)
    {
        const int len = juce::jmin (kStep, numSamples - start);
        updateCoeffs (len);

        for (int i = 0; i < len; ++i)
        {
            const double hpfMix = sHpfMix.getNextValue();
            const double lpfMix = sLpfMix.getNextValue();
            const double out = juce::Decibels::decibelsToGain (sOut.getNextValue(), -100.0);

            for (int ch = 0; ch < numCh; ++ch)
            {
                auto& st = state[(size_t) ch];
                T* d = buffer.getWritePointer (ch, start);
                double x = (double) d[i];

                double h = x;
                for (int s = 0; s < hpfStages; ++s) h = st.hpf[(size_t) s].process (h, cHpf[(size_t) s]);
                x += hpfMix * (h - x);

                x = st.low.process (x, cLow);
                x = st.p1.process (x, cP1);
                x = st.p2.process (x, cP2);
                x = st.high.process (x, cHigh);

                double l = x;
                for (int s = 0; s < lpfStages; ++s) l = st.lpf[(size_t) s].process (l, cLpf[(size_t) s]);
                x += lpfMix * (l - x);

                d[i] = (T) (x * out);
            }
        }
    }

    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

double MeiaNoiteEQProcessor::responseDb (double f, double sr) const
{
    std::complex<double> h (1.0, 0.0);
    int n; const double* qs;
    if (*hpfOn > 0.5f)
    {
        qs = butterQs ((int) *hpfSlope, n);
        for (int i = 0; i < n; ++i) h *= Coeffs::make (Type::HighPass, *hpfFreq, qs[i], 0, sr).response (f, sr);
    }
    h *= Coeffs::make (Type::LowShelf,  *lowFreq,  kShelfQ, *lowGain,  sr).response (f, sr);
    h *= Coeffs::make (Type::Bell,      *p1Freq,   *p1Q,    *p1Gain,   sr).response (f, sr);
    h *= Coeffs::make (Type::Bell,      *p2Freq,   *p2Q,    *p2Gain,   sr).response (f, sr);
    h *= Coeffs::make (Type::HighShelf, *highFreq, kShelfQ, *highGain, sr).response (f, sr);
    if (*lpfOn > 0.5f)
    {
        qs = butterQs ((int) *lpfSlope, n);
        for (int i = 0; i < n; ++i) h *= Coeffs::make (Type::LowPass, *lpfFreq, qs[i], 0, sr).response (f, sr);
    }
    return 20.0 * std::log10 (std::max (std::abs (h), 1e-9)) + (double) outGain->load();
}

void MeiaNoiteEQProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MeiaNoiteEQProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MeiaNoiteEQProcessor::createEditor()
{
    return new MeiaNoiteEQEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MeiaNoiteEQProcessor();
}
