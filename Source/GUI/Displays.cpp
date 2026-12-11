#include "Displays.h"
#include "../PluginProcessor.h"

namespace mateo::ui
{
namespace
{
    float param (APVTS& s, const char* id) { return s.getRawParameterValue (id)->load(); }
    float param (APVTS& s, const juce::String& id) { return s.getRawParameterValue (id)->load(); }

    void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w)
    {
        g.setColour (c.withAlpha (0.18f));
        g.strokePath (p, juce::PathStrokeType (w + 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void smallText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j,
                    juce::Colour c = colours::textDim, float size = 10.0f, bool bold = false)
    {
        g.setFont (font (size, bold));
        g.setColour (c);
        g.drawText (t, r, j, false);
    }
} // namespace

//==============================================================================
SpectrumData::SpectrumData (MateoAudioProcessor& p) : proc (p)
{
    ring.assign ((size_t) size, 0.0f);
    fftBuf.assign ((size_t) size * 2, 0.0f);
    smooth.assign ((size_t) size / 2, -120.0f);
    pullBuf.assign (32768, 0.0f);
}

double SpectrumData::getSampleRate() const { return std::max (8000.0, proc.getCurrentSampleRate()); }

void SpectrumData::update()
{
    const int n = proc.analyzerFifo.pull (pullBuf.data(), (int) pullBuf.size());
    for (int i = 0; i < n; ++i)
    {
        ring[(size_t) ringPos] = pullBuf[(size_t) i];
        ringPos = (ringPos + 1) % size;
    }
    fresh += n;
    if (fresh < size / 4)
    {
        if (n == 0) for (auto& v : smooth) v = std::max (-120.0f, v - 0.6f);
        return;
    }
    fresh = 0;

    for (int i = 0; i < size; ++i) fftBuf[(size_t) i] = ring[(size_t) ((ringPos + i) % size)];
    std::fill (fftBuf.begin() + size, fftBuf.end(), 0.0f);
    window.multiplyWithWindowingTable (fftBuf.data(), (size_t) size);
    fft.performFrequencyOnlyForwardTransform (fftBuf.data(), true);

    const double fs = getSampleRate();
    const float norm = (float) size * 0.25f;
    for (int b = 1; b < size / 2; ++b)
    {
        const float f = (float) (b * fs / size);
        float db = 20.0f * std::log10 (std::max (fftBuf[(size_t) b] / norm, 1.0e-7f));
        db += 3.0f * std::log2 (std::max (f, 10.0f) / 1000.0f); // pink-ish tilt: a balanced mix looks flat
        auto& s = smooth[(size_t) b];
        s = db > s ? s + 0.6f * (db - s) : s + 0.25f * (db - s);
    }
}

float SpectrumData::dbAt (float freq) const
{
    const double fs = getSampleRate();
    const float bin = (float) (freq * size / fs);
    const int b0 = juce::jlimit (1, size / 2 - 2, (int) bin);
    const float t = juce::jlimit (0.0f, 1.0f, bin - (float) b0);
    // average neighbouring bins at high frequencies to keep the curve calm
    const int spread = juce::jlimit (0, 24, (int) (bin * 0.04f));
    if (spread > 1)
    {
        float e = 0.0f; int c = 0;
        for (int k = std::max (1, b0 - spread); k <= std::min (size / 2 - 1, b0 + spread); ++k)
        {
            e += std::pow (10.0f, smooth[(size_t) k] * 0.1f);
            ++c;
        }
        return 10.0f * std::log10 (std::max (e / (float) c, 1.0e-12f));
    }
    return smooth[(size_t) b0] + t * (smooth[(size_t) b0 + 1] - smooth[(size_t) b0]);
}

//==============================================================================
void Display::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawInset (g, r);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (getLocalBounds().reduced (2));
        paintContent (g, r.reduced (6.0f));
    }
    if (title.isNotEmpty())
    {
        g.setFont (font (9.5f, true).withExtraKerningFactor (0.12f));
        g.setColour (colours::textFaint);
        g.drawText (title, getLocalBounds().reduced (9, 6), juce::Justification::topLeft, false);
    }
}

float freqToX (float f, juce::Rectangle<float> r)
{
    return r.getX() + r.getWidth() * std::log (std::max (f, 1.0f) / 20.0f) / std::log (1000.0f);
}

float xToFreq (float x, juce::Rectangle<float> r)
{
    return 20.0f * std::pow (1000.0f, (x - r.getX()) / r.getWidth());
}

