#pragma once
#include "Common.h"

namespace mateo
{
/** MULTI-6: six-band phase-coherent (LR4) multiband compressor. */
class Multi6
{
public:
    static constexpr int numBands = 6;
    static constexpr int numSplits = numBands - 1;

    struct Band { float thresh = 0.0f, ratio = 2.0f, gain = 0.0f, attack = 10.0f, release = 120.0f; bool solo = false; };
    struct Params { float xover[numSplits] { 80.0f, 250.0f, 1000.0f, 4000.0f, 10000.0f }; Band bands[numBands]; };

    /** Keeps crossovers ordered and inside the audio band. */
    static void sanitise (float* x, double fs)
    {
        const float top = (float) std::min (20000.0, fs * 0.45);
        x[0] = juce::jlimit (20.0f, top, x[0]);
        for (int k = 1; k < numSplits; ++k)
            x[k] = juce::jlimit (std::min (top, x[k - 1] * 1.25f), top, x[k]);
    }

    void prepare (double fs, int maxBlock)
    {
        sampleRate = fs;
        juce::dsp::ProcessSpec spec { fs, (juce::uint32) maxBlock, 2 };
        for (auto& f : split) { f.setType (juce::dsp::LinkwitzRileyFilterType::lowpass); f.prepare (spec); }
        for (auto& f : ap)    { f.setType (juce::dsp::LinkwitzRileyFilterType::allpass); f.prepare (spec); }
        std::fill (std::begin (current), std::end (current), -1.0f);
        reset();
    }

    void reset()
    {
        for (auto& f : split) f.reset();
        for (auto& f : ap) f.reset();
        for (auto& e : env) e = 0.0f;
        for (auto& g : gr) g.store (0.0f);
    }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& pIn)
    {
        Params p = pIn;
        sanitise (p.xover, sampleRate);

        for (int k = 0; k < numSplits; ++k)
        {
            if (p.xover[k] != current[k])
            {
                current[k] = p.xover[k];
                split[k].setCutoffFrequency (current[k]);
                // allpass compensation filters at this crossover for every lower band
                for (int b = 0; b < k; ++b) ap[apIndex (b, k)].setCutoffFrequency (current[k]);
            }
        }

        bool anySolo = false;
        for (auto& b : p.bands) anySolo = anySolo || b.solo;

        float attC[numBands], relC[numBands], mk[numBands];
        for (int b = 0; b < numBands; ++b)
        {
            attC[b] = timeCoef (p.bands[b].attack, sampleRate);
            relC[b] = timeCoef (p.bands[b].release, sampleRate);
            mk[b] = p.bands[b].gain;
        }

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        float maxGr[numBands] {};

        for (int i = 0; i < n; ++i)
        {
            float band[2][numBands];
            for (int c = 0; c < 2; ++c)
            {
                float x = c == 0 ? L[i] : R[i];
                for (int k = 0; k < numSplits; ++k)
                {
                    float lo, hi;
                    split[k].processSample (c, x, lo, hi);
                    band[c][k] = lo;
                    x = hi;
                }
                band[c][numBands - 1] = x;

                for (int b = 0; b < numBands - 2; ++b)
                    for (int k = b + 1; k < numSplits; ++k)
                        band[c][b] = ap[apIndex (b, k)].processSample (c, band[c][b]);
            }

            float outL = 0.0f, outR = 0.0f;
            for (int b = 0; b < numBands; ++b)
            {
                const auto& bp = p.bands[b];
                const float lvl = std::max (std::abs (band[0][b]), std::abs (band[1][b]));
                const float target = compressorGR (gainToDb (lvl), bp.thresh, bp.ratio, 6.0f);
                env[b] = target > env[b] ? attC[b] * env[b] + (1.0f - attC[b]) * target
                                         : relC[b] * env[b] + (1.0f - relC[b]) * target;
                maxGr[b] = std::max (maxGr[b], env[b]);

                if (anySolo && ! bp.solo) continue;
                const float g = dbToGain (mk[b] - env[b]);
                outL += band[0][b] * g;
                outR += band[1][b] * g;
            }
            L[i] = outL;
            R[i] = outR;
        }

        for (int b = 0; b < numBands; ++b) gr[(size_t) b].store (maxGr[b]);
        for (auto& f : split) f.snapToZero();
        for (auto& f : ap) f.snapToZero();
    }

    std::array<std::atomic<float>, numBands> gr {};

private:
    // band b (0..3) needs allpasses at crossovers k = b+1 .. 4
    static int apIndex (int b, int k) noexcept
    {
        static constexpr int offsets[4] = { 0, 4, 7, 9 };
        return offsets[b] + (k - b - 1);
    }

    double sampleRate = 44100.0;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, numSplits> split;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, 10> ap;
    float current[numSplits] {};
    float env[numBands] {};
};
} // namespace mateo
