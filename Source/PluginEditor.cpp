#include "PluginEditor.h"

using namespace mn::colours;

static const std::array<double, 10> kGridFreqs { 30, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
static const juce::StringArray kParamIds { "hpf_on", "hpf_freq", "hpf_slope", "low_freq", "low_gain",
    "p1_freq", "p1_gain", "p1_q", "p2_freq", "p2_gain", "p2_q", "high_freq", "high_gain",
    "lpf_on", "lpf_freq", "lpf_slope", "output" };

// ---------------- Curva ----------------
EqCurve::EqCurve (MeiaNoiteEQProcessor& p) : proc (p)
{
    for (auto& id : kParamIds) proc.apvts.addParameterListener (id, this);
    startTimerHz (30);
}

EqCurve::~EqCurve()
{
    for (auto& id : kParamIds) proc.apvts.removeParameterListener (id, this);
}

void EqCurve::timerCallback()
{
    if (dirty.exchange (false)) { rebuild(); repaint(); }
}

double EqCurve::sampleRate() const
{
    // usa 48 kHz enquanto o host ainda nao informou a taxa (so muda algo perto de 20 kHz)
    return proc.getCurrentSampleRate() > 0 ? proc.getCurrentSampleRate() : 48000.0;
}

float EqCurve::xForFreq (double f) const
{
    return (float) (std::log (f / 20.0) / std::log (1000.0) * getWidth());
}

float EqCurve::yForDb (double db) const
{
    db = juce::jlimit (-kRangeDb, kRangeDb, db);
    return (float) ((0.5 - db / (2.0 * kRangeDb)) * getHeight());
}

void EqCurve::rebuild()
{
    curve.clear(); fill.clear();
    const int w = juce::jmax (2, getWidth());
    const double sr = sampleRate();
    for (int x = 0; x <= w; x += 2)
    {
        const double f = 20.0 * std::pow (1000.0, (double) x / w);
        const float y = yForDb (proc.responseDb (f, sr));
        if (x == 0) curve.startNewSubPath ((float) x, y); else curve.lineTo ((float) x, y);
    }
    fill = curve;
    fill.lineTo ((float) w, yForDb (0)); fill.lineTo (0, yForDb (0)); fill.closeSubPath();
}

void EqCurve::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();

    for (double f : kGridFreqs)
    {
        const float x = xForFreq (f);
        g.setColour (cream.withAlpha (f == 100 || f == 1000 || f == 10000 ? 0.10f : 0.05f));
        g.fillRect (x, 0.f, 1.f, h);
        if (f < 20000)
        {
            g.setColour (cream.withAlpha (0.4f));
            g.setFont (mn::body (10.5f));
            const auto label = f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
            g.drawText (label, (int) x + 4, (int) h - 16, 40, 12, juce::Justification::left);
        }
    }
    for (double db : { -18.0, -12.0, -6.0, 6.0, 12.0, 18.0 })
    {
        const float y = yForDb (db);
        g.setColour (cream.withAlpha (0.05f));
        g.fillRect (0.f, y, w, 1.f);
        g.setColour (cream.withAlpha (0.35f));
        g.setFont (mn::body (10.f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) w - 30, (int) y - 13, 26, 12, juce::Justification::right);
    }
    g.setColour (gold.withAlpha (0.35f));
    g.fillRect (0.f, yForDb (0), w, 1.f);

    // area preenchida com degrade + linha com brilho
    juce::ColourGradient fg (gold.withAlpha (0.28f), 0, yForDb (12), gold.withAlpha (0.02f), 0, yForDb (0), false);
    g.setGradientFill (fg);
    g.fillPath (fill);
    g.setColour (gold.withAlpha (0.18f));
    g.strokePath (curve, juce::PathStrokeType (6.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (gold);
    g.strokePath (curve, juce::PathStrokeType (2.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // marcador de cada banda em cima da curva
    struct Mark { const char* label; const char* freq; const char* on; };
    const Mark marks[] { { "HP", "hpf_freq", "hpf_on" }, { "L", "low_freq", nullptr }, { "1", "p1_freq", nullptr },
                         { "2", "p2_freq", nullptr }, { "H", "high_freq", nullptr }, { "LP", "lpf_freq", "lpf_on" } };
    const double sr = sampleRate();
    for (auto& m : marks)
    {
        const bool active = m.on == nullptr || proc.apvts.getRawParameterValue (m.on)->load() > 0.5f;
        const double f = proc.apvts.getRawParameterValue (m.freq)->load();
        const float x = xForFreq (f), y = yForDb (proc.responseDb (f, sr));
        const float d = 18.f;
        g.setColour (active ? dark : dark.withAlpha (0.6f));
        g.fillEllipse (x - d / 2, y - d / 2, d, d);
        g.setColour (active ? gold : cream.withAlpha (0.3f));
        g.drawEllipse (x - d / 2, y - d / 2, d, d, 1.5f);
        g.setFont (mn::bodySemi (9.f));
        g.drawText (m.label, juce::Rectangle<float> (x - d / 2, y - d / 2, d, d), juce::Justification::centred);
    }
}

// ---------------- Editor ----------------
MeiaNoiteEQEditor::Knob* MeiaNoiteEQEditor::addKnob (const juce::String& id, const juce::String& caption)
{
    auto k = std::make_unique<Knob>();
    mn::setupKnob (k->slider);
    k->caption = caption;
    addAndMakeVisible (k->slider);
    k->att = std::make_unique<SA> (proc.apvts, id, k->slider);
    if (id.endsWith ("gain") || id == "output")
        k->slider.setDoubleClickReturnValue (true, 0.0);
    auto* raw = k.get();
    knobs.push_back (std::move (k));
    return raw;
}

MeiaNoiteEQEditor::MeiaNoiteEQEditor (MeiaNoiteEQProcessor& p)
    : AudioProcessorEditor (p), proc (p), curveView (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (curveView);

    for (auto* c : { &hpfSlope, &lpfSlope })
    {
        c->addItemList ({ "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 1);
        c->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*c);
    }
    addAndMakeVisible (hpfOn);
    addAndMakeVisible (lpfOn);
    hpfOnAtt = std::make_unique<BA> (proc.apvts, "hpf_on", hpfOn);
    lpfOnAtt = std::make_unique<BA> (proc.apvts, "lpf_on", lpfOn);
    hpfSlopeAtt = std::make_unique<CA> (proc.apvts, "hpf_slope", hpfSlope);
    lpfSlopeAtt = std::make_unique<CA> (proc.apvts, "lpf_slope", lpfSlope);

    auto band = [this] (const char* t, Knob* main, std::vector<Knob*> small,
                        juce::ToggleButton* tg = nullptr, juce::ComboBox* cb = nullptr)
    {
        Band b; b.title = t; b.main = main; b.small = std::move (small); b.toggle = tg; b.combo = cb;
        bands.push_back (b);
    };
    band ("HIGH PASS", addKnob ("hpf_freq", "FREQ"), {}, &hpfOn, &hpfSlope);
    band ("LOW",       addKnob ("low_freq", "FREQ"), { addKnob ("low_gain", "GAIN") });
    band ("MID 1",     addKnob ("p1_freq", "FREQ"),  { addKnob ("p1_gain", "GAIN"), addKnob ("p1_q", "Q") });
    band ("MID 2",     addKnob ("p2_freq", "FREQ"),  { addKnob ("p2_gain", "GAIN"), addKnob ("p2_q", "Q") });
    band ("HIGH",      addKnob ("high_freq", "FREQ"), { addKnob ("high_gain", "GAIN") });
    band ("LOW PASS",  addKnob ("lpf_freq", "FREQ"), {}, &lpfOn, &lpfSlope);
    band ("OUTPUT",    addKnob ("output", "GAIN"), {});

    setSize (1180, 640);
}

MeiaNoiteEQEditor::~MeiaNoiteEQEditor()
{
    setLookAndFeel (nullptr);
}

void MeiaNoiteEQEditor::paint (juce::Graphics& g)
{
    mn::drawBackground (g, getLocalBounds());
    mn::drawHeader (g, getLocalBounds().removeFromTop (78), "MEIA NOITE EQ", "v1.0");

    mn::drawPanel (g, curveFrame.toFloat());

    for (auto& b : bands)
    {
        mn::drawPanel (g, b.area.toFloat());
        g.setColour (gold);
        g.setFont (mn::title (20.f).withExtraKerningFactor (0.06f));
        g.drawText (b.title, b.area.getX(), b.area.getY() + 10, b.area.getWidth(), 22, juce::Justification::centred);
    }
    for (auto& k : knobs)
        mn::drawCaption (g, k->captionArea, k->caption);
}

void MeiaNoiteEQEditor::resized()
{
    auto r = getLocalBounds().reduced (28, 0);
    r.removeFromTop (102);
    r.removeFromBottom (24);

    curveFrame = r.removeFromTop (210);
    curveView.setBounds (curveFrame.reduced (10, 10));
    r.removeFromTop (14);

    const int gap = 10;
    const int colW = (r.getWidth() - gap * ((int) bands.size() - 1)) / (int) bands.size();

    for (size_t i = 0; i < bands.size(); ++i)
    {
        auto& b = bands[i];
        b.area = r.removeFromLeft (i + 1 == bands.size() ? r.getWidth() : colW);
        r.removeFromLeft (gap);

        auto inner = b.area.reduced (8);
        inner.removeFromTop (30); // titulo

        if (b.toggle != nullptr)
            b.toggle->setBounds (inner.removeFromTop (26).withSizeKeepingCentre (70, 24));
        else
            inner.removeFromTop (26);

        // knob principal
        const int mainSize = 92;
        b.main->captionArea = inner.removeFromTop (16);
        b.main->slider.setBounds (inner.removeFromTop (mainSize).withSizeKeepingCentre (mainSize, mainSize));
        inner.removeFromTop (8);

        if (! b.small.empty())
        {
            auto row = inner.removeFromTop (16 + 66);
            const int cw = row.getWidth() / (int) b.small.size();
            for (auto* k : b.small)
            {
                auto cell = row.removeFromLeft (cw);
                k->captionArea = cell.removeFromTop (16);
                k->slider.setBounds (cell.withSizeKeepingCentre (66, 66));
            }
        }
        else if (b.combo != nullptr)
        {
            inner.removeFromTop (18);
            b.combo->setBounds (inner.removeFromTop (30).reduced (6, 0));
        }
    }
}
