#include "ModulePanels.h"
#include "../PluginProcessor.h"

namespace mateo::ui
{
namespace
{
    using KnobPtr = std::unique_ptr<Knob>;

    /** Spreads components evenly across a row, each w x h, vertically centred. */
    void spread (juce::Rectangle<int> r, const std::vector<juce::Component*>& comps, int w, int h)
    {
        if (comps.empty()) return;
        const int n = (int) comps.size();
        const int gap = n > 1 ? juce::jmax (0, (r.getWidth() - n * w) / (n - 1)) : 0;
        const int total = n * w + (n - 1) * gap;
        int x = r.getX() + (r.getWidth() - total) / 2;
        for (auto* c : comps)
        {
            c->setBounds (x, r.getCentreY() - h / 2, w, h);
            x += w + gap;
        }
    }

    juce::Rectangle<int> groupCaptionArea (const std::vector<juce::Component*>& comps)
    {
        juce::Rectangle<int> u;
        for (auto* c : comps) u = u.isEmpty() ? c->getBounds() : u.getUnion (c->getBounds());
        return u.withHeight (14).translated (0, -18).expanded (4, 0);
    }

    //==========================================================================
    class HeatPanel : public ModulePanel
    {
    public:
        explicit HeatPanel (MateoAudioProcessor& p)
            : s (p.apvts),
              type (s, "heat_type", heatTypeNames()),
              character (s, "heat_char", heatCharacterNames()),
              match (s, "heat_match", "LEVEL MATCH"),
              drive (s, "heat_drive", "DRIVE", Knob::large),
              tilt (s, "heat_tilt", "TILT"),
              weight (s, "heat_weight", "WEIGHT"),
              overtones (s, "heat_overtones", "OVERTONES"),
              mix (s, "heat_mix", "MIX"),
              curve (s)
        {
            for (juce::Component* c : std::vector<juce::Component*> { &type, &character, &match, &drive, &tilt, &weight, &overtones, &mix, &curve })
                addAndMakeVisible (c);
            curve.setLabel ("KRZYWA  /  SINUS IN-OUT");
            match.setTooltip (utf8 ("Wyrównuje głośność, żeby słychać było barwę, a nie tylko \"głośniej\""));
        }

        void paint (juce::Graphics& g) override
        {
            drawSectionTitle (g, typeCaption, "TYP SATURACJI");
            drawSectionTitle (g, charCaption, "CHARAKTER");
            drawSectionTitle (g, knobCaption, "BARWA");
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto left = r.removeFromLeft (330);
            r.removeFromLeft (16);

            typeCaption = left.removeFromTop (16);
            type.setBounds (left.removeFromTop (30));
            left.removeFromTop (14);
            knobCaption = left.removeFromTop (16);
            auto big = left.removeFromTop (Knob::preferredHeight (Knob::large) + 4);
            drive.setBounds (big.withSizeKeepingCentre (130, Knob::preferredHeight (Knob::large)));
            left.removeFromTop (6);
            auto row1 = left.removeFromTop (Knob::preferredHeight (Knob::medium));
            spread (row1, { &tilt, &weight }, 100, Knob::preferredHeight (Knob::medium));
            left.removeFromTop (6);
            auto row2 = left.removeFromTop (Knob::preferredHeight (Knob::medium));
            spread (row2, { &overtones, &mix }, 100, Knob::preferredHeight (Knob::medium));

            auto bottom = r.removeFromBottom (90);
            curve.setBounds (r);
            bottom.removeFromTop (14);
            charCaption = bottom.removeFromTop (16);
            character.setBounds (bottom.removeFromTop (30));
            bottom.removeFromTop (10);
            match.setBounds (bottom.removeFromTop (22).removeFromLeft (180));
        }

        void tick() override { curve.repaint(); }

    private:
        APVTS& s;
        Segments type, character;
        LedToggle match;
        Knob drive, tilt, weight, overtones, mix;
        HeatCurve curve;
        juce::Rectangle<int> typeCaption, charCaption, knobCaption;
    };

