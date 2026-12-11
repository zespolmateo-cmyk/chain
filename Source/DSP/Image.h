#pragma once
#include "Common.h"

namespace mateo
{
/** IMAGE: global width, mono-bass and three-band width / pan. */
class Image
{
public:
    struct Params
    {
        float width = 1.0f; bool monoBassOn = false; float monoBassFreq = 120.0f;
        float x1 = 250.0f, x2 = 4000.0f;
        float bw[3] { 1.0f, 1.0f, 1.0f };
        float pan[3] { 0.0f, 0.0f, 0.0f };
    };

    void prepare (double fs, int maxBlock)
    {
        sampleRate = fs;
        juce::dsp::ProcessSpec spec { fs, (juce::uint32) maxBlock, 2 };
        for (auto* f : { &s1, &s2, &mono }) { f->setType (juce::dsp::LinkwitzRileyFilterType::lowpass); f->prepare (spec); }
        ap2.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        ap2.prepare (spec);
        cx1 = cx2 = cmono = -1.0f;
        reset();
    }

    void reset()
    {
        for (auto* f : { &s1, &s2, &mono, &ap2 }) f->reset();
        correlation.store (1.0f);
    }

    static inline void applyWidthPan (float& l, float& r, float w, float pan) noexcept
    {
        const float m = 0.5f * (l + r), s = 0.5f * (l - r) * w;
        l = m + s; r = m - s;
        if (pan > 0.0f) l *= 1.0f - pan;
        else if (pan < 0.0f) r *= 1.0f + pan;
    }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        const float x1 = juce::jlimit (30.0f, 2000.0f, p.x1);
        const float x2 = juce::jlimit (x1 * 1.5f, 16000.0f, p.x2);
        if (x1 != cx1) { cx1 = x1; s1.setCutoffFrequency (x1); }
        if (x2 != cx2) { cx2 = x2; s2.setCutoffFrequency (x2); ap2.setCutoffFrequency (x2); }
        if (p.monoBassFreq != cmono) { cmono = p.monoBassFreq; mono.setCutoffFrequency (cmono); }

        bool bands = false;
        for (int b = 0; b < 3; ++b) bands = bands || std::abs (p.bw[b] - 1.0f) > 0.001f || std::abs (p.pan[b]) > 0.001f;

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        double sLR = 0.0, sLL = 0.0, sRR = 0.0;

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];

            if (bands)
            {
                float lo[2], mid[2], hi[2], rest;
                const float in[2] = { l, r };
                for (int c = 0; c < 2; ++c)
                {
                    s1.processSample (c, in[c], lo[c], rest);
                    s2.processSample (c, rest, mid[c], hi[c]);
                    lo[c] = ap2.processSample (c, lo[c]);
                }
                applyWidthPan (lo[0], lo[1], p.bw[0], p.pan[0]);
                applyWidthPan (mid[0], mid[1], p.bw[1], p.pan[1]);
                applyWidthPan (hi[0], hi[1], p.bw[2], p.pan[2]);
                l = lo[0] + mid[0] + hi[0];
                r = lo[1] + mid[1] + hi[1];
            }

            if (std::abs (p.width - 1.0f) > 0.001f)
            {
                const float m = 0.5f * (l + r), s = 0.5f * (l - r) * p.width;
                l = m + s; r = m - s;
            }

            if (p.monoBassOn)
            {
                float ll, lh, rl, rh;
                mono.processSample (0, l, ll, lh);
                mono.processSample (1, r, rl, rh);
                const float lm = 0.5f * (ll + rl);
                l = lm + lh; r = lm + rh;
            }

            L[i] = l; R[i] = r;
            sLR += (double) l * r; sLL += (double) l * l; sRR += (double) r * r;
        }

        const double den = std::sqrt (sLL * sRR);
        if (den > 1.0e-10)
        {
            const float c = (float) (sLR / den);
            correlation.store (correlation.load() * 0.8f + c * 0.2f);
        }
        for (auto* f : { &s1, &s2, &mono, &ap2 }) f->snapToZero();
    }

    std::atomic<float> correlation { 1.0f };

private:
    double sampleRate = 44100.0;
    juce::dsp::LinkwitzRileyFilter<float> s1, s2, mono, ap2;
    float cx1 = -1.0f, cx2 = -1.0f, cmono = -1.0f;
};
} // namespace mateo