void drawFreqGrid (juce::Graphics& g, juce::Rectangle<float> r, bool labels)
{
    static const float freqs[] = { 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                                   1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
    for (float f : freqs)
    {
        const bool major = f == 100.0f || f == 1000.0f || f == 10000.0f;
        g.setColour (major ? colours::line.withAlpha (0.8f) : colours::lineSoft.withAlpha (0.7f));
        g.drawVerticalLine ((int) freqToX (f, r), r.getY(), r.getBottom());
    }
    if (! labels) return;
    static const float lf[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    static const char* ln[] = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
    g.setFont (font (9.0f));
    g.setColour (colours::textFaint);
    for (int i = 0; i < 8; ++i)
        g.drawText (ln[i], juce::Rectangle<float> (freqToX (lf[i], r) - 16.0f, r.getBottom() + 1.0f, 32.0f, 12.0f), juce::Justification::centred, false);
}

//==============================================================================
void HeatCurve::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int type = (int) param (apvts, "heat_type");
    const float drive = param (apvts, "heat_drive") * 0.01f;
    const bool on = param (apvts, "heat_on") > 0.5f;
    const auto col = on ? colours::redHot : colours::textFaint;

    r.removeFromTop (12.0f);
    auto left = r.removeFromLeft (std::min (r.getHeight(), r.getWidth() * 0.52f)).reduced (4.0f);
    r.removeFromLeft (10.0f);
    auto right = r.reduced (4.0f);

    // transfer curve
    g.setColour (colours::lineSoft);
    for (int i = 1; i < 4; ++i)
    {
        g.drawVerticalLine ((int) (left.getX() + left.getWidth() * i / 4.0f), left.getY(), left.getBottom());
        g.drawHorizontalLine ((int) (left.getY() + left.getHeight() * i / 4.0f), left.getX(), left.getRight());
    }
    g.setColour (colours::line);
    g.drawLine (left.getX(), left.getBottom(), left.getRight(), left.getY(), 1.0f);

    juce::Path curve;
    const int steps = 120;
    for (int i = 0; i <= steps; ++i)
    {
        const float x = -1.25f + 2.5f * (float) i / steps;
        const float y = Heat::curve (type, drive, x);
        const float px = left.getX() + (x + 1.25f) / 2.5f * left.getWidth();
        const float py = left.getBottom() - juce::jlimit (0.0f, 1.0f, (y + 1.25f) / 2.5f) * left.getHeight();
        if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
    }
    glowStroke (g, curve, col, 2.2f);
    smallText (g, "IN", left.removeFromBottom (12.0f), juce::Justification::centredRight, colours::textFaint, 9.0f);

    // one sine cycle in and out
    const float cy = right.getCentreY(), amp = right.getHeight() * 0.40f;
    juce::Path in, out;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / steps;
        const float s = 0.9f * std::sin (t * juce::MathConstants<float>::twoPi);
        const float px = right.getX() + t * right.getWidth();
        const float o = Heat::curve (type, drive, s);
        if (i == 0) { in.startNewSubPath (px, cy - s * amp); out.startNewSubPath (px, cy - o * amp); }
        else        { in.lineTo (px, cy - s * amp);          out.lineTo (px, cy - o * amp); }
    }
    g.setColour (colours::lineSoft);
    g.drawHorizontalLine ((int) cy, right.getX(), right.getRight());
    g.setColour (colours::textFaint);
    g.strokePath (in, juce::PathStrokeType (1.2f));
    glowStroke (g, out, col, 2.0f);
    smallText (g, juce::String ("DRIVE ") + juce::String ((int) std::round (drive * 100.0f)) + "%",
               right.removeFromBottom (14.0f), juce::Justification::centredRight, colours::textDim, 9.5f, true);
}

//==============================================================================
EqGraph::EqGraph (APVTS& s, MateoAudioProcessor& p, SpectrumData& d) : apvts (s), proc (p), spectrum (d) {}

juce::Rectangle<float> EqGraph::plotArea() const
{
    return getLocalBounds().toFloat().reduced (8.0f, 8.0f).withTrimmedBottom (12.0f);
}

float EqGraph::getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

void EqGraph::setParam (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

juce::Point<float> EqGraph::nodePosition (int node, juce::Rectangle<float> r) const
{
    if (node < 5)
    {
        const juce::String p = "eq_b" + juce::String (node + 1) + "_";
        return { freqToX (getParam (p + "freq"), r), dbToY (getParam (p + "gain"), r) };
    }
    const float f = node == 5 ? getParam ("eq_hpf_freq") : getParam ("eq_lpf_freq");
    return { freqToX (f, r), dbToY (0.0f, r) };
}

int EqGraph::hitNode (juce::Point<float> p) const
{
    const auto r = plotArea();
    int best = -1; float bestD = 14.0f;
    for (int n = 0; n < 7; ++n)
    {
        const float d = nodePosition (n, r).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = n; }
    }
    return best;
}

void EqGraph::paintContent (juce::Graphics& g, juce::Rectangle<float>)
{
    const auto r = plotArea();
    const bool on = getParam ("eq_on") > 0.5f;
    const double fs = spectrum.getSampleRate();

    drawFreqGrid (g, r, true);
    for (float db : { -18.0f, -12.0f, -6.0f, 6.0f, 12.0f, 18.0f })
    {
        g.setColour (colours::lineSoft.withAlpha (0.8f));
        g.drawHorizontalLine ((int) dbToY (db, r), r.getX(), r.getRight());
        if (! compact)
            smallText (g, (db > 0 ? "+" : "") + juce::String ((int) db), { r.getRight() - 24.0f, dbToY (db, r) - 6.0f, 22.0f, 12.0f },
                       juce::Justification::centredRight, colours::textFaint, 8.5f);
    }
    g.setColour (colours::line);
    g.drawHorizontalLine ((int) dbToY (0.0f, r), r.getX(), r.getRight());

    // analyzer underlay
    {
        juce::Path sp;
        sp.startNewSubPath (r.getX(), r.getBottom());
        for (float x = r.getX(); x <= r.getRight(); x += 2.0f)
        {
            const float db = spectrum.dbAt (xToFreq (x, r));
            const float y = r.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f) * r.getHeight();
            sp.lineTo (x, y);
        }
        sp.lineTo (r.getRight(), r.getBottom());
        sp.closeSubPath();
        g.setColour (juce::Colour (0xff6b5458).withAlpha (0.28f));
        g.fillPath (sp);
    }

    // response
    Shape::Params p;
    for (int b = 0; b < 5; ++b)
    {
        const juce::String id = "eq_b" + juce::String (b + 1) + "_";
        p.bands[b].on = getParam (id + "on") > 0.5f;
        p.bands[b].type = (int) getParam (id + "type");
        p.bands[b].freq = getParam (id + "freq");
        p.bands[b].gain = getParam (id + "gain");
        p.bands[b].q = getParam (id + "q");
    }
    p.hpfOn = getParam ("eq_hpf_on") > 0.5f; p.hpfFreq = getParam ("eq_hpf_freq"); p.hpfSlope = (int) getParam ("eq_hpf_slope");
    p.lpfOn = getParam ("eq_lpf_on") > 0.5f; p.lpfFreq = getParam ("eq_lpf_freq"); p.lpfSlope = (int) getParam ("eq_lpf_slope");
    p.air = getParam ("eq_air") * 0.01f; p.sub = getParam ("eq_sub") * 0.01f;
    const auto design = Shape::design (p, fs);

    // selected band contribution
    if (selected >= 0 && selected < 5 && design.active[(size_t) selected])
    {
        juce::Path bp;
        bp.startNewSubPath (r.getX(), dbToY (0.0f, r));
        for (float x = r.getX(); x <= r.getRight(); x += 2.0f)
            bp.lineTo (x, dbToY ((float) design.c[(size_t) selected].magnitudeDb (xToFreq (x, r), fs), r));
        bp.lineTo (r.getRight(), dbToY (0.0f, r));
        bp.closeSubPath();
        g.setColour (colours::red.withAlpha (0.16f));
        g.fillPath (bp);
    }

    juce::Path resp;
    for (float x = r.getX(); x <= r.getRight(); x += 1.5f)
    {
        const float db = juce::jlimit (-24.0f, 24.0f, (float) Shape::responseDb (design, xToFreq (x, r), fs));
        const float y = dbToY (db, r);
        if (x == r.getX()) resp.startNewSubPath (x, y); else resp.lineTo (x, y);
    }
    glowStroke (g, resp, on ? colours::redHot : colours::textFaint, 2.2f);

    // nodes
    static const char* labels[7] = { "1", "2", "3", "4", "5", "H", "L" };
    for (int n = 0; n < 7; ++n)
    {
        const auto c = nodePosition (n, r);
        bool active = n < 5 ? p.bands[n].on : (n == 5 ? p.hpfOn : p.lpfOn);
        const float rad = n == selected ? 9.0f : 7.5f;
        auto circle = juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (c);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (circle.expanded (1.5f));
        g.setColour (n == selected ? colours::red : (active ? juce::Colour (0xff3d2b30) : juce::Colour (0xff221a1c)));
        g.fillEllipse (circle);
        g.setColour (active ? colours::redHot : colours::textFaint);
        g.drawEllipse (circle, 1.4f);
        g.setFont (font (10.0f, true));
        g.setColour (active || n == selected ? juce::Colours::white : colours::textFaint);
        g.drawText (labels[n], circle, juce::Justification::centred, false);
    }
}

