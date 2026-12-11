#pragma once
#include "Common.h"

namespace mateo
{
/** ITU-R BS.1770 / EBU R128 loudness meter: M, S, I, LRA, true peak, PLR, PSR. Runs on the audio thread. */
class LoudnessMeter
{
public:
    static constexpr float floorLufs = -70.0f;
    static constexpr int numBins = 900;   // -70 .. +20 LUFS, 0.1 LU per bin

    void prepare (double fs)
    {
        sampleRate = fs;
        designKWeighting (fs);
        blockLen = std::max (1, (int) std::round (fs * 0.1));
        for (int b = 0; b < numBins; ++b)
            binEnergy[(size_t) b] = std::pow (10.0, (binLufs (b) + 0.691) / 10.0);
        reset();
    }

    void reset()
    {
        for (auto& f : k1) f.reset();
        for (auto& f : k2) f.reset();
        tp.reset();
        blockSum = 0.0; blockCount = 0; blocksSeen = 0;
        std::fill (std::begin (ring), std::end (ring), 0.0);
        std::fill (std::begin (tpRing), std::end (tpRing), 0.0f);
        ringPos = 0;
        histM.fill (0); histS.fill (0);
        blockTp = 0.0f; tpAll = 0.0f;
        momentary.store (-100.0f); shortTerm.store (-100.0f); integrated.store (-100.0f);
        lra.store (0.0f); truePeakMax.store (-100.0f); truePeakShort.store (-100.0f);
        maxMomentary.store (-100.0f); maxShort.store (-100.0f);
    }

    void process (const float* L, const float* R, int n)
    {
        if (resetRequest.exchange (false)) reset();

        for (int i = 0; i < n; ++i)
        {
            const float l = k2[0].process (k1[0].process (L[i], 0), 0);
            const float r = k2[1].process (k1[1].process (R[i], 1), 1);
            blockSum += (double) l * l + (double) r * r;
            blockTp = std::max (blockTp, std::max (tp.process (L[i], 0), tp.process (R[i], 1)));

            if (++blockCount >= blockLen)
                finishBlock();
        }
    }

    std::atomic<float> momentary { -100.0f }, shortTerm { -100.0f }, integrated { -100.0f }, lra { 0.0f };
    std::atomic<float> truePeakMax { -100.0f }, truePeakShort { -100.0f }, maxMomentary { -100.0f }, maxShort { -100.0f };
    std::atomic<bool> resetRequest { false };

private:
    static double binLufs (int b) noexcept { return floorLufs + (b + 0.5) * 0.1; }
    static int binFor (double lufs) noexcept { return juce::jlimit (0, numBins - 1, (int) ((lufs - floorLufs) * 10.0)); }

    void finishBlock()
    {
        ring[ringPos] = blockSum / blockLen;
        tpRing[ringPos] = blockTp;
        ringPos = (ringPos + 1) % 30;
        ++blocksSeen;
        blockSum = 0.0; blockCount = 0;
        tpAll = std::max (tpAll, blockTp);
        blockTp = 0.0f;

        auto meanOf = [this] (int count)
        {
            double s = 0.0;
            for (int k = 1; k <= count; ++k) s += ring[(ringPos - k + 30) % 30];
            return s / count;
        };

        if (blocksSeen >= 4)
        {
            const double m = -0.691 + 10.0 * std::log10 (std::max (meanOf (4), 1.0e-12));
            momentary.store ((float) m);
            maxMomentary.store (std::max (maxMomentary.load(), (float) m));
            if (m > floorLufs) ++histM[(size_t) binFor (m)];
        }
        if (blocksSeen >= 30)
        {
            const double s = -0.691 + 10.0 * std::log10 (std::max (meanOf (30), 1.0e-12));
            shortTerm.store ((float) s);
            maxShort.store (std::max (maxShort.load(), (float) s));
            if (s > floorLufs) ++histS[(size_t) binFor (s)];
        }
        else if (blocksSeen >= 4)
        {
            const double s = -0.691 + 10.0 * std::log10 (std::max (meanOf (blocksSeen), 1.0e-12));
            shortTerm.store ((float) s);
        }

        float tpS = 0.0f;
        for (float v : tpRing) tpS = std::max (tpS, v);
        truePeakShort.store (gainToDb (tpS));
        truePeakMax.store (gainToDb (tpAll));

        integrated.store (computeIntegrated());
        lra.store (computeLra());
    }

    float computeIntegrated() const
    {
        double e = 0.0; double c = 0.0;
        for (int b = 0; b < numBins; ++b) { e += histM[(size_t) b] * binEnergy[(size_t) b]; c += histM[(size_t) b]; }
        if (c < 1.0) return -100.0f;
        const double gate = -0.691 + 10.0 * std::log10 (e / c) - 10.0;
        e = 0.0; c = 0.0;
        for (int b = binFor (gate); b < numBins; ++b) { e += histM[(size_t) b] * binEnergy[(size_t) b]; c += histM[(size_t) b]; }
        if (c < 1.0) return -100.0f;
        return (float) (-0.691 + 10.0 * std::log10 (e / c));
    }

    float computeLra() const
    {
        double e = 0.0; double c = 0.0;
        for (int b = 0; b < numBins; ++b) { e += histS[(size_t) b] * binEnergy[(size_t) b]; c += histS[(size_t) b]; }
        if (c < 1.0) return 0.0f;
        const int start = binFor (-0.691 + 10.0 * std::log10 (e / c) - 20.0);
        double total = 0.0;
        for (int b = start; b < numBins; ++b) total += histS[(size_t) b];
        if (total < 2.0) return 0.0f;
        double acc = 0.0; int lo = -1, hi = -1;
        for (int b = start; b < numBins; ++b)
        {
            acc += histS[(size_t) b];
            if (lo < 0 && acc >= 0.10 * total) lo = b;
            if (hi < 0 && acc >= 0.95 * total) { hi = b; break; }
        }
        if (lo < 0 || hi < 0) return 0.0f;
        return (float) (binLufs (hi) - binLufs (lo));
    }

    void designKWeighting (double fs)
    {
        // stage 1: high shelf
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            BiquadCoeffs c;
            c.b0 = (Vh + Vb * K / Q + K * K) / a0;
            c.b1 = 2.0 * (K * K - Vh) / a0;
            c.b2 = (Vh - Vb * K / Q + K * K) / a0;
            c.a1 = 2.0 * (K * K - 1.0) / a0;
            c.a2 = (1.0 - K / Q + K * K) / a0;
            k1[0].c = k1[1].c = c;
        }
        // stage 2: high pass
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (kPi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            BiquadCoeffs c;
            c.b0 = 1.0; c.b1 = -2.0; c.b2 = 1.0;
            c.a1 = 2.0 * (K * K - 1.0) / a0;
            c.a2 = (1.0 - K / Q + K * K) / a0;
            k2[0].c = k2[1].c = c;
        }
    }

    double sampleRate = 44100.0;
    Biquad k1[2], k2[2];
    TruePeakDetector tp;
    int blockLen = 4410, blockCount = 0, blocksSeen = 0, ringPos = 0;
    double blockSum = 0.0;
    double ring[30] {};
    float tpRing[30] {};
    float blockTp = 0.0f, tpAll = 0.0f;
    std::array<uint32_t, numBins> histM {}, histS {};
    std::array<double, numBins> binEnergy {};
};
} // namespace mateo
