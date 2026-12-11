#include "MeterColumn.h"
#include "../PluginProcessor.h"

namespace mateo::ui
{
namespace
{
    juce::String lufsText (float v) { return v > -69.0f ? juce::String (v, 1) : juce::String ("--"); }
    float meterPos (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f); }
}

MeterColumn::MeterColumn (MateoAudioProcessor& p) : proc (p)
{
    histS.assign (300, -100.0f);
    histM.assign (300, -100.0f);
    resetButton.setTooltip (utf8 ("Zeruje pomiar głośności"));
    resetButton.onClick = [this]
    {
        proc.loudness.resetRequest.store (true);
        maxPeak[0] = maxPeak[1] = -100.0f;
        std::fill (histS.begin(), histS.end(), -100.0f);
        std::fill (histM.begin(), histM.end(), -100.0f);
        repaint();
    };
    addAndMakeVisible (resetButton);
}

void MeterColumn::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    auto title = r.removeFromTop (24);
    resetButton.setBounds (title.removeFromRight (64).withSizeKeepingCentre (64, 22));
    r.removeFromTop (6);
    bigArea = r.removeFromTop (78);
    r.removeFromTop (6);
    gridArea = r.removeFromTop (5 * 38);
    r.removeFromTop (10);
    historyArea = r.removeFromTop (112);
    r.removeFromTop (12);
    meterArea = r;
}

void MeterColumn::tick()
{
    auto read = [] (std::atomic<float>& a) { return a.exchange (0.0f); };
    const float pk[4] = { read (proc.inMeter.peak[0]), read (proc.inMeter.peak[1]), read (proc.outMeter.peak[0]), read (proc.outMeter.peak[1]) };
    const float rm[4] = { proc.inMeter.rms[0].load(), proc.inMeter.rms[1].load(), proc.outMeter.rms[0].load(), proc.outMeter.rms[1].load() };

    for (int i = 0; i < 4; ++i)
    {
        auto& b = bars[i];
        const float db = gainToDb (pk[i]);
        b.level = std::max (db, b.level - 1.2f);
        b.rms = std::max (gainToDb (rm[i]), b.rms - 0.8f);
        if (db >= b.hold) { b.hold = db; b.holdTicks = 45; }
        else if (--b.holdTicks <= 0) b.hold = std::max (db, b.hold - 0.8f);
        if (i >= 2) maxPeak[i - 2] = std::max (maxPeak[i - 2], db);
    }

    if (++histDivider >= 3)
    {
        histDivider = 0;
        histS[(size_t) histPos] = proc.loudness.shortTerm.load();
        histM[(size_t) histPos] = proc.loudness.momentary.load();
        histPos = (histPos + 1) % (int) histS.size();
    }
    repaint();
}

void MeterColumn::drawCell (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& name, const juce::String& value, juce::Colour c)
{
    auto f = r.toFloat().reduced (2.0f);
    g.setColour (colours::inset);
    g.fillRoundedRectangle (f, 4.0f);
    g.setColour (colours::lineSoft);
    g.drawRoundedRectangle (f, 4.0f, 1.0f);
    auto inner = r.reduced (8, 3);
    g.setFont (font (8.5f, true).withExtraKerningFactor (0.1f));
    g.setColour (colours::textFaint);
    g.drawText (name, inner.removeFromTop (12), juce::Justification::centredLeft, false);
    g.setFont (font (15.0f, true));
    g.setColour (c);
    g.drawText (value, inner, juce::Justification::centredLeft, false);
}