void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    dragging = hitNode (e.position);
    if (dragging < 0) return;
    if (dragging < 5)
    {
        selected = dragging;
        if (onBandSelected) onBandSelected (selected);
    }
    gesture.clear();
    juce::StringArray ids;
    if (dragging < 5) { const juce::String p = "eq_b" + juce::String (dragging + 1) + "_"; ids.add (p + "freq"); ids.add (p + "gain"); }
    else ids.add (dragging == 5 ? "eq_hpf_freq" : "eq_lpf_freq");
    for (auto& id : ids)
        if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); gesture.add (prm); }
    repaint();
}

void EqGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto r = plotArea();
    const float f = juce::jlimit (20.0f, 20000.0f, xToFreq (e.position.x, r));
    if (dragging < 5)
    {
        const juce::String p = "eq_b" + juce::String (dragging + 1) + "_";
        const float db = juce::jlimit (-18.0f, 18.0f, (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f) * 20.0f);
        setParam (p + "freq", f);
        setParam (p + "gain", e.mods.isShiftDown() ? getParam (p + "gain") : db);
    }
    else setParam (dragging == 5 ? "eq_hpf_freq" : "eq_lpf_freq", f);
}

void EqGraph::mouseUp (const juce::MouseEvent&)
{
    for (auto* p : gesture) p->endChangeGesture();
    gesture.clear();
    dragging = -1;
}

void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = hitNode (e.position);
    if (n >= 0 && n < 5)
        if (auto* p = apvts.getParameter ("eq_b" + juce::String (n + 1) + "_gain"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
            p->endChangeGesture();
        }
}

void EqGraph::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (selected < 0 || selected >= 5) return;
    if (auto* p = apvts.getParameter ("eq_b" + juce::String (selected + 1) + "_q"))
    {
        const float q = getParam ("eq_b" + juce::String (selected + 1) + "_q");
        const float nq = juce::jlimit (0.1f, 10.0f, q * (1.0f + w.deltaY * 0.6f));
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (nq));
        p->endChangeGesture();
    }
}

//==============================================================================
GrHistory::GrHistory (std::function<float()> s, float rangeDb) : source (std::move (s)), range (rangeDb)
{
    history.assign (300, 0.0f);
}

void GrHistory::tick()
{
    history[(size_t) pos] = source ? source() : 0.0f;
    pos = (pos + 1) % (int) history.size();
    repaint();
}

void GrHistory::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    r.removeFromTop (12.0f);
    for (float db : { 3.0f, 6.0f, 12.0f, 18.0f })
    {
        if (db > range) continue;
        const float y = r.getY() + db / range * r.getHeight();
        g.setColour (colours::lineSoft);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        smallText (g, "-" + juce::String ((int) db), { r.getX(), y - 11.0f, 30.0f, 10.0f }, juce::Justification::centredLeft, colours::textFaint, 8.5f);
    }

    const int n = (int) history.size();
    juce::Path area, line;
    area.startNewSubPath (r.getX(), r.getY());
    for (int i = 0; i < n; ++i)
    {
        const float v = juce::jlimit (0.0f, range, history[(size_t) ((pos + i) % n)]);
        const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
        const float y = r.getY() + v / range * r.getHeight();
        area.lineTo (x, y);
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    area.lineTo (r.getRight(), r.getY());
    area.closeSubPath();
    g.setGradientFill (juce::ColourGradient (colours::red.withAlpha (0.55f), r.getX(), r.getY(), colours::red.withAlpha (0.05f), r.getX(), r.getBottom(), false));
    g.fillPath (area);
    g.setColour (colours::redHot);
    g.strokePath (line, juce::PathStrokeType (1.5f));

    const float now = history[(size_t) ((pos - 1 + n) % n)];
    smallText (g, "-" + juce::String (now, 1) + " dB", r.removeFromTop (14.0f).translated (0.0f, -12.0f),
               juce::Justification::topRight, colours::text, 11.0f, true);
}

