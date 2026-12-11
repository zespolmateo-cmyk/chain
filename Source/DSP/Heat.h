#pragma once
#include "Common.h"

namespace mateo
{
/** HEAT: oversampled saturation with tilt, weight, overtones and character voicing. */
class Heat
{
public:
    enum Type { tube = 0, tape, solid, diode };
    enum Character { charOff = 0, charDark, charWarm, charBright };

    struct Params
    {
        int type = tube;
        float drive = 0.0f;      // 0..1
        float tilt = 0.0f;       // -1..1
        float weight = 0.0f;     // 0..1
        float overtones = 0.0f;  // 0..1
        float mix = 1.0f;        // 0..1
        int character = charOff;
        bool match = true;
    };

    void prepare (double fs, int maxBlock)
    {
        sampleRate = fs;
        os = std::make_unique<juce::dsp::Oversampling<float>> (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlock);
        dry.setSize (2, maxBlock);
        excite.setSize (2, maxBlock);
        reset();
    }

    void reset()
    {
        if (os) os->reset();
        for (auto* f : { &tiltLo, &tiltHi, &weightF, &ch1, &ch2, &exHp1, &exHp2 }) f->reset();
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        tapeLp[0] = tapeLp[1] = 0.0f;
        inEnergy = outEnergy = 1.0e-6;
        matchGain = 1.0f;
    }

    /** Static curve used both by the DSP and by the GUI transfer display (x already scaled by drive gain). */
    static float shape (int type, float x) noexcept
    {
        switch (type)
        {
            case tube:
            {
                constexpr float b = 0.18f;
                const float tb = std::tanh (b);
                return (std::tanh (x + b) - tb) / (1.0f - tb * tb);
            }
            case tape:   return (float) (2.0 / kPi) * std::atan ((float) (kPi * 0.5) * x);
            case solid:  { const float a = std::abs (x); return x / std::pow (1.0f + a * a * a * a, 0.25f); }
            case diode:  return x >= 0.0f ? std::tanh (x) : std::tanh (1.8f * x) / 1.8f;
            default:     return x;
        }
    }

    static float driveGain (float drive) noexcept { return dbToGain (drive * 30.0f); }

    /** Output of the full static curve for the GUI (dry/wet crossfade included). */
    static float curve (int type, float drive, float x) noexcept
    {
        const float g = driveGain (drive);
        const float a = std::min (1.0f, drive * 5.0f);
        return x * (1.0f - a) + a * shape (type, x * g) / g;
    }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        const bool active = p.drive > 0.0005f || std::abs (p.tilt) > 0.001f || p.weight > 0.001f
                            || p.overtones > 0.001f || p.character != charOff;
        if (! active)
        {
            matchGain = 1.0f;
            return;
        }

        updateFilters (p);

        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);

        double inSq = 0.0;
        for (int i = 0; i < n; ++i) inSq += (double) L[i] * L[i] + (double) R[i] * R[i];

        dry.copyFrom (0, 0, buf, 0, 0, n);
        dry.copyFrom (1, 0, buf, 1, 0, n);