    //==========================================================================
    class ShapePanel : public ModulePanel
    {
    public:
        ShapePanel (MateoAudioProcessor& p, SpectrumData& d)
            : proc (p), s (p.apvts), view ({ "GRAPH", "KNOBS" }), graph (s, p, d),
              bandOn (s, "eq_b1_on", "ON"), bandType (s, "eq_b1_type"),
              bandFreq (s, "eq_b1_freq", "FREQ", Knob::small), bandGain (s, "eq_b1_gain", "GAIN", Knob::small),
              bandQ (s, "eq_b1_q", "Q", Knob::small),
              hpfOn (s, "eq_hpf_on", "HPF"), lpfOn (s, "eq_lpf_on", "LPF"),
              hpfSlope (s, "eq_hpf_slope", slopeNames()), lpfSlope (s, "eq_lpf_slope", slopeNames()),
              hpfFreq (s, "eq_hpf_freq", "HPF FREQ", Knob::small), lpfFreq (s, "eq_lpf_freq", "LPF FREQ", Knob::small),
              air (s, "eq_air", "AIR", Knob::small), sub (s, "eq_sub", "SUB", Knob::small)
        {
            addAndMakeVisible (view);
            addAndMakeVisible (graph);
            for (juce::Component* c : std::vector<juce::Component*> { &bandOn, &bandType, &bandFreq, &bandGain, &bandQ, &hpfOn, &lpfOn,
                                                                      &hpfSlope, &lpfSlope, &hpfFreq, &lpfFreq, &air, &sub })
                addAndMakeVisible (c);

            for (int b = 0; b < 5; ++b)
            {
                const juce::String id = "eq_b" + juce::String (b + 1) + "_";
                auto& col = columns[(size_t) b];
                col.on = std::make_unique<LedToggle> (s, id + "on", "ON");
                col.type = std::make_unique<ParamCombo> (s, id + "type");
                col.freq = std::make_unique<Knob> (s, id + "freq", "FREQ", Knob::small);
                col.gain = std::make_unique<Knob> (s, id + "gain", "GAIN", Knob::small);
                col.q = std::make_unique<Knob> (s, id + "q", "Q", Knob::small);
                for (juce::Component* c : std::vector<juce::Component*> { col.on.get(), col.type.get(), col.freq.get(), col.gain.get(), col.q.get() })
                    addChildComponent (c);
            }

            graph.onBandSelected = [this] (int b) { selectBand (b); };
            view.onChange = [this] (int v) { proc.eqGraphView = v == 0; updateView(); };
            view.setSelected (proc.eqGraphView ? 0 : 1, false);
            graph.setLabel (utf8 ("PRZECIĄGNIJ PUNKTY   |   KÓŁKO = Q   |   2x KLIK = 0 dB"));
            selectBand (proc.selectedEqBand);
            updateView();
        }

        void selectBand (int b)
        {
            b = juce::jlimit (0, 4, b);
            proc.selectedEqBand = b;
            const juce::String id = "eq_b" + juce::String (b + 1) + "_";
            bandOn.bind (id + "on");
            bandOn.setButtonText ("ON");
            bandType.bind (id + "type");
            bandFreq.bind (id + "freq");
            bandGain.bind (id + "gain");
            bandQ.bind (id + "q");
            graph.setSelectedBand (b);
            repaint();
        }

