#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

namespace mateo
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

/** One-pole smoothing coefficient for a time constant in ms. */
inline float timeCoef (float ms, double fs) noexcept
{
    const double samples = std::max (1.0, (double) ms * 0.001 * fs);
    return (float) std::exp (-1.0 / samples);
}

//==============================================================================
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    /** Magnitude response in dB at a frequency. */
    double magnitudeDb (double freq, double fs) const noexcept
    {
        const double w = 2.0 * kPi * freq / fs;
        const double c1 = std::cos (w), s1 = std::sin (w);
        const double c2 = std::cos (2.0 * w), s2 = std::sin (2.0 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        const double num = nr * nr + ni * ni, den = dr * dr + di * di;
        return 10.0 * std::log10 (std::max (num, 1.0e-30) / std::max (den, 1.0e-30));
    }

    static double clampFreq (double f, double fs) noexcept { return juce::jlimit (5.0, fs * 0.49, f); }

    static BiquadCoeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2) noexcept
    {
        BiquadCoeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    static BiquadCoeffs peak (double fs, double f, double q, double gainDb) noexcept
    {
        f = clampFreq (f, fs);
        const double A = std::pow (10.0, gainDb / 40.0), w0 = 2.0 * kPi * f / fs;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * std::max (q, 0.025));
        return normalise (1.0 + alpha * A, -2.0 * cw, 1.0 - alpha * A, 1.0 + alpha / A, -2.0 * cw, 1.0 - alpha / A);
    }

    static BiquadCoeffs lowShelf (double fs, double f, double q, double gainDb) noexcept
    {
        f = clampFreq (f, fs);
        const double A = std::pow (10.0, gainDb / 40.0), w0 = 2.0 * kPi * f / fs;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * std::max (q, 0.025)), sa = 2.0 * std::sqrt (A) * alpha;
        return normalise (A * ((A + 1) - (A - 1) * cw + sa),
                          2.0 * A * ((A - 1) - (A + 1) * cw),
                          A * ((A + 1) - (A - 1) * cw - sa),
                          (A + 1) + (A - 1) * cw + sa,
                          -2.0 * ((A - 1) + (A + 1) * cw),
                          (A + 1) + (A - 1) * cw - sa);
    }

    static BiquadCoeffs highShelf (double fs, double f, double q, double gainDb) noexcept
    {
        f = clampFreq (f, fs);
        const double A = std::pow (10.0, gainDb / 40.0), w0 = 2.0 * kPi * f / fs;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * std::max (q, 0.025)), sa = 2.0 * std::sqrt (A) * alpha;
        return normalise (A * ((A + 1) + (A - 1) * cw + sa),
                          -2.0 * A * ((A - 1) + (A + 1) * cw),
                          A * ((A + 1) + (A - 1) * cw - sa),
                          (A + 1) - (A - 1) * cw + sa,
                          2.0 * ((A - 1) - (A + 1) * cw),
                          (A + 1) - (A - 1) * cw - sa);
    }

    static BiquadCoeffs lowPass (double fs, double f, double q) noexcept
    {
        f = clampFreq (f, fs);
        const double w0 = 2.0 * kPi * f / fs, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        return normalise ((1 - cw) * 0.5, 1 - cw, (1 - cw) * 0.5, 1 + alpha, -2 * cw, 1 - alpha);
    }

    static BiquadCoeffs highPass (double fs, double f, double q) noexcept
    {
        f = clampFreq (f, fs);
        const double w0 = 2.0 * kPi * f / fs, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        return normalise ((1 + cw) * 0.5, -(1 + cw), (1 + cw) * 0.5, 1 + alpha, -2 * cw, 1 - alpha);
    }
};

/** Stereo transposed direct form II biquad (double state). */
struct Biquad
{
    BiquadCoeffs c;
    double s1[2] { 0.0, 0.0 }, s2[2] { 0.0, 0.0 };

    void reset() noexcept { s1[0] = s1[1] = s2[0] = s2[1] = 0.0; }

    inline float process (float x, int ch) noexcept
    {
        const double y = c.b0 * x + s1[ch];
        s1[ch] = c.b1 * x - c.a1 * y + s2[ch];
        s2[ch] = c.b2 * x - c.a2 * y;
        return (float) y;
    }
};