        // ---- saturation (2x oversampled)
        if (p.drive > 0.0005f)
        {
            const float g = driveGain (p.drive);
            const float a = std::min (1.0f, p.drive * 5.0f);
            const float invG = 1.0f / g;

            juce::dsp::AudioBlock<float> block (buf.getArrayOfWritePointers(), 2, 0, (size_t) n);
            auto up = os->processSamplesUp (block);
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                float* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    const float x = d[i];
                    d[i] = x * (1.0f - a) + a * shape (p.type, x * g) * invG;
                }
            }
            os->processSamplesDown (block);

            // DC blocker (asymmetric curves) + tape head roll-off
            const float dcR = 1.0f - (float) (2.0 * kPi * 8.0 / sampleRate);
            const float lpA = 1.0f - std::exp ((float) (-2.0 * kPi * 15000.0 / sampleRate));
            for (int c = 0; c < 2; ++c)
            {
                float* d = buf.getWritePointer (c);
                for (int i = 0; i < n; ++i)
                {
                    float y = d[i] - dcX[c] + dcR * dcY[c];
                    dcX[c] = d[i];
                    dcY[c] = y;
                    if (p.type == tape)
                    {
                        tapeLp[c] += lpA * (y - tapeLp[c]);
                        y = tapeLp[c];
                    }
                    d[i] = y;
                }
            }
        }

        // ---- overtones exciter (from the dry signal)
        if (p.overtones > 0.001f)
        {
            const float amt = p.overtones * 0.45f;
            for (int c = 0; c < 2; ++c)
            {
                const float* s = dry.getReadPointer (c);
                float* d = buf.getWritePointer (c);
                for (int i = 0; i < n; ++i)
                {
                    float h = exHp1.process (s[i], c);
                    h = std::tanh (h * 6.0f) / 3.0f;
                    h = exHp2.process (h, c);
                    d[i] += amt * h;
                }
            }
        }

        // ---- weight / tilt / character
        for (int c = 0; c < 2; ++c)
        {
            float* d = buf.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                float y = d[i];
                if (weightOn)  y = weightF.process (y, c);
                if (tiltOn)    y = tiltHi.process (tiltLo.process (y, c), c);
                if (charOn)    y = ch2.process (ch1.process (y, c), c);
                d[i] = y;
            }
        }

        // ---- parallel mix
        if (p.mix < 0.999f)
        {
            for (int c = 0; c < 2; ++c)
            {
                float* d = buf.getWritePointer (c);
                const float* s = dry.getReadPointer (c);
                for (int i = 0; i < n; ++i) d[i] = s[i] + p.mix * (d[i] - s[i]);
            }
        }

        // ---- level match (energy tracking, ~350 ms)
        double outSq = 0.0;
        for (int i = 0; i < n; ++i) outSq += (double) L[i] * L[i] + (double) R[i] * R[i];

        float target = 1.0f;
        if (p.match)
        {
            const double k = 1.0 - std::exp (-(double) n / (0.35 * sampleRate));
            if (inSq / n > 1.0e-9)
            {
                inEnergy += k * (inSq / n - inEnergy);
                outEnergy += k * (outSq / n - outEnergy);
            }
            target = (float) juce::jlimit (0.125, 8.0, std::sqrt ((inEnergy + 1.0e-12) / (outEnergy + 1.0e-12)));
        }

        const float g0 = matchGain;
        for (int i = 0; i < n; ++i)
        {
            const float gi = g0 + (target - g0) * (float) (i + 1) / (float) n;
            L[i] *= gi;
            R[i] *= gi;
        }
        matchGain = target;
    }

    float getMatchGainDb() const noexcept { return gainToDb (matchGain); }

private:
    void updateFilters (const Params& p)
    {
        const double fs = sampleRate;

        weightOn = p.weight > 0.001f;
        if (weightOn) weightF.c = BiquadCoeffs::lowShelf (fs, 140.0, 0.6, p.weight * 6.0);

        tiltOn = std::abs (p.tilt) > 0.001f;
        if (tiltOn)
        {
            tiltLo.c = BiquadCoeffs::lowShelf  (fs, 700.0, 0.5, -p.tilt * 4.0);
            tiltHi.c = BiquadCoeffs::highShelf (fs, 900.0, 0.5,  p.tilt * 4.0);
        }

        charOn = p.character != charOff;
        switch (p.character)
        {
            case charDark:
                ch1.c = BiquadCoeffs::highShelf (fs, 6000.0, 0.6, -4.0);
                ch2.c = BiquadCoeffs::lowShelf  (fs, 200.0, 0.6, 1.0);
                break;
            case charWarm:
                ch1.c = BiquadCoeffs::peak      (fs, 230.0, 0.8, 2.5);
                ch2.c = BiquadCoeffs::highShelf (fs, 9000.0, 0.6, -1.5);
                break;
            case charBright:
                ch1.c = BiquadCoeffs::highShelf (fs, 8000.0, 0.6, 3.5);
                ch2.c = BiquadCoeffs::peak      (fs, 300.0, 0.9, -1.0);
                break;
            default: break;
        }

        exHp1.c = BiquadCoeffs::highPass (fs, 2800.0, 0.707);
        exHp2.c = BiquadCoeffs::highPass (fs, 2800.0, 0.707);
    }

    double sampleRate = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::AudioBuffer<float> dry, excite;
    Biquad tiltLo, tiltHi, weightF, ch1, ch2, exHp1, exHp2;
    bool weightOn = false, tiltOn = false, charOn = false;
    float dcX[2] {}, dcY[2] {}, tapeLp[2] {};
    double inEnergy = 1.0e-6, outEnergy = 1.0e-6;
    float matchGain = 1.0f;
};
} // namespace mateo