//==============================================================================
void CompCurve::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    r.removeFromTop (12.0f);
    auto a = r.withSizeKeepingCentre (std::min (r.getWidth(), r.getHeight()), std::min (r.getWidth(), r.getHeight()));
    const float th = param (apvts, "comp_thresh");
    Glue::Params p;
    p.ratio = param (apvts, "comp_ratio");
    p.limit = param (apvts, "comp_limit") > 0.5f;
    const float ratio = Glue::effectiveRatio (p), knee = Glue::knee (p);
    auto toX = [&] (float db) { return a.getX() + (db + 60.0f) / 60.0f * a.getWidth(); };
    auto toY = [&] (float db) { return a.getBottom() - (db + 60.0f) / 60.0f * a.getHeight(); };

    g.setColour (colours::lineSoft);
    for (float db = -48.0f; db < 0.0f; db += 12.0f)
    {
        g.drawVerticalLine ((int) toX (db), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) toY (db), a.getX(), a.getRight());
    }
    g.setColour (colours::line);
    g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 1.0f);

    juce::Path c;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = -60.0f + 60.0f * (float) i / 120.0f;
        const float out = in - compressorGR (in, th, ratio, knee);
        if (i == 0) c.startNewSubPath (toX (in), toY (out)); else c.lineTo (toX (in), toY (out));
    }
    glowStroke (g, c, param (apvts, "comp_on") > 0.5f ? colours::redHot : colours::textFaint, 2.0f);

    g.setColour (colours::amber.withAlpha (0.6f));
    const float tx = toX (th);
    for (float y = a.getY(); y < a.getBottom(); y += 6.0f) g.drawVerticalLine ((int) tx, y, std::min (y + 3.0f, a.getBottom()));

    const float grNow = gr ? gr() : 0.0f;
    if (grNow > 0.05f)
    {
        const float in = juce::jlimit (-60.0f, 0.0f, th + grNow / std::max (0.01f, 1.0f - 1.0f / ratio));
        const float out = in - grNow;
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ toX (in), toY (out) }));
    }
    smallText (g, p.limit ? "BRICK" : juce::String (ratio, 1) + ":1", a.reduced (4.0f), juce::Justification::bottomRight, colours::textDim, 10.0f, true);
}

//==============================================================================
int MultiDisplay::hitHandle (float x) const
{
    const auto r = plotArea();
    for (int k = 0; k < 5; ++k)
    {
        const float hx = freqToX (apvts.getRawParameterValue ("mb_x" + juce::String (k + 1))->load(), r);
        if (std::abs (hx - x) < 7.0f) return k;
    }
    return -1;
}

void MultiDisplay::paintContent (juce::Graphics& g, juce::Rectangle<float>)
{
    const auto r = plotArea();
    const bool on = param (apvts, "mb_on") > 0.5f;
    float x[5];
    for (int k = 0; k < 5; ++k) x[k] = param (apvts, "mb_x" + juce::String (k + 1));
    Multi6::sanitise (x, std::max (44100.0, proc.getCurrentSampleRate()));

    static const char* names[6] = { "LOW", "LO-MID", "MID", "HI-MID", "HIGH", "AIR" };
    drawFreqGrid (g, r, false);

    for (int b = 0; b < 6; ++b)
    {
        const float x0 = b == 0 ? r.getX() : freqToX (x[b - 1], r);
        const float x1 = b == 5 ? r.getRight() : freqToX (x[b], r);
        auto region = juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight());
        g.setColour ((b % 2 == 0 ? juce::Colour (0xff2a1a1e) : juce::Colour (0xff1e1417)).withAlpha (0.65f));
        g.fillRect (region);

        const bool solo = param (apvts, "mb_b" + juce::String (b + 1) + "_solo") > 0.5f;
        const float grv = on ? proc.multi.gr[(size_t) b].load() : 0.0f;
        const float h = juce::jlimit (0.0f, 1.0f, grv / 18.0f) * r.getHeight();
        auto bar = region.reduced (5.0f, 0.0f).withHeight (h);
        g.setGradientFill (juce::ColourGradient (colours::redHot, bar.getX(), bar.getY(), colours::redDeep.withAlpha (0.4f), bar.getX(), bar.getBottom() + 1.0f, false));
        g.fillRect (bar);

        smallText (g, names[b], { x0, r.getBottom() + 1.0f, x1 - x0, 12.0f }, juce::Justification::centred,
                   solo ? colours::amber : colours::textDim, 9.0f, true);
        if (grv > 0.1f)
            smallText (g, "-" + juce::String (grv, 1), region.withTrimmedTop (h + 2.0f).withHeight (12.0f), juce::Justification::centred, colours::text, 9.5f, true);
    }

    for (int k = 0; k < 5; ++k)
    {
        const float hx = freqToX (x[k], r);
        const bool hot = k == dragging;
        g.setColour (hot ? colours::redHot : colours::textDim.withAlpha (0.8f));
        g.drawLine (hx, r.getY(), hx, r.getBottom(), hot ? 2.0f : 1.2f);
        juce::Path tri;
        tri.addTriangle (hx - 5.0f, r.getBottom(), hx + 5.0f, r.getBottom(), hx, r.getBottom() - 7.0f);
        g.fillPath (tri);
        smallText (g, formatHz (x[k]), { hx - 30.0f, r.getBottom() - 22.0f, 60.0f, 12.0f }, juce::Justification::centred,
                   hot ? colours::text : colours::textFaint, 9.0f);
    }
}

void MultiDisplay::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (hitHandle (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void MultiDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragging = hitHandle (e.position.x);
    if (dragging >= 0)
        if (auto* p = apvts.getParameter ("mb_x" + juce::String (dragging + 1))) p->beginChangeGesture();
}

void MultiDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    if (auto* p = apvts.getParameter ("mb_x" + juce::String (dragging + 1)))
        p->setValueNotifyingHost (p->convertTo0to1 (xToFreq (e.position.x, plotArea())));
    repaint();
}

void MultiDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        if (auto* p = apvts.getParameter ("mb_x" + juce::String (dragging + 1))) p->endChangeGesture();
    dragging = -1;
    repaint();
}