        void updateView()
        {
            const bool g = proc.eqGraphView;
            shownGraph = g;
            for (juce::Component* c : std::vector<juce::Component*> { &bandOn, &bandType, &bandFreq, &bandGain, &bandQ })
                c->setVisible (g);
            for (auto& col : columns)
                for (juce::Component* c : std::vector<juce::Component*> { col.on.get(), col.type.get(), col.freq.get(), col.gain.get(), col.q.get() })
                    c->setVisible (! g);
            graph.compact = ! g;
            resized();
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            if (proc.eqGraphView)
            {
                drawSectionTitle (g, bandCaption, "PASMO " + juce::String (proc.selectedEqBand + 1));
                drawSectionTitle (g, filterCaption, "FILTRY");
                drawSectionTitle (g, extraCaption, "AIR / SUB");
            }
            else
            {
                for (int b = 0; b < 5; ++b) drawSectionTitle (g, colCaption[(size_t) b], "PASMO " + juce::String (b + 1));
                drawSectionTitle (g, filterCaption, "FILTRY  /  AIR  /  SUB");
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop (26);
            view.setBounds (top.removeFromRight (180));
            r.removeFromTop (8);
            const int kh = Knob::preferredHeight (Knob::small), kw = 60;

            if (proc.eqGraphView)
            {
                auto controls = r.removeFromBottom (kh + 20);
                r.removeFromBottom (8);
                graph.setBounds (r);

                controls.removeFromTop (18);
                auto band = controls.removeFromLeft (290);
                bandCaption = band.withHeight (14).translated (0, -18);
                auto stack = band.removeFromLeft (104).reduced (0, 6);
                bandOn.setBounds (stack.removeFromTop (24));
                stack.removeFromTop (6);
                bandType.setBounds (stack.removeFromTop (24));
                spread (band, { &bandFreq, &bandGain, &bandQ }, kw, kh);

                controls.removeFromLeft (14);
                auto filt = controls.removeFromLeft (300);
                filterCaption = filt.withHeight (14).translated (0, -18);
                auto h = filt.removeFromLeft (150), l = filt;
                auto hs = h.removeFromLeft (86).reduced (0, 8);
                hpfOn.setBounds (hs.removeFromTop (24)); hs.removeFromTop (6); hpfSlope.setBounds (hs.removeFromTop (24));
                hpfFreq.setBounds (h.withSizeKeepingCentre (kw, kh));
                auto ls = l.removeFromLeft (86).reduced (0, 8);
                lpfOn.setBounds (ls.removeFromTop (24)); ls.removeFromTop (6); lpfSlope.setBounds (ls.removeFromTop (24));
                lpfFreq.setBounds (l.withSizeKeepingCentre (kw, kh));

                controls.removeFromLeft (14);
                extraCaption = controls.withHeight (14).translated (0, -18);
                spread (controls, { &air, &sub }, kw, kh);
            }
            else
            {
                graph.setBounds (r.removeFromTop (108));
                r.removeFromTop (26);
                auto filters = r.removeFromRight (236);
                r.removeFromRight (10);
                const int cw = r.getWidth() / 5;
                for (int b = 0; b < 5; ++b)
                {
                    auto col = juce::Rectangle<int> (r.getX() + b * cw, r.getY(), cw - 6, r.getHeight());
                    colCaption[(size_t) b] = col.withHeight (14).translated (0, -18);
                    auto& c = columns[(size_t) b];
                    c.on->setBounds (col.removeFromTop (20));
                    col.removeFromTop (3);
                    c.type->setBounds (col.removeFromTop (22));
                    col.removeFromTop (2);
                    const int kh2 = juce::jmin (kh, col.getHeight() / 3);
                    c.freq->setBounds (col.removeFromTop (kh2).withSizeKeepingCentre (kw, kh2));
                    c.gain->setBounds (col.removeFromTop (kh2).withSizeKeepingCentre (kw, kh2));
                    c.q->setBounds (col.removeFromTop (kh2).withSizeKeepingCentre (kw, kh2));
                }

                filterCaption = filters.withHeight (14).translated (0, -18);
                auto h = filters.removeFromLeft (filters.getWidth() / 2).reduced (4, 0), l = filters.reduced (4, 0);
                hpfOn.setBounds (h.removeFromTop (22)); h.removeFromTop (4); hpfSlope.setBounds (h.removeFromTop (22));
                hpfFreq.setBounds (h.removeFromTop (kh).withSizeKeepingCentre (kw, kh));
                lpfOn.setBounds (l.removeFromTop (22)); l.removeFromTop (4); lpfSlope.setBounds (l.removeFromTop (22));
                lpfFreq.setBounds (l.removeFromTop (kh).withSizeKeepingCentre (kw, kh));
                h.removeFromTop (8); l.removeFromTop (8);
                air.setBounds (h.removeFromTop (kh).withSizeKeepingCentre (kw, kh));
                sub.setBounds (l.removeFromTop (kh).withSizeKeepingCentre (kw, kh));
            }
        }

        void tick() override
        {
            if (proc.eqGraphView != shownGraph) { view.setSelected (proc.eqGraphView ? 0 : 1, false); updateView(); }
            graph.repaint();
        }

    private:
        struct Column { std::unique_ptr<LedToggle> on; std::unique_ptr<ParamCombo> type; KnobPtr freq, gain, q; };

        MateoAudioProcessor& proc;
        APVTS& s;
        Segments view;
        EqGraph graph;
        LedToggle bandOn;
        ParamCombo bandType;
        Knob bandFreq, bandGain, bandQ;
        LedToggle hpfOn, lpfOn;
        Segments hpfSlope, lpfSlope;
        Knob hpfFreq, lpfFreq, air, sub;
        std::array<Column, 5> columns;
        juce::Rectangle<int> bandCaption, filterCaption, extraCaption;
        std::array<juce::Rectangle<int>, 5> colCaption;
        bool shownGraph = true;
    };

    //==========================================================================
    class GluePanel : public ModulePanel
    {
    public:
        explicit GluePanel (MateoAudioProcessor& p)
            : s (p.apvts),
              history ([&p] { return p.apvts.getRawParameterValue ("comp_on")->load() > 0.5f ? p.glue.grBlock.load() : 0.0f; }, 18.0f),
              curve (s, [&p] { return p.apvts.getRawParameterValue ("comp_on")->load() > 0.5f ? p.glue.grBlock.load() : 0.0f; }),
              thresh (s, "comp_thresh", "THRESHOLD", Knob::large), ratio (s, "comp_ratio", "RATIO"),
              attack (s, "comp_attack", "ATTACK"), release (s, "comp_release", "RELEASE"),
              makeup (s, "comp_makeup", "MAKE-UP"), mix (s, "comp_mix", "MIX"),
              brick (s, "comp_limit", "BRICK")
        {
            history.setLabel ("GAIN REDUCTION  (8 s)");
            curve.setLabel ("CHARAKTERYSTYKA");
            brick.setTooltip (utf8 ("Tryb twardego limitera"));
            for (juce::Component* c : std::vector<juce::Component*> { &history, &curve, &thresh, &ratio, &attack, &release, &makeup, &mix, &brick })
                addAndMakeVisible (c);
        }

