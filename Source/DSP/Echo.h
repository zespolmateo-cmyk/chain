#pragma once
#include "Common.h"

namespace mateo
{
/** ECHO: tempo-synced stereo delay with ping-pong, filters, drive, wow, offset, width and ducking. */
class Echo
{
public:
    static constexpr int numDivisions = 14;
    static const char* divisionName (int i)
    {
        static const char* names[numDivisions] = { "1/1", "1/2", "1/2 D", "1/2 T", "1/4", "1/4 D", "1/4 T",
                                                   "1/8", "1/8 D", "1/8 T", "1/16", "1/16 D", "1/16 T", "1/32" };
        return names[juce::jlimit (0, numDivisions - 1, i)];
    }
    static double divisionBeats (int i)
    {
        static const double beats[numDivisions] = { 4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
                                                    0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125 };
        return beats[juce::jlimit (0, numDivisions - 1, i)];
    }

    struct Params
    {
        bool sync = true; float timeMs = 375.0f; int div = 4;
        float feedback = 0.35f, mix = 0.25f; bool pingpong = false;
        float lowCut = 150.0f, highCut = 8000.0f, tone = 0.0f, drive = 0.0f;
        float wow = 0.0f, wowRate = 0.6f, offsetMs = 0.0f, width = 1.0f;
        float duck = 0.0f, duckRel = 250.0f;
        double bpm = 120.0;
    };

    static constexpr double maxSeconds = 4.2;

    static double delaySeconds (const Params& p)
    {
        const double bpm = juce::jlimit (20.0, 400.0, p.bpm);
        const double s = p.sync ? divisionBeats (p.div) * 60.0 / bpm : p.timeMs * 0.001;
        return juce::jlimit (0.001, 4.0, s);
    }

    void prepare (double fs)
    {
        sampleRate = fs;
        for (auto& d : lines) d.prepare ((int) (maxSeconds * fs));
        reset();
    }

    void reset()
    {
        for (auto& d : lines) d.reset();
        for (auto* f : { &hp, &lp, &toneF }) f->reset();
        curDelay = -1.0f;
        duckEnv = 0.0f;
        wowPhase = 0.0;
    }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        const double fs = sampleRate;
        hp.c = BiquadCoeffs::highPass (fs, p.lowCut, 0.707);
        lp.c = BiquadCoeffs::lowPass (fs, p.highCut, 0.707);
        toneOn = std::abs (p.tone) > 0.01f;
        if (toneOn)
            toneF.c = p.tone < 0.0f ? BiquadCoeffs::highShelf (fs, 2000.0, 0.6, p.tone * 9.0)    // darker repeats
                                    : BiquadCoeffs::lowShelf  (fs, 1000.0, 0.6, -p.tone * 9.0);  // thinner repeats

        const float target = (float) (delaySeconds (p) * fs);
        if (curDelay < 0.0f) curDelay = target;
        const float glide = 1.0f - std::exp (-1.0f / (0.05f * (float) fs));

        const float fb = juce::jlimit (0.0f, 0.99f, p.feedback);
        const float k = 1.0f + p.drive * 5.0f;
        const float offS = p.offsetMs * 0.001f * (float) fs;
        const float wowS = p.wow * 0.004f * (float) fs;
        const double wowInc = p.wowRate / fs;
        const float duckAtt = timeCoef (3.0f, fs), duckRel = timeCoef (p.duckRel, fs);
        const float dryG = std::min (1.0f, 2.0f * (1.0f - p.mix)), wetG = std::min (1.0f, 2.0f * p.mix);
        const float maxD = (float) (maxSeconds * fs) - 8.0f;

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        float minDuck = 1.0f;

        for (int i = 0; i < n; ++i)
        {
            curDelay += glide * (target - curDelay);
            wowPhase += wowInc;
            if (wowPhase >= 1.0) wowPhase -= 1.0;
            const float wobble = wowS * (0.7f * (float) std::sin (2.0 * kPi * wowPhase)
                                       + 0.3f * (float) std::sin (2.0 * kPi * wowPhase * 2.37 + 1.3));

            const float dL = juce::jlimit (3.0f, maxD, curDelay + std::max (0.0f, -offS) + wobble);
            const float dR = juce::jlimit (3.0f, maxD, curDelay + std::max (0.0f,  offS) + wobble);

            const float rl = lines[0].readHermite (dL - 1.0f);
            const float rr = lines[1].readHermite (dR - 1.0f);

            const float inL = L[i], inR = R[i];
            float wl, wr;
            if (p.pingpong) { wl = 0.5f * (inL + inR) + fb * rr; wr = fb * rl; }
            else            { wl = inL + fb * rl;               wr = inR + fb * rr; }

            wl = shapeRepeat (wl, 0, k);
            wr = shapeRepeat (wr, 1, k);
            lines[0].push (wl);
            lines[1].push (wr);

            // stereo width of the echoes
            const float m = 0.5f * (rl + rr), s = 0.5f * (rl - rr) * p.width;
            float el = m + s, er = m - s;

            // ducking: echoes dip while the input is loud
            const float lvl = std::max (std::abs (inL), std::abs (inR));
            duckEnv = lvl > duckEnv ? duckAtt * duckEnv + (1.0f - duckAtt) * lvl : duckRel * duckEnv + (1.0f - duckRel) * lvl;
            const float duckG = 1.0f - p.duck * std::min (1.0f, duckEnv * 4.0f);
            minDuck = std::min (minDuck, duckG);

            L[i] = inL * dryG + el * wetG * duckG;
            R[i] = inR * dryG + er * wetG * duckG;
        }
        duckGain.store (minDuck);
    }

    std::atomic<float> duckGain { 1.0f };

private:
    inline float shapeRepeat (float x, int c, float k) noexcept
    {
        x = hp.process (x, c);
        x = lp.process (x, c);
        if (toneOn) x = toneF.process (x, c);
        if (k > 1.001f) x = std::tanh (k * x) / k;
        return x / std::sqrt (1.0f + 0.0625f * x * x); // gentle safety
    }

    double sampleRate = 44100.0, wowPhase = 0.0;
    DelayLine lines[2];
    Biquad hp, lp, toneF;
    bool toneOn = false;
    float curDelay = -1.0f, duckEnv = 0.0f;
};
} // namespace mateo
