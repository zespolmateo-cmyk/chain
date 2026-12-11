#pragma once
#include "Common.h"

namespace mateo
{
/** GLUE: smooth opto-style compressor with program-dependent release and a BRICK (limit) mode. */
class Glue
{
public:
    struct Params
    {
        float thresh = -18.0f, ratio = 4.0f, attack = 10.0f, release = 100.0f, makeup = 0.0f, mix = 1.0f;
        bool limit = false;
    };

    static float effectiveRatio (const Params& p) noexcept { return p.limit ? 100.0f : p.ratio; }
    static float knee (const Params& p) noexcept { return p.limit ? 0.5f : 8.0f; }

    void prepare (double fs) { sampleRate = fs; reset(); }
    void reset() { env = 0.0f; grBlock.store (0.0f); }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        const float att = timeCoef (p.limit ? 0.1f : p.attack, sampleRate);
        const float relFast = timeCoef (p.limit ? p.release * 0.5f : p.release, sampleRate);
        const float relSlow = timeCoef (p.limit ? p.release : p.release * 3.0f, sampleRate);
        const float ratio = effectiveRatio (p), kn = knee (p);

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        float maxGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const float lvl = std::max (std::abs (L[i]), std::abs (R[i]));
            const float target = compressorGR (gainToDb (lvl), p.thresh, ratio, kn);

            if (target > env)
                env = att * env + (1.0f - att) * target;
            else
            {
                // opto behaviour: the deeper the reduction, the slower the recovery
                const float w = std::min (1.0f, env / 12.0f);
                const float rel = relFast + (relSlow - relFast) * w;
                env = rel * env + (1.0f - rel) * target;
            }

            const float g = dbToGain (p.makeup - env);
            const float wetMix = p.mix;
            L[i] = L[i] * ((1.0f - wetMix) + wetMix * g);
            R[i] = R[i] * ((1.0f - wetMix) + wetMix * g);
            maxGr = std::max (maxGr, env);
        }
        grBlock.store (maxGr);
    }

    std::atomic<float> grBlock { 0.0f };

private:
    double sampleRate = 44100.0;
    float env = 0.0f;
};
} // namespace mateo