        void paint (juce::Graphics& g) override
        {
            drawSectionTitle (g, cap1, "DYNAMIKA");
            drawSectionTitle (g, cap2, "CZAS  /  MIX");
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop (220);
            curve.setBounds (top.removeFromRight (220));
            top.removeFromRight (10);
            history.setBounds (top);
            r.removeFromTop (30);

            auto left = r.removeFromLeft (300);
            cap1 = left.withHeight (14).translated (0, -18);
            const int mh = Knob::preferredHeight (Knob::medium), lh = Knob::preferredHeight (Knob::large);
            thresh.setBounds (left.removeFromLeft (140).withSizeKeepingCentre (120, lh));
            auto rc = left;
            ratio.setBounds (rc.removeFromTop (mh).withSizeKeepingCentre (90, mh));
            rc.removeFromTop (8);
            brick.setBounds (rc.removeFromTop (28).withSizeKeepingCentre (100, 28));

            r.removeFromLeft (20);
            cap2 = r.withHeight (14).translated (0, -18);
            spread (r.removeFromTop (mh + 20), { &attack, &release, &makeup, &mix }, 90, mh);
        }

        void tick() override { history.tick(); curve.repaint(); }

    private:
        APVTS& s;
        GrHistory history;
        CompCurve curve;
        Knob thresh, ratio, attack, release, makeup, mix;
        ParamButton brick;
        juce::Rectangle<int> cap1, cap2;
    };

    //==========================================================================
    class MultiPanel : public ModulePanel
    {
    public:
        explicit MultiPanel (MateoAudioProcessor& p) : proc (p), s (p.apvts), display (s, p)
        {
            display.setLabel (utf8 ("ZWROTNICE: PRZECIĄGNIJ PIONOWE LINIE"));
            addAndMakeVisible (display);
            for (int b = 0; b < 6; ++b)
            {
                const juce::String id = "mb_b" + juce::String (b + 1) + "_";
                auto& c = cols[(size_t) b];
                c.curve = std::make_unique<MiniBandCurve> (s, p, b);
                c.thr = std::make_unique<Knob> (s, id + "thresh", "THR", Knob::small);
                c.ratio = std::make_unique<Knob> (s, id + "ratio", "RATIO", Knob::small);
                c.att = std::make_unique<Knob> (s, id + "attack", "ATT", Knob::small);
                c.rel = std::make_unique<Knob> (s, id + "release", "REL", Knob::small);
                c.gain = std::make_unique<Knob> (s, id + "gain", "GAIN", Knob::small);
                c.solo = std::make_unique<ParamButton> (s, id + "solo", "SOLO");
                for (juce::Component* comp : std::vector<juce::Component*> { c.curve.get(), c.thr.get(), c.ratio.get(), c.att.get(), c.rel.get(), c.gain.get(), c.solo.get() })
                    addAndMakeVisible (comp);
            }
        }

