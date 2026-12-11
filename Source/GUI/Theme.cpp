#include "Theme.h"
#include "MateoBinaryData.h"
#include <cmath>

namespace mateo::ui
{
namespace
{
    struct Typefaces
    {
        juce::Typeface::Ptr medium, bold, black;
        Typefaces()
        {
            medium = juce::Typeface::createSystemTypefaceFor (MateoBinary::InterMedium_otf, MateoBinary::InterMedium_otfSize);
            bold   = juce::Typeface::createSystemTypefaceFor (MateoBinary::InterBold_otf, MateoBinary::InterBold_otfSize);
            black  = juce::Typeface::createSystemTypefaceFor (MateoBinary::InterDisplayBlack_otf, MateoBinary::InterDisplayBlack_otfSize);
        }
    };

    Typefaces& typefaces()
    {
        // intentionally never destroyed: avoids touching font APIs while the host unloads the plugin
        static Typefaces* t = new Typefaces();
        return *t;
    }

    float hash2 (int x, int y)
    {
        juce::uint32 h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float) ((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
    }

    float noise1 (float x, int seed)
    {
        const int i = (int) std::floor (x);
        const float f = x - (float) i;
        const float a = hash2 (i, seed), b = hash2 (i + 1, seed);
        const float s = f * f * (3.0f - 2.0f * f);
        return a + (b - a) * s;
    }
} // namespace

juce::Font font (float height, bool bold)
{
    auto& t = typefaces();
    return juce::Font (juce::FontOptions (bold ? t.bold : t.medium).withHeight (height));
}

juce::Font displayFont (float height)
{
    return juce::Font (juce::FontOptions (typefaces().black).withHeight (height));
}

//==============================================================================
void drawLogo (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float r = std::min (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const auto outer = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);

    // soft shadow
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (outer.translated (0.0f, r * 0.06f).expanded (r * 0.04f));

    // red ring
    g.setGradientFill (juce::ColourGradient (colours::redHot, c.x - r * 0.7f, c.y - r, colours::redDeep, c.x + r * 0.6f, c.y + r, false));
    g.fillEllipse (outer);

    // dark inner disc
    const auto inner = outer.reduced (r * 0.17f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2d1f22), c.x, inner.getY(), juce::Colour (0xff0d0809), c.x, inner.getBottom(), false));
    g.fillEllipse (inner);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (inner, std::max (1.0f, r * 0.03f));

    // letter M
    const float h = r * 1.08f;
    g.setFont (displayFont (h));
    g.setColour (colours::text);
    g.drawText ("M", outer.translated (0.0f, r * 0.02f), juce::Justification::centred, false);

