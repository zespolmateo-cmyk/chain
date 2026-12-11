#pragma once
#include "Widgets.h"
#include <juce_dsp/juce_dsp.h>

class MateoAudioProcessor;

namespace mateo::ui
{
/** Spectrum of the plugin output, shared by the analyzer and the EQ graph. */
class SpectrumData
{
public:
    static constexpr int order = 12;
    static constexpr int size = 1 << order;

    explicit SpectrumData (MateoAudioProcessor& p);
    void update();
    float dbAt (float freq) const;
    double getSampleRate() const;

private:
    MateoAudioProcessor& proc;
    juce::dsp::FFT fft { order };
    juce::dsp::WindowingFunction<float> window { (size_t) size, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> ring, fftBuf, smooth, pullBuf;
    int ringPos = 0, fresh = 0;
};

/** Base for the dark inset displays. */
class Display : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    virtual void paintContent (juce::Graphics& g, juce::Rectangle<float> r) = 0;
    virtual void tick() { repaint(); }
    void setLabel (const juce::String& t) { title = t; }

protected:
    juce::String title;
};

float freqToX (float f, juce::Rectangle<float> r);
float xToFreq (float x, juce::Rectangle<float> r);
void drawFreqGrid (juce::Graphics& g, juce::Rectangle<float> r, bool labels);

//==============================================================================
class HeatCurve : public Display
{
public:
    explicit HeatCurve (APVTS& s) : apvts (s) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
};

class EqGraph : public Display
{
public:
    EqGraph (APVTS& s, MateoAudioProcessor& p, SpectrumData& d);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void setSelectedBand (int b) { selected = b; repaint(); }
    std::function<void (int)> onBandSelected;
    bool compact = false;

private:
    juce::Rectangle<float> plotArea() const;
    juce::Point<float> nodePosition (int node, juce::Rectangle<float> r) const;
    int hitNode (juce::Point<float> p) const;
    void setParam (const juce::String& id, float v);
    float getParam (const juce::String& id) const;
    float dbToY (float db, juce::Rectangle<float> r) const { return r.getCentreY() - db / 20.0f * r.getHeight() * 0.5f; }

    APVTS& apvts;
    MateoAudioProcessor& proc;
    SpectrumData& spectrum;
    int selected = 0, dragging = -1;
    juce::Array<juce::RangedAudioParameter*> gesture;
};

class GrHistory : public Display
{
public:
    GrHistory (std::function<float()> source, float rangeDb);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    void tick() override;
private:
    std::function<float()> source;
    float range;
    std::vector<float> history;
    int pos = 0;
};

class CompCurve : public Display
{
public:
    CompCurve (APVTS& s, std::function<float()> grSource) : apvts (s), gr (std::move (grSource)) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
    std::function<float()> gr;
};

class MultiDisplay : public Display
{
public:
    MultiDisplay (APVTS& s, MateoAudioProcessor& p) : apvts (s), proc (p) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (8.0f, 6.0f).withTrimmedBottom (14.0f); }
    int hitHandle (float x) const;
    APVTS& apvts;
    MateoAudioProcessor& proc;
    int dragging = -1;
};

class MiniBandCurve : public Display
{
public:
    MiniBandCurve (APVTS& s, MateoAudioProcessor& p, int band) : apvts (s), proc (p), index (band) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
    MateoAudioProcessor& proc;
    int index;
};

class MotionView : public Display
{
public:
    MotionView (APVTS& s, MateoAudioProcessor& p) : apvts (s), proc (p) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
    MateoAudioProcessor& proc;
};

class EchoView : public Display
{
public:
    EchoView (APVTS& s, MateoAudioProcessor& p) : apvts (s), proc (p) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
    MateoAudioProcessor& proc;
};

class SpaceView : public Display
{
public:
    explicit SpaceView (APVTS& s) : apvts (s) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
};

class Goniometer : public Display
{
public:
    explicit Goniometer (MateoAudioProcessor& p);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    void tick() override;
private:
    MateoAudioProcessor& proc;
    std::vector<float> pull, points;
    int writePos = 0;
    float corr = 1.0f;
};

class ImageBands : public Display
{
public:
    explicit ImageBands (APVTS& s) : apvts (s) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& apvts;
};

class FinishView : public Display
{
public:
    FinishView (APVTS& s, MateoAudioProcessor& p);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    void tick() override;
private:
    APVTS& apvts;
    MateoAudioProcessor& proc;
    std::vector<float> gr, lvl;
    int pos = 0;
};

class SpectrumView : public Display
{
public:
    SpectrumView (MateoAudioProcessor& p, SpectrumData& d) : proc (p), data (d) {}
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    bool bars = false;
private:
    MateoAudioProcessor& proc;
    SpectrumData& data;
    std::array<float, 31> barHold {};
};
} // namespace mateo::ui