        void paint (juce::Graphics& g) override
        {
            static const char* names[6] = { "LOW", "LO-MID", "MID", "HI-MID", "HIGH", "AIR" };
            for (int b = 0; b < 6; ++b)
            {
                auto r = captions[(size_t) b];
                g.setColour (colours::panelHi.withAlpha (0.6f));
                g.fillRoundedRectangle (colAreas[(size_t) b].toFloat(), 5.0f);
                drawCaption (g, r, names[b], juce::Justification::centred, 10.5f);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            display.setBounds (r.removeFromTop (138));
            r.removeFromTop (8);
            const int cw = r.getWidth() / 6, kh = Knob::preferredHeight (Knob::small), kw = 56;
            for (int b = 0; b < 6; ++b)
            {
                auto col = juce::Rectangle<int> (r.getX() + b * cw, r.getY(), cw - 6, r.getHeight());
                colAreas[(size_t) b] = col;
                col.reduce (3, 3);
                captions[(size_t) b] = col.removeFromTop (16);
                auto& c = cols[(size_t) b];
                c.curve->setBounds (col.removeFromTop (46).reduced (6, 0));
                col.removeFromTop (2);
                auto row1 = col.removeFromTop (kh), row2 = col.removeFromTop (kh), row3 = col.removeFromTop (kh);
                c.thr->setBounds (row1.removeFromLeft (row1.getWidth() / 2).withSizeKeepingCentre (kw, kh));
                c.ratio->setBounds (row1.withSizeKeepingCentre (kw, kh));
                c.att->setBounds (row2.removeFromLeft (row2.getWidth() / 2).withSizeKeepingCentre (kw, kh));
                c.rel->setBounds (row2.withSizeKeepingCentre (kw, kh));
                c.gain->setBounds (row3.removeFromLeft (row3.getWidth() / 2).withSizeKeepingCentre (kw, kh));
                c.solo->setBounds (row3.withSizeKeepingCentre (50, 24));
            }
        }

        void tick() override
        {
            display.repaint();
            for (auto& c : cols) c.curve->repaint();
        }

    private:
        struct Col { std::unique_ptr<MiniBandCurve> curve; KnobPtr thr, ratio, att, rel, gain; std::unique_ptr<ParamButton> solo; };
        MateoAudioProcessor& proc;
        APVTS& s;
        MultiDisplay display;
        std::array<Col, 6> cols;
        std::array<juce::Rectangle<int>, 6> captions, colAreas;
    };

    //==========================================================================
    class MotionPanel : public ModulePanel
    {
    public:
        explicit MotionPanel (MateoAudioProcessor& p)
            : s (p.apvts), type (s, "mod_type", motionTypeNames()), view (s, p),
              rate (s, "mod_rate", "RATE", Knob::large), depth (s, "mod_depth", "DEPTH", Knob::large),
              feedback (s, "mod_fb", "FEEDBACK", Knob::large), mix (s, "mod_mix", "MIX", Knob::large)
        {
            view.setLabel ("LFO  L / R");
            for (juce::Component* c : std::vector<juce::Component*> { &type, &view, &rate, &depth, &feedback, &mix })
                addAndMakeVisible (c);
        }

        void paint (juce::Graphics& g) override { drawSectionTitle (g, cap, "EFEKT"); }

        void resized() override
        {
            auto r = getLocalBounds();
            cap = r.removeFromTop (16);
            type.setBounds (r.removeFromTop (30).removeFromLeft (420));
            r.removeFromTop (12);
            view.setBounds (r.removeFromTop (220));
            r.removeFromTop (16);
            spread (r.removeFromTop (Knob::preferredHeight (Knob::large)), { &rate, &depth, &feedback, &mix }, 120, Knob::preferredHeight (Knob::large));
        }

        void tick() override { view.repaint(); }

    private:
        APVTS& s;
        Segments type;
        MotionView view;
        Knob rate, depth, feedback, mix;
        juce::Rectangle<int> cap;
    };

    //==========================================================================
    class EchoPanel : public ModulePanel
    {
    public:
        explicit EchoPanel (MateoAudioProcessor& p)
            : s (p.apvts), view (s, p), sync (s, "dly_sync", "SYNC"), division (s, "dly_div"),
              time (s, "dly_time", "TIME"), feedback (s, "dly_fb", "FEEDBACK"), mix (s, "dly_mix", "MIX"),
              ping (s, "dly_pingpong", "PING-PONG"),
              lowCut (s, "dly_lowcut", "LOW CUT", Knob::small), highCut (s, "dly_highcut", "HIGH CUT", Knob::small),
              tone (s, "dly_tone", "TONE", Knob::small), drive (s, "dly_drive", "DRIVE", Knob::small),
              wow (s, "dly_wow", "WOW", Knob::small), wowRate (s, "dly_wowrate", "RATE", Knob::small),
              offset (s, "dly_offset", "L/R OFFSET", Knob::small), width (s, "dly_width", "WIDTH", Knob::small),
              duck (s, "dly_duck", "DUCK", Knob::small), duckRel (s, "dly_duckrel", "RELEASE", Knob::small)
        {
            view.setLabel (utf8 ("POWTÓRZENIA"));
            for (juce::Component* c : std::vector<juce::Component*> { &view, &sync, &division, &time, &feedback, &mix, &ping, &lowCut, &highCut,
                                                                      &tone, &drive, &wow, &wowRate, &offset, &width, &duck, &duckRel })
                addAndMakeVisible (c);
            updateSync();
        }

        void updateSync()
        {
            const bool synced = s.getRawParameterValue ("dly_sync")->load() > 0.5f;
            division.setVisible (synced);
            time.setVisible (! synced);
        }

