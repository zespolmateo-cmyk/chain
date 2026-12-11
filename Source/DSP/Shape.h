#pragma once
#include "Common.h"

namespace mateo
{
/** SHAPE: 5-band parametric EQ with HPF/LPF (12/24 dB), AIR and SUB. */
class Shape
{
public:
    enum BandType { lowShelf = 0, bell, highShelf };
    static constexpr int numBands = 5;
    static constexpr int numFilters = numBands + 2 + 2 + 2; // bands, HPF x2, LPF x2, air, sub

    struct Band { bool on = true; int type = bell; float freq = 1000.0f, gain = 0.0f, q = 0.707f; };

    struct Params
    {
        Band bands[numBands];
        bool hpfOn = false; float hpfFreq = 30.0f;    int hpfSlope = 0; // 0 = 12 dB, 1 = 24 dB
        bool lpfOn = false; float lpfFreq = 18000.0f; int lpfSlope = 0;
        float air = 0.0f, sub = 0.0f; // 0..1
    };

    struct Design
    {
        std::array<BiquadCoeffs, numFilters> c;
        std::array<bool, numFilters> active {};
    };

    static Design design (const Params& p, double fs)
    {
        Design d;
        for (int b = 0; b < numBands; ++b)
        {
            const auto& band = p.bands[b];
            d.active[(size_t) b] = band.on && std::abs (band.gain) > 0.01f;
            if (! d.active[(size_t) b]) continue;
            switch (band.type)
            {
                case lowShelf:  d.c[(size_t) b] = BiquadCoeffs::lowShelf  (fs, band.freq, band.q, band.gain); break;
                case highShelf: d.c[(size_t) b] = BiquadCoeffs::highShelf (fs, band.freq, band.q, band.gain); break;
                default:        d.c[(size_t) b] = BiquadCoeffs::peak      (fs, band.freq, band.q, band.gain); break;
            }
        }

        const int hp = numBands, lp = numBands + 2, air = numBands + 4, sub = numBands + 5;
        if (p.hpfOn)
        {
            if (p.hpfSlope == 0) { d.c[hp] = BiquadCoeffs::highPass (fs, p.hpfFreq, 0.7071); d.active[hp] = true; }
            else
            {
                d.c[hp] = BiquadCoeffs::highPass (fs, p.hpfFreq, 0.5412);     d.active[hp] = true;
                d.c[hp + 1] = BiquadCoeffs::highPass (fs, p.hpfFreq, 1.3066); d.active[hp + 1] = true;
            }
        }
        if (p.lpfOn)
        {
            if (p.lpfSlope == 0) { d.c[lp] = BiquadCoeffs::lowPass (fs, p.lpfFreq, 0.7071); d.active[lp] = true; }
            else
            {
                d.c[lp] = BiquadCoeffs::lowPass (fs, p.lpfFreq, 0.5412);     d.active[lp] = true;
                d.c[lp + 1] = BiquadCoeffs::lowPass (fs, p.lpfFreq, 1.3066); d.active[lp + 1] = true;
            }
        }
        if (p.air > 0.001f) { d.c[air] = BiquadCoeffs::highShelf (fs, 14000.0, 0.5, p.air * 8.0); d.active[air] = true; }
        if (p.sub > 0.001f) { d.c[sub] = BiquadCoeffs::peak (fs, 45.0, 1.1, p.sub * 6.0); d.active[sub] = true; }
        return d;
    }

    static double responseDb (const Design& d, double freq, double fs)
    {
        double sum = 0.0;
        for (size_t i = 0; i < d.c.size(); ++i)
            if (d.active[i]) sum += d.c[i].magnitudeDb (freq, fs);
        return sum;
    }

    void prepare (double fs) { sampleRate = fs; reset(); }
    void reset() { for (auto& f : filters) f.reset(); }

    void process (juce::AudioBuffer<float>& buf, int n, const Params& p)
    {
        const auto d = design (p, sampleRate);
        for (size_t f = 0; f < filters.size(); ++f)
        {
            if (! d.active[f])
            {
                if (wasActive[f]) filters[f].reset();
                wasActive[f] = false;
                continue;
            }
            filters[f].c = d.c[f];
            wasActive[f] = true;
            for (int c = 0; c < 2; ++c)
            {
                float* x = buf.getWritePointer (c);
                for (int i = 0; i < n; ++i) x[i] = filters[f].process (x[i], c);
            }
        }
    }

private:
    double sampleRate = 44100.0;
    std::array<Biquad, numFilters> filters;
    std::array<bool, numFilters> wasActive {};
};
} // namespace mateo
