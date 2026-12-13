#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

constexpr VelvetSplitAudioProcessor::ModeCfg VelvetSplitAudioProcessor::kModes[3];

AudioProcessorValueTreeState::ParameterLayout VelvetSplitAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto fDb  = [] (float v, int) { return String (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    auto fMs  = [] (float v, int) { return String ((int) std::round (v)) + " ms"; };
    auto fPct = [] (float v, int) { return String ((int) std::round (v)) + " %"; };

    auto addF = [&params] (const String& id, const String& name, float lo, float hi, float def,
                           std::function<String (float, int)> fn)
    {
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (fn)));
    };
    auto addB = [&params] (const String& id, const String& name, bool def)
    {
        params.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    addF ("sens",  "Sensitivity", 0.0f, 100.0f, 60.0f, fPct);
    addF ("decay", "Decay",       20.0f, 800.0f, 160.0f, fMs);
    addF ("hold",  "Hold",        0.0f, 200.0f, 30.0f, fMs);
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode",
                                                              StringArray { "Drums", "General", "Soft" }, 0));
    addF ("mix",   "Mix",         0.0f, 100.0f, 100.0f, fPct);
    addF ("out",   "Output",      -12.0f, 12.0f, 0.0f, fDb);

    const char* routes[2] = { "a", "s" };
    const char* names[2]  = { "Attack ", "Sustain " };
    for (int r = 0; r < 2; ++r)
    {
        const String p (routes[r]), n (names[r]);
        addF (p + "Gain", n + "Gain", -24.0f, 12.0f, 0.0f, fDb);
        addB (p + "Solo", n + "Solo", false);
        addB (p + "EqOn",   n + "EQ On",    false);  addF (p + "Eq",   n + "EQ Tilt",   -6.0f, 6.0f, 0.0f, fDb);
        addB (p + "SatOn",  n + "Sat On",   false);  addF (p + "Sat",  n + "Sat Drive", 0.0f, 100.0f, 25.0f, fPct);
        addB (p + "CompOn", n + "Comp On",  false);  addF (p + "Comp", n + "Comp Amount", 0.0f, 100.0f, 40.0f, fPct);
        addB (p + "WidOn",  n + "Width On", false);  addF (p + "Wid",  n + "Width",     0.0f, 200.0f, 100.0f, fPct);
    }
    return { params.begin(), params.end() };
}

VelvetSplitAudioProcessor::VelvetSplitAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VelvetSplit", createLayout())
{
    pSens  = apvts.getRawParameterValue ("sens");
    pDecay = apvts.getRawParameterValue ("decay");
    pHold  = apvts.getRawParameterValue ("hold");
    pMode  = apvts.getRawParameterValue ("mode");
    pMix   = apvts.getRawParameterValue ("mix");
    pOut   = apvts.getRawParameterValue ("out");

    const char* routes[2] = { "a", "s" };
    for (int r = 0; r < 2; ++r)
    {
        const String p (routes[r]);
        pGain[r] = apvts.getRawParameterValue (p + "Gain");
        pSolo[r] = apvts.getRawParameterValue (p + "Solo");
        rp[r] = { apvts.getRawParameterValue (p + "EqOn"),   apvts.getRawParameterValue (p + "Eq"),
                  apvts.getRawParameterValue (p + "SatOn"),  apvts.getRawParameterValue (p + "Sat"),
                  apvts.getRawParameterValue (p + "CompOn"), apvts.getRawParameterValue (p + "Comp"),
                  apvts.getRawParameterValue (p + "WidOn"),  apvts.getRawParameterValue (p + "Wid") };
    }
}

RouteParams VelvetSplitAudioProcessor::readRoute (const RoutePtrs& r)
{
    RouteParams p;
    p.eqOn = r.eqOn->load() > 0.5f;     p.eq   = r.eq->load();
    p.satOn = r.satOn->load() > 0.5f;   p.sat  = r.sat->load();
    p.compOn = r.compOn->load() > 0.5f; p.comp = r.comp->load();
    p.widOn = r.widOn->load() > 0.5f;   p.wid  = r.wid->load();
    return p;
}

void VelvetSplitAudioProcessor::atomicMax (std::atomic<float>& a, float v)
{
    float cur = a.load (std::memory_order_relaxed);
    while (v > cur && ! a.compare_exchange_weak (cur, v)) {}
}

void VelvetSplitAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    atkBuf.setSize (2, jmax (1, samplesPerBlock));
    susBuf.setSize (2, jmax (1, samplesPerBlock));
    routeFx[0].prepare (sr, true);   // Attack: compresor rápido
    routeFx[1].prepare (sr, false);  // Sustain: compresor más lento

    envAtk = std::exp (-1.0f / (0.0005f * (float) sr));
    envRel = std::exp (-1.0f / (0.020f  * (float) sr));
    aRel   = std::exp (-1.0f / (0.040f  * (float) sr));
    maskC  = 1.0f - std::exp (-1.0f / (0.0003f * (float) sr));
    env = slow = aOut = mask = 0.0f;
    holdCnt = 0;

    lastGA = Decibels::decibelsToGain (pGain[0]->load());
    lastGS = Decibels::decibelsToGain (pGain[1]->load());
    lastMA = lastMS = 1.0f;
    mixSm.reset (sr, 0.02);  mixSm.setCurrentAndTargetValue (pMix->load() * 0.01f);
    outSm.reset (sr, 0.02);  outSm.setCurrentAndTargetValue (Decibels::decibelsToGain (pOut->load()));
}