        void paint (juce::Graphics& g) override
        {
            drawSectionTitle (g, capMain, utf8 ("CZAS  /  SPRZĘŻENIE"));
            drawSectionTitle (g, capFilter, "FILTR  /  KOLOR");
            drawSectionTitle (g, capTape, utf8 ("TAŚMA"));
            drawSectionTitle (g, capStereo, "STEREO");
            drawSectionTitle (g, capDuck, "DUCKING");
            if (division.isVisible())
                drawCaption (g, division.getBounds().withHeight (14).translated (0, -16), utf8 ("PODZIAŁ"));
        }

        void resized() override
        {
            auto r = getLocalBounds();
            view.setBounds (r.removeFromTop (150));
            r.removeFromTop (26);
            const int mh = Knob::preferredHeight (Knob::medium), sh = Knob::preferredHeight (Knob::small);

            auto main = r.removeFromTop (mh);
            capMain = main.withHeight (14).translated (0, -18);
            auto sy = main.removeFromLeft (110);
            sync.setBounds (sy.withSizeKeepingCentre (100, 24).translated (0, -18));
            ping.setBounds (sy.withSizeKeepingCentre (100, 26).translated (0, 18));
            auto tc = main.removeFromLeft (150);
            time.setBounds (tc.withSizeKeepingCentre (90, mh));
            division.setBounds (tc.withSizeKeepingCentre (120, 26));
            spread (main.removeFromLeft (260), { &feedback, &mix }, 90, mh);

            r.removeFromTop (30);
            auto row = r.removeFromTop (sh);
            const int w = 62, gap = 18;
            int x = row.getX();
            auto place = [&] (std::vector<juce::Component*> comps, juce::Rectangle<int>& cap)
            {
                const int start = x;
                for (auto* c : comps) { c->setBounds (x, row.getY(), w, sh); x += w; }
                cap = juce::Rectangle<int> (start, row.getY() - 18, x - start, 14);
                x += gap;
            };
            place ({ &lowCut, &highCut, &tone, &drive }, capFilter);
            place ({ &wow, &wowRate }, capTape);
            place ({ &offset, &width }, capStereo);
            place ({ &duck, &duckRel }, capDuck);
        }

        void tick() override
        {
            updateSync();
            view.repaint();
        }

    private:
        APVTS& s;
        EchoView view;
        LedToggle sync;
        ParamCombo division;
        Knob time, feedback, mix;
        ParamButton ping;
        Knob lowCut, highCut, tone, drive, wow, wowRate, offset, width, duck, duckRel;
        juce::Rectangle<int> capMain, capFilter, capTape, capStereo, capDuck;
    };

    //==========================================================================
    class SpacePanel : public ModulePanel
    {
    public:
        explicit SpacePanel (MateoAudioProcessor& p)
            : s (p.apvts), type (s, "rev_type", spaceTypeNames()), freeze (s, "rev_freeze", "FREEZE"), view (s),
              decay (s, "rev_decay", "DECAY", Knob::large), predelay (s, "rev_predelay", "PRE-DELAY"),
              damp (s, "rev_damp", "DAMP"), early (s, "rev_early", "EARLY"), lowCut (s, "rev_lowcut", "LOW CUT"),
              mix (s, "rev_mix", "MIX")
        {
            view.setLabel ("ZANIKANIE  (RT60)");
            freeze.setTooltip (utf8 ("Zamraża pogłos w nieskończoną plamę dźwięku"));
            for (juce::Component* c : std::vector<juce::Component*> { &type, &freeze, &view, &decay, &predelay, &damp, &early, &lowCut, &mix })
                addAndMakeVisible (c);
        }

        void paint (juce::Graphics& g) override { drawSectionTitle (g, cap, utf8 ("PRZESTRZEŃ")); }

        void resized() override
        {
            auto r = getLocalBounds();
            cap = r.removeFromTop (16);
            auto top = r.removeFromTop (30);
            freeze.setBounds (top.removeFromRight (130));
            type.setBounds (top.removeFromLeft (460));
            r.removeFromTop (12);
            view.setBounds (r.removeFromTop (200));
            r.removeFromTop (14);
            const int lh = Knob::preferredHeight (Knob::large), mh = Knob::preferredHeight (Knob::medium);
            auto row = r.removeFromTop (lh);
            decay.setBounds (row.removeFromLeft (150).withSizeKeepingCentre (120, lh));
            spread (row, { &predelay, &damp, &early, &lowCut, &mix }, 90, mh);
        }

        void tick() override { view.repaint(); }

    private:
        APVTS& s;
        Segments type;
        ParamButton freeze;
        SpaceView view;
        Knob decay, predelay, damp, early, lowCut, mix;
        juce::Rectangle<int> cap;
    };

