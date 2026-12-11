#pragma once
#include "Common.h"

namespace mateo
{
/** MOTION: chorus, flanger and phaser. */
class Motion
{
public:
    enum Type { chorus = 0, flanger, phaser };
    struct Params { int type = chorus; float rate = 0.8f, depth = 0.5f, feedback = 0.2f, mix = 0.5f; };

    void prepare (double fs)
    {
        sampleRate = fs;
        for (auto& d : lines) d.prepare ((int) (0.05 * fs));
        reset();
    }

    void reset()
    {
        for (auto& d : lines) d.reset();
        for (auto& s : apState) std::fill (std::begin (s), std::end (s), 0.0f);
        fbState[0] = fbState[1] = 0.0f;
        phase = 0.0;
    }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        if (p.type != lastType) { reset(); lastType = p.type; }

        float* ch[2] = { buf.getWritePointer (0), buf.getWritePointer (1) };
        const double inc = p.rate / sampleRate;
        const float fs = (float) sampleRate;

        for (int i = 0; i < n; ++i)
        {
            phase += inc;
            if (phase >= 1.0) phase -= 1.0;

            if (p.type == phaser && (i & 7) == 0)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double uniC = 0.5 + 0.5 * std::sin (2.0 * kPi * (phase + (c == 1 ? 0.25 : 0.0)));
                    const double fmin = 180.0, fmax = 180.0 * std::pow (2.0, 1.0 + p.depth * 4.5);
                    const double f = std::min (fmin * std::pow (fmax / fmin, uniC), sampleRate * 0.45);
                    const double t = std::tan (kPi * f / sampleRate);
                    apCoef[c] = (float) ((t - 1.0) / (t + 1.0));
                }
            }

            for (int c = 0; c < 2; ++c)
            {
                const double ph = phase + (c == 1 ? 0.25 : 0.0);
                const float lfo = (float) std::sin (2.0 * kPi * ph);      // -1..1
                const float uni = 0.5f + 0.5f * lfo;                         //  0..1
                const float x = ch[c][i];
                float wet = 0.0f;

                if (p.type == chorus || p.type == flanger)
                {
                    float delayMs, fb;
                    if (p.type == chorus) { delayMs = 14.0f + p.depth * 7.0f * lfo; fb = p.feedback * 0.45f; }
                    else                  { delayMs = 0.5f + p.depth * 4.0f * uni;  fb = p.feedback * 0.95f; }
                    wet = lines[c].readHermite (delayMs * 0.001f * fs);
                    lines[c].push (x + fb * wet);
                }
                else
                {
                    float y = x + fbState[c] * p.feedback * 0.85f;
                    for (int s = 0; s < 6; ++s)
                    {
                        const float a = apCoef[c];
                        const float out = a * y + apState[c][s];
                        apState[c][s] = y - a * out;
                        y = out;
                    }
                    fbState[c] = y;
                    wet = y;
                }

                ch[c][i] = x * (1.0f - p.mix) + wet * p.mix;
            }
        }
    }

    double getPhase() const noexcept { return phase; }

private:
    double sampleRate = 44100.0, phase = 0.0;
    DelayLine lines[2];
    float apState[2][6] {};
    float apCoef[2] { 0.0f, 0.0f };
    float fbState[2] {};
    int lastType = -1;
};
} // namespace mateo