void MeterColumn::drawBar (juce::Graphics& g, juce::Rectangle<float> r, const Bar& b)
{
    g.setColour (colours::inset);
    g.fillRoundedRectangle (r, 2.0f);
    const float top = r.getBottom() - meterPos (b.level) * r.getHeight();
    auto fill = r.withTop (top);
    juce::ColourGradient grad (juce::Colour (0xffff3046), r.getX(), r.getY(), juce::Colour (0xff5a1c24), r.getX(), r.getBottom(), false);
    grad.addColour (1.0 - meterPos (-6.0f), juce::Colour (0xffd8475a));
    grad.addColour (1.0 - meterPos (-18.0f), juce::Colour (0xffa0525d));
    g.setGradientFill (grad);
    g.fillRect (fill);
    const float ry = r.getBottom() - meterPos (b.rms) * r.getHeight();
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.fillRect (juce::Rectangle<float> (r.getX(), ry - 1.0f, r.getWidth(), 2.0f));
    const float hy = r.getBottom() - meterPos (b.hold) * r.getHeight();
    g.setColour (b.hold > -0.1f ? colours::redHot : colours::text);
    g.fillRect (juce::Rectangle<float> (r.getX(), hy - 1.0f, r.getWidth(), 2.0f));
}

void MeterColumn::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (12, 10);
    drawSectionTitle (g, r.removeFromTop (24).withTrimmedRight (72), "LOUDNESS  /  EBU R128");

    auto& L = proc.loudness;
    const float integ = L.integrated.load(), mom = L.momentary.load(), st = L.shortTerm.load();
    const float tpMax = L.truePeakMax.load(), tpShort = L.truePeakShort.load(), lra = L.lra.load();
    const float target = targetLufs ((int) proc.apvts.getRawParameterValue ("lim_target")->load());

    // big integrated readout
    {
        auto b = bigArea.toFloat();
        drawInset (g, b);
        auto inner = bigArea.reduced (12, 6);
        g.setFont (displayFont (38.0f));
        g.setColour (integ > -69.0f ? colours::text : colours::textFaint);
        g.drawText (lufsText (integ), inner.removeFromLeft (150), juce::Justification::centredLeft, false);
        g.setFont (font (10.0f, true).withExtraKerningFactor (0.1f));
        g.setColour (colours::red);
        g.drawText ("LUFS", inner.removeFromTop (inner.getHeight() / 2), juce::Justification::bottomLeft, false);
        g.setColour (colours::textDim);
        g.drawText ("INTEGRATED", inner, juce::Justification::topLeft, false);
    }

    // grid
    {
        const int cw = gridArea.getWidth() / 2, ch = gridArea.getHeight() / 5;
        auto cell = [&] (int col, int row) { return juce::Rectangle<int> (gridArea.getX() + col * cw, gridArea.getY() + row * ch, cw, ch); };
        const float dist = integ > -69.0f ? integ - target : 0.0f;
        drawCell (g, cell (0, 0), "MOMENTARY", lufsText (mom), colours::text);
        drawCell (g, cell (1, 0), "SHORT-TERM", lufsText (st), colours::text);
        drawCell (g, cell (0, 1), "TRUE PEAK", tpMax > -99.0f ? juce::String (tpMax, 1) + " dB" : "--", tpMax > -1.0f ? colours::redHot : colours::text);
        drawCell (g, cell (1, 1), "LRA", juce::String (lra, 1) + " LU", colours::text);
        drawCell (g, cell (0, 2), "PLR", integ > -69.0f ? juce::String (tpMax - integ, 1) + " dB" : "--", colours::text);
        drawCell (g, cell (1, 2), "PSR", st > -69.0f ? juce::String (tpShort - st, 1) + " dB" : "--", colours::text);
        drawCell (g, cell (0, 3), "MAX MOMENTARY", lufsText (L.maxMomentary.load()), colours::textDim);
        drawCell (g, cell (1, 3), "MAX SHORT", lufsText (L.maxShort.load()), colours::textDim);
        drawCell (g, cell (0, 4), "DO CELU", integ > -69.0f ? (dist > 0 ? "+" : "") + juce::String (dist, 1) + " LU" : "--",
                  integ > -69.0f && std::abs (dist) < 1.0f ? colours::amber : colours::text);
        drawCell (g, cell (1, 4), "CEL", juce::String ((int) target) + " LUFS", colours::amber);
    }

    // history
    {
        auto h = historyArea.toFloat();
        drawInset (g, h);
        auto p = h.reduced (6.0f, 8.0f);
        auto toY = [&] (float v) { return p.getY() + juce::jlimit (0.0f, 1.0f, -v / 42.0f) * p.getHeight(); };
        for (float v : { -6.0f, -12.0f, -18.0f, -24.0f, -30.0f, -36.0f })
        {
            g.setColour (colours::lineSoft);
            g.drawHorizontalLine ((int) toY (v), p.getX(), p.getRight());
        }
        g.setColour (colours::amber.withAlpha (0.8f));
        for (float x = p.getX(); x < p.getRight(); x += 8.0f) g.drawHorizontalLine ((int) toY (target), x, x + 4.0f);

        auto line = [&] (const std::vector<float>& d, juce::Colour c, float w)
        {
            juce::Path path;
            bool started = false;
            const int n = (int) d.size();
            for (int i = 0; i < n; ++i)
            {
                const float v = d[(size_t) ((histPos + i) % n)];
                if (v < -60.0f) { started = false; continue; }
                const float x = p.getX() + p.getWidth() * (float) i / (float) (n - 1);
                if (! started) { path.startNewSubPath (x, toY (v)); started = true; } else path.lineTo (x, toY (v));
            }
            g.setColour (c);
            g.strokePath (path, juce::PathStrokeType (w));
        };
        line (histM, colours::textDim.withAlpha (0.5f), 1.0f);
        line (histS, colours::redHot, 1.8f);
        g.setFont (font (8.5f, true));
        g.setColour (colours::textFaint);
        g.drawText ("SHORT-TERM  30 s", historyArea.reduced (8, 5), juce::Justification::topLeft, false);
    }

    // IN / OUT meters
    {
        auto m = meterArea;
        auto labels = m.removeFromBottom (14);
        auto numbers = m.removeFromTop (16);
        auto scale = m.removeFromLeft (26).toFloat();
        const int bw = 22, gap = 6, groupGap = 22;
        const int total = 4 * bw + 2 * gap + groupGap;
        int x = m.getX() + (m.getWidth() - total) / 2;
        const float top = (float) m.getY(), bottom = (float) m.getBottom();

        for (float db : { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f })
        {
            const float y = bottom - meterPos (db) * (bottom - top);
            g.setColour (colours::textFaint);
            g.setFont (font (8.5f));
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (scale.getX(), y - 5.0f, 22.0f, 10.0f), juce::Justification::centredRight, false);
            g.setColour (colours::lineSoft);
            g.drawHorizontalLine ((int) y, scale.getRight(), (float) m.getRight());
        }

        static const char* names[4] = { "L", "R", "L", "R" };
        for (int i = 0; i < 4; ++i)
        {
            if (i == 2) x += groupGap - gap;
            auto br = juce::Rectangle<float> ((float) x, top, (float) bw, bottom - top);
            drawBar (g, br, bars[i]);
            g.setFont (font (9.0f, true));
            g.setColour (colours::textDim);
            g.drawText (names[i], juce::Rectangle<int> (x, labels.getY(), bw, 14), juce::Justification::centred, false);
            x += bw + gap;
        }

        g.setFont (font (9.5f, true).withExtraKerningFactor (0.1f));
        const int half = total / 2;
        const int x0 = m.getX() + (m.getWidth() - total) / 2;
        g.setColour (colours::textDim);
        g.drawText ("IN", juce::Rectangle<int> (x0, numbers.getY(), half, 16), juce::Justification::centred, false);
        g.setColour (maxPeak[0] > -0.1f || maxPeak[1] > -0.1f ? colours::redHot : colours::text);
        g.drawText ("OUT " + (std::max (maxPeak[0], maxPeak[1]) > -99.0f ? juce::String (std::max (maxPeak[0], maxPeak[1]), 1) : juce::String ("--")),
                    juce::Rectangle<int> (x0 + half, numbers.getY(), total - half + 30, 16), juce::Justification::centredLeft, false);
    }
}
} // namespace mateo::ui