//==============================================================================
void MiniBandCurve::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const juce::String id = "mb_b" + juce::String (index + 1) + "_";
    const float th = param (apvts, id + "thresh"), ratio = param (apvts, id + "ratio");
    const float grv = param (apvts, "mb_on") > 0.5f ? proc.multi.gr[(size_t) index].load() : 0.0f;

    auto meter = r.removeFromRight (6.0f);
    r.removeFromRight (4.0f);
    auto toX = [&] (float db) { return r.getX() + (db + 60.0f) / 60.0f * r.getWidth(); };
    auto toY = [&] (float db) { return r.getBottom() - (db + 60.0f) / 60.0f * r.getHeight(); };

    g.setColour (colours::lineSoft);
    g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY(), 1.0f);
    juce::Path c;
    for (int i = 0; i <= 40; ++i)
    {
        const float in = -60.0f + 1.5f * (float) i;
        const float out = in - compressorGR (in, th, ratio, 6.0f);
        if (i == 0) c.startNewSubPath (toX (in), toY (out)); else c.lineTo (toX (in), toY (out));
    }
    g.setColour (param (apvts, "mb_on") > 0.5f ? colours::redHot : colours::textFaint);
    g.strokePath (c, juce::PathStrokeType (1.6f));

    g.setColour (colours::lineSoft);
    g.fillRect (meter);
    g.setColour (colours::red);
    g.fillRect (meter.withHeight (juce::jlimit (0.0f, 1.0f, grv / 18.0f) * meter.getHeight()));
}

//==============================================================================
void MotionView::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int type = (int) param (apvts, "mod_type");
    const float rate = param (apvts, "mod_rate"), depth = param (apvts, "mod_depth") * 0.01f;
    const float fb = param (apvts, "mod_fb") * 0.01f;
    const bool on = param (apvts, "mod_on") > 0.5f;
    const float ph = (float) proc.motion.getPhase();

    r.removeFromTop (12.0f);
    auto info = r.removeFromBottom (16.0f);
    const float cy = r.getCentreY(), amp = r.getHeight() * 0.42f * std::max (0.08f, depth);

    g.setColour (colours::lineSoft);
    g.drawHorizontalLine ((int) cy, r.getX(), r.getRight());
    for (int i = 1; i < 4; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 4.0f), r.getY(), r.getBottom());

    for (int ch = 1; ch >= 0; --ch)
    {
        juce::Path p;
        for (int i = 0; i <= 200; ++i)
        {
            const float t = (float) i / 200.0f * 2.0f;
            const float v = std::sin (juce::MathConstants<float>::twoPi * (t + ph + (ch == 1 ? 0.25f : 0.0f)));
            const float px = r.getX() + (float) i / 200.0f * r.getWidth(), py = cy - v * amp;
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        if (ch == 0) glowStroke (g, p, on ? colours::redHot : colours::textFaint, 2.0f);
        else { g.setColour (colours::textDim.withAlpha (0.45f)); g.strokePath (p, juce::PathStrokeType (1.2f)); }
    }

    const float v0 = std::sin (juce::MathConstants<float>::twoPi * ph);
    g.setColour (juce::Colours::white);
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ r.getX() + 4.0f, cy - v0 * amp }));

    static const char* tn[3] = { "CHORUS", "FLANGER", "PHASER" };
    juce::String sweep;
    if (type == 0) sweep = juce::String (14.0f - depth * 7.0f, 1) + " - " + juce::String (14.0f + depth * 7.0f, 1) + " ms";
    else if (type == 1) sweep = "0.5 - " + juce::String (0.5f + depth * 4.0f, 1) + " ms";
    else sweep = "180 Hz - " + formatHz ((float) (180.0 * std::pow (2.0, 1.0 + depth * 4.5)));
    smallText (g, juce::String (tn[juce::jlimit (0, 2, type)]) + "   " + juce::String (rate, 2) + " Hz   sweep " + sweep
                      + "   fb " + juce::String ((int) std::round (fb * 100.0f)) + "%   L / R",
               info, juce::Justification::centredLeft, colours::textDim, 10.0f);
}

//==============================================================================
void EchoView::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    Echo::Params p;
    p.sync = param (apvts, "dly_sync") > 0.5f;
    p.timeMs = param (apvts, "dly_time");
    p.div = (int) param (apvts, "dly_div");
    p.bpm = proc.currentBpm.load();
    const float fb = param (apvts, "dly_fb") * 0.01f, mix = param (apvts, "dly_mix") * 0.01f;
    const bool ping = param (apvts, "dly_pingpong") > 0.5f, on = param (apvts, "dly_on") > 0.5f;
    const float off = param (apvts, "dly_offset") * 0.001f;
    const float t = (float) Echo::delaySeconds (p);

    r.removeFromTop (12.0f);
    auto info = r.removeFromBottom (16.0f);
    const float window = juce::jlimit (0.6f, 8.0f, t * 7.5f);
    auto toX = [&] (float s) { return r.getX() + 6.0f + s / window * (r.getWidth() - 12.0f); };
    const float cy = r.getCentreY(), hh = r.getHeight() * 0.46f;

    const float step = window > 4.0f ? 1.0f : (window > 1.5f ? 0.5f : 0.1f);
    for (float s = step; s < window; s += step)
    {
        g.setColour (colours::lineSoft);
        g.drawVerticalLine ((int) toX (s), r.getY(), r.getBottom());
    }
    g.setColour (colours::line);
    g.drawHorizontalLine ((int) cy, r.getX(), r.getRight());
    smallText (g, "L", { r.getX() + 2.0f, r.getY(), 12.0f, 12.0f }, juce::Justification::centredLeft, colours::textFaint, 9.0f, true);
    smallText (g, "R", { r.getX() + 2.0f, r.getBottom() - 12.0f, 12.0f, 12.0f }, juce::Justification::centredLeft, colours::textFaint, 9.0f, true);

    // dry
    g.setColour (colours::text);
    g.fillRect (juce::Rectangle<float> (toX (0.0f) - 1.5f, cy - hh, 3.0f, hh * 2.0f));

    const auto col = on ? colours::redHot : colours::textFaint;
    const float wet = std::min (1.0f, 2.0f * mix);
    float amp = wet;
    for (int n = 1; n < 64 && amp > 0.004f; ++n)
    {
        const float tl = n * t + std::max (0.0f, -off), tr = n * t + std::max (0.0f, off);
        if (tl > window && tr > window) break;
        const float a = std::sqrt (amp);
        g.setColour (col.withAlpha (juce::jlimit (0.25f, 1.0f, a + 0.15f)));
        const bool leftTap = ! ping || (n % 2 == 1);
        const bool rightTap = ! ping || (n % 2 == 0);
        if (leftTap && tl <= window)  g.fillRect (juce::Rectangle<float> (toX (tl) - 2.0f, cy - hh * a, 4.0f, hh * a));
        if (rightTap && tr <= window) g.fillRect (juce::Rectangle<float> (toX (tr) - 2.0f, cy, 4.0f, hh * a));
        amp *= std::max (fb, 0.0f);
        if (fb <= 0.0001f) break;
    }

    juce::String txt = formatMs (t * 1000.0f);
    if (p.sync) txt << "   " << Echo::divisionName (p.div) << "  @ " << juce::String (p.bpm, 1) << " BPM";
    txt << (ping ? "   PING-PONG" : "") << "   okno " << juce::String (window, 1) << " s";
    smallText (g, txt, info, juce::Justification::centredLeft, colours::textDim, 10.0f);
}