    // highlight
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, r * 0.915f, r * 0.915f, 0.0f, -2.3f, -0.5f, true);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.strokePath (arc, juce::PathStrokeType (std::max (1.0f, r * 0.05f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
juce::Image makeWoodFrame (int width, int height, int border)
{
    juce::Image img (juce::Image::ARGB, width, height, true);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);

    // warm walnut: dark late-wood, honey early-wood
    const juce::Colour dark (0xff3b1a0a), mid (0xff7c4220), light (0xffc07a43), glow (0xffd99a5e);

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const int dl = x, dr = width - 1 - x, dt = y, db = height - 1 - y;
            const int m = std::min (std::min (dl, dr), std::min (dt, db));
            if (m >= border) continue;

            int board; float u, v;
            if (m == dl)      { board = 0; u = (float) y; v = (float) dl; }
            else if (m == dr) { board = 1; u = (float) y; v = (float) dr; }
            else if (m == dt) { board = 2; u = (float) x; v = (float) dt; }
            else              { board = 3; u = (float) x; v = (float) db; }

            const float seed = 1.7f + (float) board * 2.3f;
            // grain lines run along the board, slowly waving
            const float wave = 7.0f * std::sin (u * 0.0062f + seed) + 3.0f * std::sin (u * 0.017f + seed * 1.9f)
                             + 1.2f * std::sin (u * 0.043f + seed * 3.3f);
            const float vv = v + wave + (float) board * 37.0f;
            const float rings = 0.5f + 0.5f * std::sin (vv * 0.42f + 2.4f * std::sin (vv * 0.071f + seed) + u * 0.0009f);
            const float lines = std::pow (std::abs (std::sin (vv * 1.15f + 0.6f * std::sin (u * 0.011f + seed))), 6.0f);
            const float streak = noise1 (vv * 0.9f, board * 7 + 3) * 0.55f + noise1 (vv * 2.7f + u * 0.003f, board * 11 + 5) * 0.45f;
            const float figure = 0.5f + 0.5f * std::sin (u * 0.035f + vv * 0.12f + seed); // soft cross-figure
            const float pore = hash2 ((int) (u * 0.35f), (int) (vv * 2.0f) + board * 1000) > 0.955f ? -0.20f : 0.0f;

            float t = 0.42f * std::pow (rings, 1.4f) + 0.28f * streak + 0.12f * figure + 0.10f * hash2 (x, y) - 0.30f * lines + pore + 0.12f;
            t = juce::jlimit (0.0f, 1.0f, t);

            juce::Colour col = t < 0.45f ? dark.interpolatedWith (mid, t / 0.45f)
                                         : (t < 0.85f ? mid.interpolatedWith (light, (t - 0.45f) / 0.4f)
                                                      : light.interpolatedWith (glow, (t - 0.85f) / 0.15f));

            // bevels: dark outer edge, lacquer highlight, rounded profile, shadow towards the panel
            const float bv = (float) border;
            const float profile = std::sin (juce::jlimit (0.0f, 1.0f, v / bv) * 3.14159f); // rounded board
            float shade = 0.80f + 0.30f * profile;
            if (v < 1.5f) shade *= 0.40f;
            else if (v < 3.5f) shade *= 1.15f;
            if (v > bv - 3.0f) shade *= 0.45f + 0.55f * (bv - v) / 3.0f;
            if (board == 1 || board == 3) shade *= 0.86f;   // light from the top-left
            if (board == 2) shade *= 1.07f;
            if (std::abs (std::min (dl, dr) - std::min (dt, db)) == 0) shade *= 0.5f; // mitre joint

            col = col.withMultipliedBrightness (shade);
            // lacquer sheen
            const float sheen = std::max (0.0f, profile - 0.75f) * 0.35f;
            col = col.interpolatedWith (juce::Colours::white, sheen * 0.25f);
            bd.setPixelColour (x, y, col);
        }
    }
    return img;
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    auto area = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (area.translated (0.0f, 0.8f).expanded (0.6f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcfc6c7), c.x - r, c.y - r, juce::Colour (0xff4a4244), c.x + r, c.y + r, false));
    g.fillEllipse (area);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    const float dx = std::cos (angle) * r * 0.75f, dy = std::sin (angle) * r * 0.75f;
    g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, std::max (1.0f, r * 0.28f));
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setGradientFill (juce::ColourGradient (colours::panelHi, r.getX(), r.getY(), colours::panel, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + corner, r.getRight() - corner);
}

