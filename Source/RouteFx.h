#pragma once
#include <JuceHeader.h>

struct RouteParams
{
    bool eqOn = false, satOn = false, compOn = false, widOn = false;
    float eq = 0.f, sat = 0.f, comp = 0.f, wid = 100.f;
};

// Cadena por ruta: EQ (tilt) -> Saturation -> Compressor -> Width
class RouteFx
{
public:
    void prepare (double sampleRate, bool fastBehaviour)
    {
        sr = sampleRate;
        const float atkMs = fastBehaviour ? 1.0f : 10.0f;
        const float relMs = fastBehaviour ? 60.0f : 140.0f;
        atkC = std::exp (-1.0f / (0.001f * atkMs * (float) sr));
        relC = std::exp (-1.0f / (0.001f * relMs * (float) sr));
        updateEq (0.0f);
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); }
        env = 0.0f;
    }

    void process (juce::AudioBuffer<float>& buf, int n, int nCh, const RouteParams& p)
    {
        float* d[2] = { buf.getWritePointer (0), nCh > 1 ? buf.getWritePointer (1) : nullptr };

        if (p.eqOn)
        {
            if (std::abs (p.eq - lastEq) > 1.0e-3f)
                updateEq (p.eq);
            for (int c = 0; c < nCh; ++c)
                for (int i = 0; i < n; ++i)
                    d[c][i] = hi[c].processSample (lo[c].processSample (d[c][i]));
        }

        if (p.satOn && p.sat > 0.01f)
        {
            const float g = 1.0f + 6.0f * p.sat * 0.01f;
            const float norm = 1.0f / std::sqrt (g);
            for (int c = 0; c < nCh; ++c)
                for (int i = 0; i < n; ++i)
                    d[c][i] = std::tanh (g * d[c][i]) * norm;
        }

        if (p.compOn && p.comp > 0.01f)
        {
            const float amt = p.comp * 0.01f;
            const float thr = -6.0f - 18.0f * amt;
            const float ratio = 1.0f + 5.0f * amt;
            const float makeup = -thr * (1.0f - 1.0f / ratio) * 0.5f;

            for (int i = 0; i < n; ++i)
            {
                float lv = std::abs (d[0][i]);
                if (nCh > 1) lv = juce::jmax (lv, std::abs (d[1][i]));
                env = lv > env ? atkC * env + (1.0f - atkC) * lv
                               : relC * env + (1.0f - relC) * lv;
                const float db = juce::Decibels::gainToDecibels (env, -100.0f);
                const float over = db - thr;
                const float gr = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
                const float g = juce::Decibels::decibelsToGain (makeup - gr);
                for (int c = 0; c < nCh; ++c)
                    d[c][i] *= g;
            }
        }

        if (p.widOn && nCh == 2 && std::abs (p.wid - 100.0f) > 0.01f)
        {
            const float w = p.wid * 0.01f;
            for (int i = 0; i < n; ++i)
            {
                const float mid  = 0.5f * (d[0][i] + d[1][i]);
                const float side = 0.5f * (d[0][i] - d[1][i]) * w;
                d[0][i] = mid + side;
                d[1][i] = mid - side;
            }
        }
    }

private:
    void updateEq (float tiltDb)
    {
        lastEq = tiltDb;
        auto lowC  = juce::dsp::IIR::Coefficients<float>::makeLowShelf  ((float) sr, 800.0f, 0.707f, juce::Decibels::decibelsToGain (-0.5f * tiltDb));
        auto highC = juce::dsp::IIR::Coefficients<float>::makeHighShelf ((float) sr, 800.0f, 0.707f, juce::Decibels::decibelsToGain ( 0.5f * tiltDb));
        for (int c = 0; c < 2; ++c) { lo[c].coefficients = lowC; hi[c].coefficients = highC; }
    }

    double sr = 44100.0;
    juce::dsp::IIR::Filter<float> lo[2], hi[2];
    float lastEq = 1.0e9f;
    float env = 0.0f, atkC = 0.0f, relC = 0.0f;
};