//==============================================================================
void SpaceView::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float rt = param (apvts, "rev_decay"), pre = param (apvts, "rev_predelay") * 0.001f;
    const float damp = param (apvts, "rev_damp") * 0.01f, early = param (apvts, "rev_early") * 0.01f;
    const bool freeze = param (apvts, "rev_freeze") > 0.5f, on = param (apvts, "rev_on") > 0.5f;
    const int type = (int) param (apvts, "rev_type");

    r.removeFromTop (12.0f);
    auto info = r.removeFromBottom (16.0f);
    const float window = freeze ? 12.0f : juce::jlimit (1.0f, 12.0f, (pre + rt) * 1.25f);
    auto toX = [&] (float s) { return r.getX() + s / window * r.getWidth(); };
    auto toY = [&] (float db) { return r.getY() + juce::jlimit (0.0f, 1.0f, -db / 66.0f) * r.getHeight(); };

    for (float db : { -12.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        g.setColour (db == -60.0f ? colours::amber.withAlpha (0.4f) : colours::lineSoft);
        g.drawHorizontalLine ((int) toY (db), r.getX(), r.getRight());
        smallText (g, juce::String ((int) db), { r.getRight() - 26.0f, toY (db) - 11.0f, 24.0f, 10.0f }, juce::Justification::centredRight, colours::textFaint, 8.5f);
    }

    const auto col = on ? colours::redHot : colours::textFaint;
    if (freeze)
    {
        g.setColour (col.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> (toX (pre), toY (-6.0f), r.getRight() - toX (pre), r.getBottom() - toY (-6.0f)));
        g.setColour (col);
        g.drawHorizontalLine ((int) toY (-6.0f), toX (pre), r.getRight());
        smallText (g, "FREEZE", r, juce::Justification::centred, colours::text, 18.0f, true);
    }
    else
    {
        juce::Path late;
        late.startNewSubPath (toX (pre), r.getBottom());
        late.lineTo (toX (pre), toY (-3.0f));
        late.lineTo (toX (pre + rt), toY (-63.0f));
        late.lineTo (toX (pre + rt * 1.06f), r.getBottom());
        late.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.5f), toX (pre), r.getY(), col.withAlpha (0.05f), toX (pre + rt), r.getBottom(), false));
        g.fillPath (late);
        g.setColour (col);
        g.drawLine (toX (pre), toY (-3.0f), toX (pre + rt), toY (-63.0f), 2.0f);

        const float rtHf = rt * (1.0f - 0.75f * damp * (type == 3 ? 0.55f : 1.0f));
        g.setColour (colours::textDim);
        juce::Path hf;
        hf.startNewSubPath (toX (pre), toY (-5.0f));
        hf.lineTo (toX (pre + rtHf), toY (-65.0f));
        const float dashes[] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (hf, hf, dashes, 2);
        g.fillPath (hf);

        const float erScale = type == 0 ? 0.8f : (type == 1 ? 1.5f : (type == 2 ? 2.4f : 0.6f));
        static const float erMs[6] = { 4.1f, 7.9f, 11.3f, 16.7f, 23.1f, 31.3f };
        for (int i = 0; i < 6; ++i)
        {
            const float tt = pre + erMs[i] * erScale * 0.001f;
            const float db = -2.0f - 2.2f * i - (1.0f - early) * 20.0f;
            g.setColour (juce::Colours::white.withAlpha (0.4f + 0.5f * early));
            g.drawLine (toX (tt), r.getBottom(), toX (tt), toY (db), 1.6f);
        }
    }

    g.setColour (colours::text);
    g.fillRect (juce::Rectangle<float> (toX (0.0f), toY (0.0f), 2.0f, r.getBottom() - toY (0.0f)));

    static const char* tn[4] = { "ROOM", "HALL", "CATHEDRAL", "PLATE" };
    smallText (g, juce::String (tn[juce::jlimit (0, 3, type)]) + "   RT60 " + juce::String (rt, rt < 1.0f ? 2 : 1) + " s   pre-delay "
                      + juce::String ((int) std::round (pre * 1000.0f)) + " ms   -----  wysokie (HF)",
               info, juce::Justification::centredLeft, colours::textDim, 10.0f);
}

//==============================================================================
Goniometer::Goniometer (MateoAudioProcessor& p) : proc (p)
{
    pull.assign (8192 * 2, 0.0f);
    points.assign (2048 * 2, 0.0f);
}