    //==========================================================================
    class ImagePanel : public ModulePanel
    {
    public:
        explicit ImagePanel (MateoAudioProcessor& p)
            : s (p.apvts), scope (p), bands (s),
              width (s, "img_width", "WIDTH", Knob::large), monoOn (s, "img_monobass_on", "MONO BASS"),
              monoFreq (s, "img_monobass", "FREQ"),
              x1 (s, "img_x1", "LOW | MID", Knob::small), x2 (s, "img_x2", "MID | HIGH", Knob::small),
              lw (s, "img_low_w", "LOW W", Knob::small), lp (s, "img_low_pan", "LOW PAN", Knob::small),
              mw (s, "img_mid_w", "MID W", Knob::small), mp (s, "img_mid_pan", "MID PAN", Knob::small),
              hw (s, "img_high_w", "HIGH W", Knob::small), hp (s, "img_high_pan", "HIGH PAN", Knob::small)
        {
            monoFreq.setCaption (utf8 ("PONIŻEJ"));
            scope.setLabel ("GONIOMETR");
            bands.setLabel (utf8 ("3 PASMA: SZEROKOŚĆ I PANORAMA"));
            for (juce::Component* c : std::vector<juce::Component*> { &scope, &bands, &width, &monoOn, &monoFreq, &x1, &x2, &lw, &lp, &mw, &mp, &hw, &hp })
                addAndMakeVisible (c);
        }

        void paint (juce::Graphics& g) override
        {
            drawSectionTitle (g, capGlobal, utf8 ("CAŁOŚĆ"));
            drawSectionTitle (g, capX, "ZWROTNICE");
            drawSectionTitle (g, capBands, "PASMA");
        }

        void resized() override
        {
            auto r = getLocalBounds();
            scope.setBounds (r.removeFromLeft (290).withTrimmedBottom (std::max (0, r.getHeight() - 320)));
            r.removeFromLeft (14);
            const int lh = Knob::preferredHeight (Knob::large), mh = Knob::preferredHeight (Knob::medium), sh = Knob::preferredHeight (Knob::small);

            r.removeFromTop (18);
            auto top = r.removeFromTop (lh);
            auto g = top.removeFromLeft (250);
            capGlobal = g.withHeight (14).translated (0, -18);
            width.setBounds (g.removeFromLeft (120).withSizeKeepingCentre (112, lh));
            monoOn.setBounds (g.removeFromTop (24).translated (0, 6));
            monoFreq.setBounds (g.withSizeKeepingCentre (84, mh).translated (0, 8));
            top.removeFromLeft (10);
            capX = top.withHeight (14).translated (0, -18);
            spread (top, { &x1, &x2 }, 66, sh);

            r.removeFromTop (8);
            bands.setBounds (r.removeFromTop (120));
            r.removeFromTop (24);
            auto row = r.removeFromTop (sh);
            capBands = row.withHeight (14).translated (0, -18);
            spread (row, { &lw, &lp, &mw, &mp, &hw, &hp }, 62, sh);
        }

        void tick() override
        {
            scope.tick();
            bands.repaint();
        }

    private:
        APVTS& s;
        Goniometer scope;
        ImageBands bands;
        Knob width;
        LedToggle monoOn;
        Knob monoFreq, x1, x2, lw, lp, mw, mp, hw, hp;
        juce::Rectangle<int> capGlobal, capX, capBands;
    };

    //==========================================================================
    class FinishPanel : public ModulePanel
    {
    public:
        explicit FinishPanel (MateoAudioProcessor& p)
            : proc (p), s (p.apvts), view (s, p),
              drive (s, "lim_drive", "DRIVE", Knob::large), ceiling (s, "lim_ceiling", "CEILING"),
              release (s, "lim_release", "RELEASE"), target (s, "lim_target")
        {
            view.setLabel (utf8 ("REDUKCJA  /  GŁOŚNOŚĆ SHORT-TERM"));
            match.setButtonText (utf8 ("DOPASUJ DO CELU"));
            match.setTooltip (utf8 ("Ustawia DRIVE tak, żeby zmierzona głośność trafiła w wybrany cel"));
            match.onClick = [this]
            {
                message = proc.matchLoudness() ? utf8 ("Ustawiono. Pomiar zaczyna się od nowa.")
                                               : utf8 ("Najpierw odtwórz utwór, żeby zmierzyć głośność.");
                messageTicks = 120;
                repaint();
            };
            for (juce::Component* c : std::vector<juce::Component*> { &view, &drive, &ceiling, &release, &target, &match })
                addAndMakeVisible (c);
        }