//==============================================================================
/** Power-of-two circular delay line with fractional reads. */
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 8) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }

    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }

    /** d = 0 returns the most recently pushed sample. */
    inline float readInt (int d) const noexcept { return buf[(size_t) ((w - 1 - d) & mask)]; }

    inline float readLinear (float d) const noexcept
    {
        d = std::max (0.0f, d);
        const int di = (int) d;
        const float f = d - (float) di;
        const float a = readInt (di), b = readInt (di + 1);
        return a + (b - a) * f;
    }

    /** Hermite interpolation, d >= 1. */
    inline float readHermite (float d) const noexcept
    {
        d = std::max (1.0f, d);
        const int di = (int) d;
        const float f = d - (float) di;
        const float xm1 = readInt (di - 1), x0 = readInt (di), x1 = readInt (di + 1), x2 = readInt (di + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};

//==============================================================================
/** Lock-free single producer / single consumer frame FIFO (audio -> GUI). */
template <int Channels>
class FrameFifo
{
public:
    void setSize (int frames)
    {
        fifo.setTotalSize (frames);
        data.assign ((size_t) (frames * Channels), 0.0f);
    }

    void push (const float* const* ch, int n) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (n, s1, n1, s2, n2);
        for (int c = 0; c < Channels; ++c)
        {
            for (int i = 0; i < n1; ++i) data[(size_t) ((s1 + i) * Channels + c)] = ch[c][i];
            for (int i = 0; i < n2; ++i) data[(size_t) ((s2 + i) * Channels + c)] = ch[c][n1 + i];
        }
        fifo.finishedWrite (n1 + n2);
    }

    /** Pulls up to maxFrames interleaved frames. Returns count. */
    int pull (float* dest, int maxFrames) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (maxFrames, s1, n1, s2, n2);
        std::copy (data.begin() + s1 * Channels, data.begin() + (s1 + n1) * Channels, dest);
        std::copy (data.begin() + s2 * Channels, data.begin() + (s2 + n2) * Channels, dest + n1 * Channels);
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

private:
    juce::AbstractFifo fifo { 16 };
    std::vector<float> data;
};

//==============================================================================
/** 4x polyphase interpolator used to estimate inter-sample (true) peaks. */
class TruePeakDetector
{
public:
    static constexpr int taps = 12;
    static constexpr int latency = 6;

    TruePeakDetector()
    {
        const int N = taps * 4;
        double sum = 0.0;
        double h[taps * 4];
        for (int k = 0; k < N; ++k)
        {
            const double t = ((double) k - (N - 1) * 0.5) / 4.0;
            const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (kPi * t) / (kPi * t);
            const double win = 0.42 - 0.5 * std::cos (2.0 * kPi * k / (N - 1)) + 0.08 * std::cos (4.0 * kPi * k / (N - 1));
            h[k] = sinc * win;
            sum += h[k];
        }
        for (int k = 0; k < N; ++k)
            coeffs[k % 4][k / 4] = (float) (h[k] * 4.0 / sum);
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : hist) std::fill (std::begin (c), std::end (c), 0.0f);
        pos[0] = pos[1] = 0;
    }

    inline float process (float x, int ch) noexcept
    {
        int& p = pos[ch];
        hist[ch][p] = x;
        hist[ch][p + taps] = x;
        const float* h = &hist[ch][p + 1]; // oldest .. newest
        float best = 0.0f;
        for (int ph = 0; ph < 4; ++ph)
        {
            float acc = 0.0f;
            for (int k = 0; k < taps; ++k)
                acc += coeffs[ph][k] * h[taps - 1 - k];
            best = std::max (best, std::abs (acc));
        }
        p = (p + 1) % taps;
        return std::max (best, std::abs (x));
    }

private:
    float coeffs[4][taps] {};
    float hist[2][taps * 2] {};
    int pos[2] { 0, 0 };
};

//==============================================================================
/** Feed-forward compressor gain computer (soft knee). Returns gain reduction in dB (>= 0). */
inline float compressorGR (float inDb, float threshDb, float ratio, float kneeDb) noexcept
{
    const float over = inDb - threshDb;
    const float slope = 1.0f / std::max (1.0f, ratio) - 1.0f; // negative
    if (kneeDb > 0.0f && 2.0f * std::abs (over) <= kneeDb)
    {
        const float t = over + kneeDb * 0.5f;
        return -slope * t * t / (2.0f * kneeDb);
    }
    if (over <= 0.0f) return 0.0f;
    return -slope * over;
}

} // namespace mateo