void Goniometer::tick()
{
    const int n = proc.scopeFifo.pull (pull.data(), 8192);
    const int count = (int) points.size() / 2;
    for (int i = std::max (0, n - count); i < n; ++i)
    {
        points[(size_t) writePos * 2] = pull[(size_t) i * 2];
        points[(size_t) writePos * 2 + 1] = pull[(size_t) i * 2 + 1];
        writePos = (writePos + 1) % count;
    }
    if (n == 0) for (auto& v : points) v *= 0.85f;
    corr = corr * 0.6f + 0.4f * proc.correlation.load();
    repaint();
}

void Goniometer::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto bar = r.removeFromBottom (22.0f);
    const float s = std::min (r.getWidth(), r.getHeight());
    auto sq = r.withSizeKeepingCentre (s, s);
    const auto c = sq.getCentre();
    const float half = s * 0.5f - 4.0f;

    g.setColour (colours::lineSoft);
    g.drawEllipse (sq.reduced (4.0f), 1.0f);
    g.drawEllipse (sq.reduced (4.0f + half * 0.5f), 1.0f);
    g.drawLine (c.x - half, c.y, c.x + half, c.y, 1.0f);
    g.drawLine (c.x, c.y - half, c.x, c.y + half, 1.0f);
    g.setColour (colours::line);
    const float d = half * 0.7071f;
    g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 1.0f);
    g.drawLine (c.x + d, c.y - d, c.x - d, c.y + d, 1.0f);
    smallText (g, "M", { c.x - 10.0f, sq.getY(), 20.0f, 12.0f }, juce::Justification::centred, colours::textFaint, 9.0f, true);
    smallText (g, "L", { c.x - d - 14.0f, c.y - d - 14.0f, 12.0f, 12.0f }, juce::Justification::centred, colours::textFaint, 9.0f, true);
    smallText (g, "R", { c.x + d + 2.0f, c.y - d - 14.0f, 12.0f, 12.0f }, juce::Justification::centred, colours::textFaint, 9.0f, true);

    const int count = (int) points.size() / 2;
    float peak = 0.05f;
    for (int i = 0; i < count; ++i) peak = std::max (peak, std::abs (points[(size_t) i * 2]) + std::abs (points[(size_t) i * 2 + 1]));
    const float k = half * 1.25f / peak;

    for (int i = 0; i < count; ++i)
    {
        const float l = points[(size_t) i * 2], rr = points[(size_t) i * 2 + 1];
        const float x = c.x + (rr - l) * 0.7071f * k;
        const float y = c.y - (l + rr) * 0.7071f * k;
        const float age = (float) ((i - writePos + count) % count) / (float) count;
        g.setColour ((age > 0.75f ? juce::Colour (0xffffd0d5) : colours::redHot).withAlpha (0.18f + 0.5f * age));
        g.fillRect (x, y, 1.6f, 1.6f);
    }

    // correlation
    bar = bar.reduced (4.0f, 5.0f);
    g.setColour (colours::lineSoft);
    g.fillRoundedRectangle (bar, 3.0f);
    const float cx = bar.getCentreX(), px = cx + juce::jlimit (-1.0f, 1.0f, corr) * bar.getWidth() * 0.5f;
    g.setColour (corr < 0.0f ? colours::amber : colours::red);
    g.fillRoundedRectangle (juce::Rectangle<float> (std::min (cx, px), bar.getY(), std::abs (px - cx), bar.getHeight()), 3.0f);
    g.setColour (colours::textFaint);
    g.drawVerticalLine ((int) cx, bar.getY() - 2.0f, bar.getBottom() + 2.0f);
    smallText (g, "-1", bar.withWidth (20.0f), juce::Justification::centredLeft, colours::textFaint, 8.5f);
    smallText (g, "+1", bar.withTrimmedLeft (bar.getWidth() - 20.0f), juce::Justification::centredRight, colours::textFaint, 8.5f);
    smallText (g, juce::String (corr, 2), bar.translated (0.0f, -12.0f), juce::Justification::centred, colours::text, 9.5f, true);
}

//==============================================================================
void ImageBands::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    r.removeFromTop (12.0f);
    r.removeFromBottom (12.0f);
    const float x1 = param (apvts, "img_x1"), x2 = param (apvts, "img_x2");
    const bool mono = param (apvts, "img_monobass_on") > 0.5f, on = param (apvts, "img_on") > 0.5f;
    const float mf = param (apvts, "img_monobass");
    const float w[3] = { param (apvts, "img_low_w"), param (apvts, "img_mid_w"), param (apvts, "img_high_w") };
    const float pan[3] = { param (apvts, "img_low_pan"), param (apvts, "img_mid_pan"), param (apvts, "img_high_pan") };
    static const char* names[3] = { "LOW", "MID", "HIGH" };

    drawFreqGrid (g, r, true);
    const float edges[4] = { r.getX(), freqToX (x1, r), freqToX (x2, r), r.getRight() };
    const float y100 = r.getBottom() - r.getHeight() * 0.5f;
    for (int b = 0; b < 3; ++b)
    {
        auto region = juce::Rectangle<float> (edges[b], r.getY(), edges[b + 1] - edges[b], r.getHeight()).reduced (3.0f, 0.0f);
        const float h = juce::jlimit (0.0f, 1.0f, w[b] / 200.0f) * r.getHeight();
        auto bar = region.withTop (r.getBottom() - h);
        const auto col = on ? colours::red : colours::textFaint;
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.85f), 0.0f, bar.getY(), col.withAlpha (0.15f), 0.0f, bar.getBottom(), false));
        g.fillRect (bar);
        smallText (g, juce::String (names[b]) + "  " + juce::String ((int) w[b]) + "%", region.withHeight (14.0f), juce::Justification::centred, colours::text, 9.5f, true);

        const float px = region.getCentreX() + pan[b] / 100.0f * region.getWidth() * 0.45f;
        juce::Path tri;
        tri.addTriangle (px - 5.0f, r.getY() + 16.0f, px + 5.0f, r.getY() + 16.0f, px, r.getY() + 23.0f);
        g.setColour (colours::amber);
        g.fillPath (tri);
    }
    g.setColour (colours::textDim.withAlpha (0.5f));
    for (float x = r.getX(); x < r.getRight(); x += 8.0f) g.drawHorizontalLine ((int) y100, x, x + 4.0f);

    if (mono)
    {
        auto m = r.withRight (freqToX (mf, r));
        g.setColour (colours::amber.withAlpha (0.18f));
        g.fillRect (m);
        g.setColour (colours::amber.withAlpha (0.8f));
        g.drawVerticalLine ((int) m.getRight(), r.getY(), r.getBottom());
        smallText (g, "MONO", m.withTrimmedTop (r.getHeight() * 0.5f), juce::Justification::centred, colours::amber, 9.5f, true);
    }
}

