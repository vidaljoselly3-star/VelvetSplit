#pragma once
#include <JuceHeader.h>
#include "RouteFx.h"

class VelvetSplitAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetSplitAudioProcessor();
    ~VelvetSplitAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Picos por bloque (acumulados hasta que la GUI los lee): entrada, Attack y Sustain (post-gain)
    std::atomic<float> meterIn { 0.0f }, meterAtk { 0.0f }, meterSus { 0.0f };

private:
    struct RoutePtrs { std::atomic<float> *eqOn, *eq, *satOn, *sat, *compOn, *comp, *widOn, *wid; };
    static RouteParams readRoute (const RoutePtrs& r);
    static void atomicMax (std::atomic<float>& a, float v);

    struct ModeCfg { float t, th; };
    static constexpr ModeCfg kModes[3] = { { 0.7f, 1.0f }, { 1.0f, 1.1f }, { 1.6f, 1.2f } };

    std::atomic<float> *pSens, *pDecay, *pHold, *pMode, *pMix, *pOut;
    std::atomic<float> *pGain[2], *pSolo[2];
    RoutePtrs rp[2];

    RouteFx routeFx[2];
    juce::AudioBuffer<float> atkBuf, susBuf;
    juce::SmoothedValue<float> mixSm, outSm;

    double sr = 44100.0;
    float env = 0.0f, slow = 0.0f, aOut = 0.0f, mask = 0.0f;
    int holdCnt = 0;
    float envAtk = 0.0f, envRel = 0.0f, aRel = 0.0f, maskC = 0.0f;
    float lastGA = 1.0f, lastGS = 1.0f, lastMA = 1.0f, lastMS = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSplitAudioProcessor)
};
