#pragma once
#include "Common.h"

namespace mateo
{
/** FINISH: look-ahead true-peak limiter. Always runs (also when off) so the plugin latency stays constant. */
class Finish
{
public:
    struct Params { bool on = false; float drive = 0.0f, ceiling = -1.0f, release = 80.0f; };

    void prepare (double fs)
    {
        sampleRate = fs;
        attack = std::max (16, (int) std::round (0.0015 * fs));
        hold = attack + 2;
        latency = attack + TruePeakDetector::latency;
        for (auto& d : audio) d.prepare (latency + 4);
        minRing.assign ((size_t) hold, 1.0f);
        boxRing.assign ((size_t) attack, 1.0f);
        reset();
    }

    void reset()
    {
        for (auto& d : audio) d.reset();
        tp.reset();
        std::fill (minRing.begin(), minRing.end(), 1.0f);
        std::fill (boxRing.begin(), boxRing.end(), 1.0f);
        boxSum = (double) attack;
        minPos = boxPos = 0;
        env = 1.0f;
        driveSmooth = -1.0f;
        grDb.store (0.0f);
    }

    int getLatency() const noexcept { return latency; }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);

        if (! p.on)
        {
            for (int i = 0; i < n; ++i)
            {
                audio[0].push (L[i]); audio[1].push (R[i]);
                L[i] = audio[0].readInt (latency);
                R[i] = audio[1].readInt (latency);
            }
            grDb.store (0.0f);
            return;
        }

        const float targetDrive = dbToGain (p.drive);
        if (driveSmooth < 0.0f) driveSmooth = targetDrive;
        const float ceil = dbToGain (juce::jlimit (-24.0f, 0.0f, p.ceiling));
        const float rel = timeCoef (p.release, sampleRate);
        const float dk = 1.0f - std::exp (-1.0f / (0.02f * (float) sampleRate));
        float minG = 1.0f;
        bool clip = false;

        for (int i = 0; i < n; ++i)
        {
            driveSmooth += dk * (targetDrive - driveSmooth);
            const float xl = L[i] * driveSmooth, xr = R[i] * driveSmooth;
            clip = clip || std::abs (xl) > 1.0f || std::abs (xr) > 1.0f;

            const float peak = std::max (tp.process (xl, 0), tp.process (xr, 1));
            const float req = peak > ceil ? ceil / peak : 1.0f;

            // sliding minimum over the hold window
            minRing[(size_t) minPos] = req;
            minPos = (minPos + 1) % hold;
            float hm = 1.0f;
            for (float v : minRing) hm = std::min (hm, v);

            env = hm < env ? hm : env + (hm - env) * (1.0f - rel);

            // boxcar smoothing -> linear attack ramp that is complete when the peak arrives
            boxSum += (double) env - (double) boxRing[(size_t) boxPos];
            boxRing[(size_t) boxPos] = env;
            boxPos = (boxPos + 1) % attack;
            const float g = (float) (boxSum / attack);

            audio[0].push (xl); audio[1].push (xr);
            const float ol = audio[0].readInt (latency) * g;
            const float orr = audio[1].readInt (latency) * g;
            L[i] = juce::jlimit (-ceil, ceil, ol);
            R[i] = juce::jlimit (-ceil, ceil, orr);
            minG = std::min (minG, g);
        }

        // keep the running sum numerically clean
        double s = 0.0;
        for (float v : boxRing) s += v;
        boxSum = s;

        grDb.store (-gainToDb (minG));
        if (clip) clipFlag.store (true);
    }

    std::atomic<float> grDb { 0.0f };
    std::atomic<bool> clipFlag { false };

private:
    double sampleRate = 44100.0;
    int attack = 64, hold = 66, latency = 70;
    DelayLine audio[2];
    TruePeakDetector tp;
    std::vector<float> minRing, boxRing;
    double boxSum = 0.0;
    int minPos = 0, boxPos = 0;
    float env = 1.0f, driveSmooth = -1.0f;
};
} // namespace mateo