//==============================================================================
FinishView::FinishView (APVTS& s, MateoAudioProcessor& p) : apvts (s), proc (p)
{
    gr.assign (300, 0.0f);
    lvl.assign (300, -60.0f);
}

void FinishView::tick()
{
    gr[(size_t) pos] = proc.finish.grDb.load();
    lvl[(size_t) pos] = proc.loudness.shortTerm.load();
    pos = (pos + 1) % (int) gr.size();
    repaint();
}

void FinishView::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    r.removeFromTop (12.0f);
    const float target = targetLufs ((int) param (apvts, "lim_target"));
    auto toY = [&] (float lufs) { return r.getY() + juce::jlimit (0.0f, 1.0f, (-lufs - 3.0f) / 33.0f) * r.getHeight(); };

    for (float l : { -6.0f, -12.0f, -18.0f, -24.0f, -30.0f })
    {
        g.setColour (colours::lineSoft);
        g.drawHorizontalLine ((int) toY (l), r.getX(), r.getRight());
        smallText (g, juce::String ((int) l), { r.getRight() - 26.0f, toY (l) - 11.0f, 24.0f, 10.0f }, juce::Justification::centredRight, colours::textFaint, 8.5f);
    }

    const int n = (int) gr.size();
    juce::Path area;
    area.startNewSubPath (r.getX(), r.getY());
    for (int i = 0; i < n; ++i)
    {
        const float v = juce::jlimit (0.0f, 12.0f, gr[(size_t) ((pos + i) % n)]);
        area.lineTo (r.getX() + r.getWidth() * (float) i / (float) (n - 1), r.getY() + v / 12.0f * r.getHeight() * 0.5f);
    }
    area.lineTo (r.getRight(), r.getY());
    area.closeSubPath();
    g.setColour (colours::red.withAlpha (0.45f));
    g.fillPath (area);

    juce::Path loud;
    bool started = false;
    for (int i = 0; i < n; ++i)
    {
        const float v = lvl[(size_t) ((pos + i) % n)];
        if (v < -60.0f) { started = false; continue; }
        const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
        if (! started) { loud.startNewSubPath (x, toY (v)); started = true; } else loud.lineTo (x, toY (v));
    }
    g.setColour (colours::text);
    g.strokePath (loud, juce::PathStrokeType (1.6f));

    g.setColour (colours::amber);
    const float ty = toY (target);
    for (float x = r.getX(); x < r.getRight(); x += 8.0f) g.drawHorizontalLine ((int) ty, x, x + 4.0f);
    smallText (g, juce::String ("CEL ") + juce::String ((int) target) + " LUFS", { r.getX() + 4.0f, ty - 13.0f, 120.0f, 12.0f },
               juce::Justification::centredLeft, colours::amber, 9.5f, true);
    smallText (g, "GR -" + juce::String (gr[(size_t) ((pos - 1 + n) % n)], 1) + " dB", r.withHeight (14.0f).translated (0.0f, -12.0f),
               juce::Justification::topRight, colours::text, 11.0f, true);
}

//==============================================================================
void SpectrumView::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    r.removeFromTop (10.0f);
    r.removeFromBottom (12.0f);
    drawFreqGrid (g, r, true);
    auto toY = [&] (float db) { return r.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 84.0f) / 84.0f) * r.getHeight(); };
    for (float db : { -72.0f, -60.0f, -48.0f, -36.0f, -24.0f, -12.0f })
    {
        g.setColour (colours::lineSoft.withAlpha (0.6f));
        g.drawHorizontalLine ((int) toY (db), r.getX(), r.getRight());
    }

    if (bars)
    {
        for (int k = 0; k < 31; ++k)
        {
            const float fc = 20.0f * std::pow (2.0f, (float) k / 3.0f + 0.1667f);
            float e = 0.0f;
            for (float m : { 0.89f, 1.0f, 1.12f }) e += std::pow (10.0f, data.dbAt (fc * m) * 0.1f);
            const float db = 10.0f * std::log10 (e / 3.0f + 1.0e-12f);
            barHold[(size_t) k] = std::max (db, barHold[(size_t) k] - 0.8f);
            const float x0 = freqToX (fc / 1.12f, r) + 1.5f, x1 = freqToX (fc * 1.12f, r) - 1.5f;
            const float y = toY (db);
            g.setGradientFill (juce::ColourGradient (colours::redHot, 0.0f, y, colours::redDeep.withAlpha (0.4f), 0.0f, r.getBottom(), false));
            g.fillRect (juce::Rectangle<float> (x0, y, x1 - x0, r.getBottom() - y));
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (x0, toY (barHold[(size_t) k]) - 1.0f, x1 - x0, 2.0f));
        }
        return;
    }

    juce::Path p, fill;
    for (float x = r.getX(); x <= r.getRight(); x += 2.0f)
    {
        const float y = toY (data.dbAt (xToFreq (x, r)));
        if (x == r.getX()) { p.startNewSubPath (x, y); fill.startNewSubPath (x, r.getBottom()); }
        else p.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (r.getRight(), r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (colours::red.withAlpha (0.35f), 0.0f, r.getY(), colours::red.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    glowStroke (g, p, colours::redHot, 1.6f);
}
} // namespace mateo::ui