void drawInset (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (colours::inset);
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.2f);
    g.setColour (colours::lineSoft);
    g.drawRoundedRectangle (r.expanded (0.5f), corner + 0.5f, 1.0f);
}

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setFont (font (10.5f, true).withExtraKerningFactor (0.12f));
    g.setColour (colours::textDim);
    g.drawText (title, r, juce::Justification::centredLeft, false);
    const int tw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title) + 8;
    g.setColour (colours::line);
    g.drawHorizontalLine (r.getCentreY(), (float) (r.getX() + tw), (float) r.getRight());
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, inset);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, red);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a1214));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, redDeep);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, panelHi);
    setColour (juce::TextButton::buttonOnColourId, red);
    setColour (juce::TextButton::textColourOffId, textDim);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, textDim);
    setColour (juce::BubbleComponent::backgroundColourId, panelHi);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1d1517));
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, red);
    setColour (juce::TextEditor::backgroundColourId, inset);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, red);
    setColour (juce::TextEditor::highlightColourId, redDeep);
    setColour (juce::CaretComponent::caretColourId, redHot);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff221a1d));
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);

    setDefaultSansSerifTypeface (typefaces().medium);
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return f.isBold() ? typefaces().bold : typefaces().medium;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float startAngle,
                                    float endAngle, juce::Slider& s)
{
    using namespace colours;
    const float size = (float) std::min (w, h);
    const auto centre = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float r = size * 0.5f - 2.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const double def = (double) s.getProperties().getWithDefault ("default", s.getMinimum());
    const double span = s.getMaximum() - s.getMinimum();
    const bool changed = std::abs (s.getValue() - def) > span * 0.002;
    const bool enabled = s.isEnabled();

    // scale ticks
    const int ticks = 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = startAngle + (float) i / (float) (ticks - 1) * (endAngle - startAngle);
        const float r1 = r + 1.0f, r0 = r - 1.8f;
        g.setColour (textFaint.withAlpha (0.8f));
        g.drawLine (centre.x + std::sin (a) * r0, centre.y - std::cos (a) * r0,
                    centre.x + std::sin (a) * r1, centre.y - std::cos (a) * r1, 1.0f);
    }

    // track
    const float arcR = r - 5.0f;
    const float thick = std::max (2.5f, size * 0.055f);
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (inset);
    g.strokePath (track, juce::PathStrokeType (thick + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (lineSoft);
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, std::min (from, angle), std::max (from, angle), true);
        const auto arcCol = enabled ? (changed ? redHot : red.withAlpha (0.75f)) : textFaint;
        if (changed && enabled)
        {
            g.setColour (redHot.withAlpha (0.22f));
            g.strokePath (val, juce::PathStrokeType (thick + 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (arcCol);
        g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // knob body
    const float kr = arcR - thick - 3.0f;
    const auto body = juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (centre);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (body.translated (0.0f, kr * 0.08f).expanded (1.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a3d41), centre.x - kr * 0.6f, centre.y - kr,
                                             juce::Colour (0xff141012), centre.x + kr * 0.5f, centre.y + kr, false));
    g.fillEllipse (body);

    // knurled rim
    const int teeth = std::max (18, (int) (kr * 1.6f));
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    for (int i = 0; i < teeth; ++i)
    {
        const float a = (float) i / (float) teeth * juce::MathConstants<float>::twoPi + angle;
        g.drawLine (centre.x + std::sin (a) * kr * 0.84f, centre.y - std::cos (a) * kr * 0.84f,
                    centre.x + std::sin (a) * kr * 0.99f, centre.y - std::cos (a) * kr * 0.99f, 1.0f);
    }

    // cap
    const auto cap = body.reduced (kr * 0.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3034), cap.getX(), cap.getY(),
                                             juce::Colour (0xff1a1416), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (cap.reduced (0.5f), 1.0f);

    // pointer
    const float p0 = kr * 0.18f, p1 = kr * 0.92f;
    const auto pc = enabled ? (changed ? redHot : text) : textFaint;
    g.setColour (pc);
    g.drawLine (centre.x + std::sin (angle) * p0, centre.y - std::cos (angle) * p0,
                centre.x + std::sin (angle) * p1, centre.y - std::cos (angle) * p1, std::max (2.0f, kr * 0.11f));
    if (changed && enabled)
    {
        g.setColour (redHot.withAlpha (0.9f));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ centre.x + std::sin (angle) * p1, centre.y - std::cos (angle) * p1 }));
    }
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.0f));
    l->setColour (juce::Label::textColourId, colours::text);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    using namespace colours;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const float corner = 4.0f;

    juce::Path p;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner,
                           ! b.isConnectedOnLeft() && ! b.isConnectedOnTop(), ! b.isConnectedOnRight() && ! b.isConnectedOnTop(),
                           ! b.isConnectedOnLeft() && ! b.isConnectedOnBottom(), ! b.isConnectedOnRight() && ! b.isConnectedOnBottom());

    if (on)
    {
        g.setGradientFill (juce::ColourGradient (redHot, r.getX(), r.getY(), redDeep, r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (redHot.withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
    else
    {
        auto top = down ? panel : (over ? juce::Colour (0xff35282c) : juce::Colour (0xff2c2124));
        g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), juce::Colour (0xff181213), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? juce::Colours::white : (b.isEnabled() ? colours::textDim : colours::textFaint));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1, 0.8f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font (juce::jlimit (9.5f, 13.0f, (float) h * 0.45f), true).withExtraKerningFactor (0.06f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    using namespace colours;
    const bool on = b.getToggleState();
    const auto style = b.getProperties().getWithDefault ("style", "led").toString();
    auto r = b.getLocalBounds().toFloat();

    if (style == "power")
    {
        const float d = std::min (r.getWidth(), r.getHeight()) - 2.0f;
        auto c = juce::Rectangle<float> (d, d).withCentre (r.getCentre());
        if (on)
        {
            g.setColour (redHot.withAlpha (0.25f));
            g.fillEllipse (c.expanded (3.0f));
        }
        g.setGradientFill (juce::ColourGradient (on ? redHot : juce::Colour (0xff3a2f32), c.getX(), c.getY(),
                                                 on ? redDeep : juce::Colour (0xff151012), c.getX(), c.getBottom(), false));
        g.fillEllipse (c);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (c, 1.0f);

        // power glyph
        const auto cc = c.getCentre();
        const float gr = d * 0.26f;
        juce::Path arc;
        arc.addCentredArc (cc.x, cc.y, gr, gr, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        const auto glyph = on ? juce::Colours::white : (over ? text : textDim);
        g.setColour (glyph);
        g.strokePath (arc, juce::PathStrokeType (std::max (1.4f, d * 0.08f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (cc.x, cc.y - gr * 1.25f, cc.x, cc.y - gr * 0.25f, std::max (1.4f, d * 0.08f));
        return;
    }

    // LED style: lamp + text
    const float d = std::min (12.0f, r.getHeight() - 4.0f);
    auto led = juce::Rectangle<float> (d, d).withCentre ({ r.getX() + d * 0.5f + 2.0f, r.getCentreY() });
    if (on)
    {
        g.setColour (redHot.withAlpha (0.3f));
        g.fillEllipse (led.expanded (3.0f));
    }
    g.setGradientFill (juce::ColourGradient (on ? juce::Colour (0xffff8a96) : juce::Colour (0xff3a2f32), led.getX(), led.getY(),
                                             on ? red : juce::Colour (0xff120d0e), led.getRight(), led.getBottom(), false));
    g.fillEllipse (led);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (led, 1.0f);

    g.setColour (on ? text : (over ? text : textDim));
    g.setFont (font (11.0f, true).withExtraKerningFactor (0.05f));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (d + 8.0f).toNearestInt(), juce::Justification::centredLeft, 1);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (colours::inset);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) ? colours::red : colours::line);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (colours::red);
    g.fillPath (arrow);
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return font (juce::jlimit (10.0f, 13.0f, (float) box.getHeight() * 0.48f));
}

juce::Font LookAndFeel::getPopupMenuFont() { return font (13.0f); }

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (colours::line);
    g.drawRect (0, 0, w, h);
}

juce::Font LookAndFeel::getLabelFont (juce::Label& l)
{
    return font (l.getFont().getHeight(), l.getFont().isBold());
}
} // namespace mateo::ui