        void paint (juce::Graphics& g) override
        {
            drawSectionTitle (g, capLim, "LIMITER");
            drawSectionTitle (g, capTarget, utf8 ("CEL  GŁOŚNOŚCI"));

            // clip LED
            auto led = clipArea.toFloat();
            auto lamp = led.removeFromLeft (16.0f).withSizeKeepingCentre (14.0f, 14.0f);
            if (clipTicks > 0)
            {
                g.setColour (colours::redHot.withAlpha (0.35f));
                g.fillEllipse (lamp.expanded (4.0f));
            }
            g.setColour (clipTicks > 0 ? colours::redHot : juce::Colour (0xff2c2124));
            g.fillEllipse (lamp);
            g.setColour (juce::Colours::black);
            g.drawEllipse (lamp, 1.0f);
            g.setFont (font (11.0f, true));
            g.setColour (clipTicks > 0 ? colours::text : colours::textDim);
            g.drawText ("CLIP", led.withTrimmedLeft (6.0f), juce::Justification::centredLeft, false);

            // readout
            const float integ = proc.loudness.integrated.load();
            const float tgt = targetLufs ((int) s.getRawParameterValue ("lim_target")->load());
            auto info = infoArea;
            g.setFont (font (12.0f));
            g.setColour (colours::textDim);
            juce::String l1 = "Integrated:  " + (integ > -60.0f ? juce::String (integ, 1) + " LUFS" : juce::String ("--"));
            juce::String l2 = "Cel:  " + juce::String ((int) tgt) + " LUFS";
            juce::String l3 = utf8 ("Różnica:  ") + (integ > -60.0f ? ((integ - tgt) > 0 ? "+" : "") + juce::String (integ - tgt, 1) + " LU" : juce::String ("--"));
            g.drawText (l1, info.removeFromTop (17), juce::Justification::centredLeft, false);
            g.drawText (l2, info.removeFromTop (17), juce::Justification::centredLeft, false);
            g.setColour (integ > -60.0f && std::abs (integ - tgt) < 1.0f ? colours::amber : colours::text);
            g.drawText (l3, info.removeFromTop (17), juce::Justification::centredLeft, false);
            if (messageTicks > 0)
            {
                g.setColour (colours::amber);
                g.setFont (font (11.0f));
                g.drawFittedText (message, info.removeFromTop (30), juce::Justification::topLeft, 2);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            view.setBounds (r.removeFromTop (210));
            r.removeFromTop (30);
            const int lh = Knob::preferredHeight (Knob::large), mh = Knob::preferredHeight (Knob::medium);
            auto lim = r.removeFromLeft (360);
            capLim = lim.withHeight (14).translated (0, -18);
            auto row = lim.removeFromTop (lh);
            drive.setBounds (row.removeFromLeft (130).withSizeKeepingCentre (116, lh));
            spread (row.withTrimmedRight (10), { &ceiling, &release }, 90, mh);
            clipArea = lim.removeFromTop (24).withTrimmedLeft (14).withWidth (100);

            r.removeFromLeft (16);
            capTarget = r.withHeight (14).translated (0, -18);
            target.setBounds (r.removeFromTop (28));
            r.removeFromTop (10);
            match.setBounds (r.removeFromTop (32));
            r.removeFromTop (10);
            infoArea = r.removeFromTop (90);
        }

        void tick() override
        {
            if (proc.finish.clipFlag.exchange (false)) clipTicks = 30;
            else if (clipTicks > 0) --clipTicks;
            if (messageTicks > 0) --messageTicks;
            view.tick();
            repaint (clipArea.expanded (6));
            repaint (infoArea);
        }

    private:
        MateoAudioProcessor& proc;
        APVTS& s;
        FinishView view;
        Knob drive, ceiling, release;
        ParamCombo target;
        juce::TextButton match;
        juce::Rectangle<int> capLim, capTarget, clipArea, infoArea;
        int clipTicks = 0, messageTicks = 0;
        juce::String message;
    };
} // namespace

std::unique_ptr<ModulePanel> createModulePanel (int module, MateoAudioProcessor& proc, SpectrumData& spectrum)
{
    switch (module)
    {
        case modHeat:   return std::make_unique<HeatPanel> (proc);
        case modShape:  return std::make_unique<ShapePanel> (proc, spectrum);
        case modGlue:   return std::make_unique<GluePanel> (proc);
        case modMulti:  return std::make_unique<MultiPanel> (proc);
        case modMotion: return std::make_unique<MotionPanel> (proc);
        case modEcho:   return std::make_unique<EchoPanel> (proc);
        case modSpace:  return std::make_unique<SpacePanel> (proc);
        case modImage:  return std::make_unique<ImagePanel> (proc);
        case modFinish: return std::make_unique<FinishPanel> (proc);
        default:        return std::make_unique<HeatPanel> (proc);
    }
}
} // namespace mateo::ui
