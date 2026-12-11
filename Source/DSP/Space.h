#pragma once
#include "Common.h"

namespace mateo
{
/** SPACE: 8-line feedback delay network reverb (Room, Hall, Cathedral, Plate) with freeze. */
class Space
{
public:
    enum Type { room = 0, hall, cathedral, plate };
    struct Params
    {
        int type = hall; float decay = 2.0f, predelay = 20.0f, damp = 0.4f, early = 0.5f, lowCut = 120.0f, mix = 0.2f;
        bool freeze = false;
    };

    static constexpr int N = 8;

    void prepare (double fs)
    {
        sampleRate = fs;
        for (auto& d : lines) d.prepare ((int) (0.16 * fs));
        for (auto& d : pre) d.prepare ((int) (0.40 * fs));
        for (auto& c : diff) for (auto& d : c) d.prepare ((int) (0.03 * fs));
        reset();
    }

    void reset()
    {
        for (auto& d : lines) d.reset();
        for (auto& d : pre) d.reset();
        for (auto& c : diff) for (auto& d : c) d.reset();
        std::fill (std::begin (lp), std::end (lp), 0.0f);
        lowCutF.reset();
        modPhase = 0.0;
        lastType = -1;
    }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        if (p.type != lastType) configure (p.type);

        const double fs = sampleRate;
        const float rt = juce::jlimit (0.1f, 10.0f, p.decay);
        float g[N];
        for (int k = 0; k < N; ++k)
            g[k] = p.freeze ? 1.0f : (float) std::pow (10.0, -3.0 * (double) lenS[k] / (rt * fs));

        const float dampA = p.freeze ? 1.0f : 1.0f - juce::jlimit (0.0f, 0.92f, p.damp * dampScale);
        const float inG = p.freeze ? 0.0f : 1.0f;
        const float preS = juce::jlimit (1.0f, (float) (0.25 * fs), p.predelay * 0.001f * (float) fs);
        lowCutF.c = BiquadCoeffs::highPass (fs, p.lowCut, 0.707);

        const float dryG = std::min (1.0f, 2.0f * (1.0f - p.mix)), wetG = std::min (1.0f, 2.0f * p.mix);
        const float erG = p.freeze ? 0.0f : p.early;
        const float lateG = 0.42f * (1.0f - 0.35f * p.early);

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        const double modInc = 1.0 / fs;

        for (int i = 0; i < n; ++i)
        {
            if ((i & 15) == 0)
            {
                modPhase += modInc * 16.0;
                if (modPhase > 1000.0) modPhase -= 1000.0;
                for (int k = 0; k < N; ++k)
                    mod[k] = modDepth * (float) std::sin (2.0 * kPi * (modPhase * (0.11 + 0.07 * k) + k * 0.37));
            }

            const float inL = L[i], inR = R[i];
            pre[0].push (inL * inG);
            pre[1].push (inR * inG);
            float xl = pre[0].readLinear (preS), xr = pre[1].readLinear (preS);

            // early reflections from the pre-delayed signal
            float erL = 0.0f, erR = 0.0f;
            for (int t = 0; t < 6; ++t)
            {
                erL += erGain[t] * pre[t & 1].readLinear (preS + erTapL[t]);
                erR += erGain[t] * pre[(t + 1) & 1].readLinear (preS + erTapR[t]);
            }

            // input diffusion
            for (int s = 0; s < 4; ++s)
            {
                xl = allpass (diff[0][s], xl, diffLen[s], diffG);
                xr = allpass (diff[1][s], xr, diffLen[s] * 1.07f, diffG);
            }

            float v[N];
            float sum = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                float y = lines[k].readLinear (lenS[k] + mod[k]);
                lp[k] += dampA * (y - lp[k]);
                y = lp[k] * g[k];
                v[k] = y;
                sum += y;
            }

            const float h = sum * (2.0f / N);
            for (int k = 0; k < N; ++k)
            {
                const float inj = (k & 1) ? xr : xl;
                const float sign = ((k >> 1) & 1) ? -1.0f : 1.0f;
                lines[k].push (v[k] - h + inj * sign * 0.5f);
            }

            float lateL = v[0] - v[2] + v[4] - v[6];
            float lateR = v[1] - v[3] + v[5] - v[7];

            float wl = lateL * lateG + erL * erG * 0.35f;
            float wr = lateR * lateG + erR * erG * 0.35f;
            wl = lowCutF.process (wl, 0);
            wr = lowCutF.process (wr, 1);

            L[i] = inL * dryG + wl * wetG;
            R[i] = inR * dryG + wr * wetG;
        }
    }

    /** Average loop delay in seconds for the GUI. */
    static float typeScale (int type)
    {
        static const float s[4] = { 1.0f, 2.3f, 3.8f, 1.35f };
        return s[juce::jlimit (0, 3, type)];
    }

private:
    void configure (int type)
    {
        lastType = type;
        static const float baseMs[N] = { 11.3f, 13.7f, 15.9f, 18.1f, 20.9f, 23.3f, 26.1f, 29.7f };
        const float sc = typeScale (type);
        const float fs = (float) sampleRate;
        for (int k = 0; k < N; ++k) lenS[k] = baseMs[k] * sc * 0.001f * fs;

        static const float diffMs[4] = { 1.3f, 2.9f, 4.3f, 6.1f };
        const float dsc = type == plate ? 1.6f : (type == room ? 0.7f : 1.0f);
        for (int s = 0; s < 4; ++s) diffLen[s] = diffMs[s] * dsc * 0.001f * fs;
        diffG = type == plate ? 0.72f : (type == cathedral ? 0.65f : 0.55f);
        dampScale = type == plate ? 0.55f : (type == cathedral ? 1.0f : 0.85f);
        modDepth = (type == plate ? 0.25f : 0.45f) * 0.001f * fs * (type == room ? 0.5f : 1.0f);

        static const float erMs[6] = { 4.1f, 7.9f, 11.3f, 16.7f, 23.1f, 31.3f };
        const float esc = type == room ? 0.8f : (type == hall ? 1.5f : (type == cathedral ? 2.4f : 0.6f));
        for (int t = 0; t < 6; ++t)
        {
            erTapL[t] = erMs[t] * esc * 0.001f * fs;
            erTapR[t] = erMs[t] * esc * 1.09f * 0.001f * fs;
            erGain[t] = 0.85f * std::pow (0.78f, (float) t);
        }
        std::fill (std::begin (lp), std::end (lp), 0.0f);
    }

    static inline float allpass (DelayLine& d, float x, float len, float gCoef) noexcept
    {
        const float delayed = d.readLinear (len - 1.0f);
        const float v = x + gCoef * delayed;
        d.push (v);
        return delayed - gCoef * v;
    }

    double sampleRate = 44100.0, modPhase = 0.0;
    DelayLine lines[N], pre[2], diff[2][4];
    float lenS[N] {}, mod[N] {}, lp[N] {};
    float diffLen[4] {}, diffG = 0.6f, dampScale = 1.0f, modDepth = 10.0f;
    float erTapL[6] {}, erTapR[6] {}, erGain[6] {};
    Biquad lowCutF;
    int lastType = -1;
};
} // namespace mateo