bool VelvetSplitAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void VelvetSplitAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int nCh = jmin (getTotalNumInputChannels(), 2);
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (nCh == 0 || n == 0) return;

    if (atkBuf.getNumSamples() < n)
    {
        atkBuf.setSize (2, n, false, false, true);
        susBuf.setSize (2, n, false, false, true);
    }

    // ---- Detector / splitter ----
    const auto& m = kModes[jlimit (0, 2, (int) pMode->load())];
    const float thr  = m.th + (1.0f - pSens->load() * 0.01f) * 0.8f;
    const float tau  = jmax (0.005f, pDecay->load() * 0.001f * m.t);
    const float slowC = 1.0f - std::exp (-1.0f / (tau * (float) sr));
    const int holdSamples = (int) (pHold->load() * 0.001f * (float) sr);

    float* wr[2] = { buffer.getWritePointer (0), nCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float* ap[2] = { atkBuf.getWritePointer (0), atkBuf.getWritePointer (1) };
    float* sp[2] = { susBuf.getWritePointer (0), susBuf.getWritePointer (1) };

    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float x = std::abs (wr[0][i]);
        if (nCh > 1) x = jmax (x, std::abs (wr[1][i]));
        inPeak = jmax (inPeak, x);

        env = x > env ? envAtk * env + (1.0f - envAtk) * x
                      : envRel * env + (1.0f - envRel) * x;
        slow += (env - slow) * slowC;

        const float raw = jmax (0.0f, env - slow * thr);
        if (raw >= aOut)        { aOut = raw; holdCnt = holdSamples; }
        else if (holdCnt > 0)   { --holdCnt; }
        else                    { aOut = jmax (raw, aOut * aRel); }

        const float target = env > 1.0e-6f ? jmin (aOut, env) / env : 0.0f;
        mask += (target - mask) * maskC;
        mask = jlimit (0.0f, 1.0f, mask);

        for (int c = 0; c < nCh; ++c)
        {
            const float s = wr[c][i];
            ap[c][i] = s * mask;
            sp[c][i] = s * (1.0f - mask);
        }
    }

    // ---- Efectos por ruta + ganancia ----
    routeFx[0].process (atkBuf, n, nCh, readRoute (rp[0]));
    routeFx[1].process (susBuf, n, nCh, readRoute (rp[1]));

    const float gA = Decibels::decibelsToGain (pGain[0]->load());
    const float gS = Decibels::decibelsToGain (pGain[1]->load());
    float aPk = 0.0f, sPk = 0.0f;
    for (int c = 0; c < nCh; ++c)
    {
        atkBuf.applyGainRamp (c, 0, n, lastGA, gA);
        susBuf.applyGainRamp (c, 0, n, lastGS, gS);
        aPk = jmax (aPk, atkBuf.getMagnitude (c, 0, n));
        sPk = jmax (sPk, susBuf.getMagnitude (c, 0, n));
    }
    lastGA = gA;  lastGS = gS;
    atomicMax (meterIn, inPeak);  atomicMax (meterAtk, aPk);  atomicMax (meterSus, sPk);

    // ---- Solo ----
    const bool soloA = pSolo[0]->load() > 0.5f, soloS = pSolo[1]->load() > 0.5f;
    const float mA = (soloS && ! soloA) ? 0.0f : 1.0f;
    const float mS = (soloA && ! soloS) ? 0.0f : 1.0f;
    for (int c = 0; c < nCh; ++c)
    {
        atkBuf.applyGainRamp (c, 0, n, lastMA, mA);
        susBuf.applyGainRamp (c, 0, n, lastMS, mS);
    }
    lastMA = mA;  lastMS = mS;

    // ---- Mix / Output ----
    mixSm.setTargetValue (pMix->load() * 0.01f);
    outSm.setTargetValue (Decibels::decibelsToGain (pOut->load()));
    for (int i = 0; i < n; ++i)
    {
        const float mx = mixSm.getNextValue(), og = outSm.getNextValue();
        for (int c = 0; c < nCh; ++c)
            wr[c][i] = (wr[c][i] * (1.0f - mx) + (ap[c][i] + sp[c][i]) * mx) * og;
    }
}

AudioProcessorEditor* VelvetSplitAudioProcessor::createEditor() { return new VelvetSplitAudioProcessorEditor (*this); }

void VelvetSplitAudioProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void VelvetSplitAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetSplitAudioProcessor(); }
