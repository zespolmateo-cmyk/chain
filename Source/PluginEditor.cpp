#include "PluginEditor.h"
#include "GUI/Widgets.h"
#include "GUI/Displays.h"
#include "GUI/ModulePanels.h"
#include "GUI/MeterColumn.h"

namespace mateo::ui
{
namespace layout
{
    constexpr int wood = 30;   // walnut frame, like the Mateo Stereo Mastering Compressor
    constexpr int sh = 8;      // content offset caused by the wider frame
    const juce::Rectangle<int> header = juce::Rectangle<int> { 32, 30, 1256, 56 }.translated (sh, sh);
    const juce::Rectangle<int> rack   = juce::Rectangle<int> { 32, 96, 200, 692 }.translated (sh, sh);
    const juce::Rectangle<int> host   = juce::Rectangle<int> { 242, 96, 756, 532 }.translated (sh, sh);
    const juce::Rectangle<int> spec   = juce::Rectangle<int> { 242, 638, 756, 150 }.translated (sh, sh);
    const juce::Rectangle<int> meters = juce::Rectangle<int> { 1008, 96, 280, 692 }.translated (sh, sh);
    constexpr int tileTop = 40, tileH = 52, tileGap = 6;
}

//==============================================================================
class RackTile : public juce::Component
{
public:
    RackTile (MateoAudioProcessor& p, int module, std::function<void (int)> onSelect)
        : proc (p), index (module), power (p.apvts, moduleInfo (module).onParam), select (std::move (onSelect))
    {
        addAndMakeVisible (power);
        power.onStateChange = [this] { repaint(); };
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setSelected (bool s) { if (s != selected) { selected = s; repaint(); } }

    void tick()
    {
        float a = 0.0f;
        if (power.getToggleState())
        {
            if (index == modGlue) a = proc.glue.grBlock.load();
            else if (index == modMulti) { for (auto& g : proc.multi.gr) a = std::max (a, g.load()); }
            else if (index == modFinish) a = proc.finish.grDb.load();
        }
        if (std::abs (a - activity) > 0.05f) { activity = a; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = power.getToggleState();
        const auto& info = moduleInfo (index);

        if (selected)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2328), r.getX(), r.getY(), juce::Colour (0xff22161a), r.getRight(), r.getY(), false));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (colours::red.withAlpha (0.7f));
            g.drawRoundedRectangle (r, 5.0f, 1.2f);
            g.setColour (colours::redHot);
            g.fillRoundedRectangle (r.withWidth (4.0f).reduced (0.0f, 6.0f), 2.0f);
        }
        else
        {
            g.setColour (hover ? juce::Colour (0xff221a1d) : juce::Colour (0xff171113));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (colours::lineSoft);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
        }

        auto t = getLocalBounds().reduced (14, 7).withTrimmedRight (34);
        g.setFont (font (8.5f, true));
        g.setColour (colours::textFaint);
        g.drawText (juce::String (index + 1).paddedLeft ('0', 2), t.removeFromTop (12), juce::Justification::topRight, false);
        t.setY (getLocalBounds().getY() + 7);
        g.setFont (font (14.0f, true).withExtraKerningFactor (0.06f));
        g.setColour (on ? colours::text : colours::textDim);
        g.drawText (info.name, t.removeFromTop (19), juce::Justification::centredLeft, false);
        g.setFont (font (9.5f));
        g.setColour (on ? colours::textDim : colours::textFaint);
        g.drawText (utf8 (info.subtitle), t.removeFromTop (14), juce::Justification::centredLeft, false);

        if (activity > 0.05f)
        {
            auto bar = getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedRight (34.0f);
            bar = bar.withY (bar.getBottom() - 8.0f).withHeight (3.0f);
            g.setColour (colours::lineSoft);
            g.fillRect (bar);
            g.setColour (colours::redHot);
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, activity / 12.0f)));
        }
    }

    void resized() override { power.setBounds (getLocalBounds().removeFromRight (40).withSizeKeepingCentre (26, 26)); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && select) select (index); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    MateoAudioProcessor& proc;
    int index;
    PowerToggle power;
    std::function<void (int)> select;
    bool selected = false, hover = false;
    float activity = 0.0f;
};

//==============================================================================
class ModuleHost : public juce::Component
{
public:
    ModuleHost (MateoAudioProcessor& p, SpectrumData& d) : proc (p), power (p.apvts)
    {
        for (int m = 0; m < numModules; ++m)
        {
            panels[(size_t) m] = createModulePanel (m, p, d);
            addChildComponent (*panels[(size_t) m]);
        }
        presets.onSelect = [this] (int i) { proc.applyModulePreset (current, i); };
        resetButton.setTooltip (utf8 ("Przywraca ustawienia fabryczne tego modułu"));
        resetButton.onClick = [this] { proc.resetModule (current); refreshPresets (true); };
        addAndMakeVisible (power);
        addAndMakeVisible (presets);
        addAndMakeVisible (resetButton);
    }

    void show (int m)
    {
        current = juce::jlimit (0, numModules - 1, m);
        for (int i = 0; i < numModules; ++i) panels[(size_t) i]->setVisible (i == current);
        power.bind (moduleInfo (current).onParam);
        refreshPresets (true);
        repaint();
    }

    void refreshPresets (bool force)
    {
        const int idx = proc.getModulePresetIndex (current);
        if (! force && idx == shownPreset) return;
        juce::StringArray names;
        for (auto& pr : modulePresets (current)) names.add (utf8 (pr.name));
        presets.setItems (names, idx);
        shownPreset = idx;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& info = moduleInfo (current);
        auto head = getLocalBounds().removeFromTop (50).reduced (14, 0);
        head.removeFromLeft (40);
        g.setFont (displayFont (25.0f).withExtraKerningFactor (0.04f));
        g.setColour (colours::red);
        const auto nameW = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), info.name) + 14;
        g.drawText (info.name, head.removeFromLeft (nameW), juce::Justification::centredLeft, false);
        g.setFont (font (11.0f));
        g.setColour (colours::textDim);
        g.drawText (utf8 (info.subtitle), head.removeFromLeft (260), juce::Justification::centredLeft, false);

        g.setColour (colours::line);
        g.drawHorizontalLine (50, 12.0f, (float) getWidth() - 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawHorizontalLine (51, 12.0f, (float) getWidth() - 12.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (50).reduced (14, 0);
        power.setBounds (head.removeFromLeft (30).withSizeKeepingCentre (28, 28));
        resetButton.setBounds (head.removeFromRight (64).withSizeKeepingCentre (64, 26));
        head.removeFromRight (8);
        presets.setBounds (head.removeFromRight (270).withSizeKeepingCentre (270, 26));
        r.removeFromTop (10);
        const auto body = r.reduced (16, 6);
        for (auto& p : panels) p->setBounds (body);
    }

    void tick()
    {
        panels[(size_t) current]->tick();
        refreshPresets (false);
    }

private:
    MateoAudioProcessor& proc;
    PowerToggle power;
    PresetBar presets;
    juce::TextButton resetButton { "RESET" };
    std::array<std::unique_ptr<ModulePanel>, numModules> panels;
    int current = 0, shownPreset = -2;
};

//==============================================================================
class MainView : public juce::Component
{
public:
    MainView (MateoAudioProcessor& p, MateoAudioProcessorEditor& ed)
        : proc (p), editor (ed), spectrum (p), host (p, spectrum), spectrumView (p, spectrum),
          specMode ({ "CURVE", "BARS" }), meters (p),
          inGain (p.apvts, "in_gain", "INPUT"), outGain (p.apvts, "out_gain", "OUTPUT")
    {
        for (int m = 0; m < numModules; ++m)
        {
            auto* t = tiles.add (new RackTile (p, m, [this] (int i) { selectModule (i); }));
            addAndMakeVisible (t);
        }
        addAndMakeVisible (host);
        addAndMakeVisible (spectrumView);
        addAndMakeVisible (specMode);
        addAndMakeVisible (meters);
        addAndMakeVisible (inGain);
        addAndMakeVisible (outGain);

        spectrumView.setLabel ("ANALIZATOR  /  OUT");
        specMode.onChange = [this] (int m) { proc.analyzerBars = m == 1; spectrumView.bars = m == 1; };
        specMode.setSelected (proc.analyzerBars ? 1 : 0, false);
        spectrumView.bars = proc.analyzerBars;

        // header
        abA.setConnectedEdges (juce::Button::ConnectedOnRight);
        abB.setConnectedEdges (juce::Button::ConnectedOnLeft);
        abA.onClick = [this] { proc.switchAB (0); updateAB(); };
        abB.onClick = [this] { proc.switchAB (1); updateAB(); };
        abA.setTooltip (utf8 ("Porównanie ustawień A / B"));
        abB.setTooltip (utf8 ("Porównanie ustawień A / B (B startuje jako kopia A)"));
        resetAll.onClick = [this] { proc.resetAll(); };
        resetAll.setTooltip (utf8 ("Wszystkie moduły do ustawień fabrycznych"));

        globalBar.onSelect = [this] (int i)
        {
            const int factory = (int) globalPresets().size();
            if (i < factory) proc.applyGlobalPreset (i);
            else proc.loadUserPreset (i - factory);
        };
        saveButton.setTooltip (utf8 ("Zapisz cały łańcuch jako własny preset"));
        saveButton.onClick = [this] { openSaveDialog(); };
        refreshGlobalList();

        sizeBox.addItemList ({ "75%", "90%", "100%", "115%", "130%", "150%" }, 1);
        sizeBox.setSelectedItemIndex (scaleIndex (proc.uiScale), juce::dontSendNotification);
        sizeBox.onChange = [this]
        {
            static const float scales[] = { 0.75f, 0.9f, 1.0f, 1.15f, 1.3f, 1.5f };
            const int i = sizeBox.getSelectedItemIndex();
            if (i >= 0)
            {
                const float s = scales[i];
                juce::Component::SafePointer<MainView> safe (this);
                juce::MessageManager::callAsync ([safe, s] { if (safe != nullptr) safe->editor.setUiScale (s); });
            }
        };

        for (juce::Component* c : std::vector<juce::Component*> { &abA, &abB, &resetAll, &globalBar, &sizeBox, &saveButton })
            addAndMakeVisible (c);

        buildBackground();
        updateAB();
        selectModule (proc.selectedModule);
    }

    static int scaleIndex (float s)
    {
        static const float scales[] = { 0.75f, 0.9f, 1.0f, 1.15f, 1.3f, 1.5f };
        int best = 2;
        for (int i = 0; i < 6; ++i) if (std::abs (scales[i] - s) < std::abs (scales[best] - s)) best = i;
        return best;
    }

    void selectModule (int m)
    {
        proc.selectedModule = juce::jlimit (0, numModules - 1, m);
        for (int i = 0; i < tiles.size(); ++i) tiles[i]->setSelected (i == proc.selectedModule);
        host.show (proc.selectedModule);
    }

    void updateAB()
    {
        abA.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
        abB.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    }

    void tick()
    {
        spectrum.update();
        host.tick();
        meters.tick();
        spectrumView.repaint();
        for (auto* t : tiles) t->tick();
        if (proc.getGlobalPresetIndex() != shownGlobal) refreshGlobalList();
        updateAB();
    }

    void refreshGlobalList()
    {
        juce::StringArray names;
        for (auto& pr : globalPresets()) names.add (utf8 (pr.name));
        const int factory = names.size();
        const auto user = proc.getUserPresetNames();
        names.addArray (user);
        shownGlobal = proc.getGlobalPresetIndex();
        globalBar.setItems (names, shownGlobal, user.isEmpty() ? -1 : factory, utf8 ("MOJE PRESETY"));
    }

    void openSaveDialog()
    {
        const int idx = proc.getGlobalPresetIndex();
        const int factory = (int) globalPresets().size();
        const auto user = proc.getUserPresetNames();
        juce::String suggestion = idx >= factory && idx - factory < user.size() ? user[idx - factory]
                                                                               : utf8 ("Mój preset ") + juce::String (user.size() + 1);

        saveDialog = std::make_unique<juce::AlertWindow> (utf8 ("Zapisz preset"),
                                                          utf8 ("Nazwa presetu (zapisuje ustawienia wszystkich modułów):"),
                                                          juce::MessageBoxIconType::NoIcon);
        saveDialog->addTextEditor ("name", suggestion);
        saveDialog->addButton (utf8 ("Zapisz"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        saveDialog->addButton (utf8 ("Anuluj"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        addAndMakeVisible (*saveDialog);
        saveDialog->setCentrePosition (getLocalBounds().getCentre());

        juce::Component::SafePointer<MainView> safe (this);
        saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
        {
            if (safe == nullptr || safe->saveDialog == nullptr) return;
            if (result == 1)
            {
                const auto name = safe->saveDialog->getTextEditorContents ("name").trim();
                if (name.isNotEmpty() && safe->proc.saveUserPreset (name))
                    safe->refreshGlobalList();
            }
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->saveDialog.reset(); });
        }), false);
        if (auto* ed = saveDialog->getTextEditor ("name")) { ed->selectAll(); ed->grabKeyboardFocus(); }
    }

    void openSaveDialogForTest() { openSaveDialog(); }

    void paint (juce::Graphics& g) override
    {
        g.drawImageAt (background, 0, 0);
        g.setFont (font (9.5f, true).withExtraKerningFactor (0.12f));
        g.setColour (colours::textDim);
        g.drawText ("A / B", labelAB, juce::Justification::centredRight, false);
        g.drawText ("PRESET", labelPreset, juce::Justification::centredRight, false);
        g.drawText ("WIDOK", labelView, juce::Justification::centredRight, false);
    }

    void resized() override
    {
        using namespace layout;
        for (int i = 0; i < tiles.size(); ++i)
            tiles[i]->setBounds (rack.getX() + 10, rack.getY() + tileTop + i * (tileH + tileGap), rack.getWidth() - 20, tileH);

        const int kh = Knob::preferredHeight (Knob::medium);
        auto io = juce::Rectangle<int> (rack.getX() + 10, rack.getBottom() - kh - 10, rack.getWidth() - 20, kh);
        inGain.setBounds (io.removeFromLeft (io.getWidth() / 2).withSizeKeepingCentre (84, kh));
        outGain.setBounds (io.withSizeKeepingCentre (84, kh));

        host.setBounds (layout::host);
        spectrumView.setBounds (spec.reduced (10, 8));
        specMode.setBounds (spec.getRight() - 10 - 130, spec.getY() + 12, 120, 20);
        meters.setBounds (layout::meters);

        auto h = header.reduced (14, 0);
        resetAll.setBounds (h.removeFromRight (100).withSizeKeepingCentre (100, 30));
        h.removeFromRight (10);
        sizeBox.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 28));
        labelView = h.removeFromRight (54).withTrimmedRight (6);
        saveButton.setBounds (h.removeFromRight (76).withSizeKeepingCentre (76, 28));
        h.removeFromRight (6);
        globalBar.setBounds (h.removeFromRight (280).withSizeKeepingCentre (280, 28));
        labelPreset = h.removeFromRight (62).withTrimmedRight (6);
        auto ab = h.removeFromRight (76).withSizeKeepingCentre (76, 30);
        abA.setBounds (ab.removeFromLeft (38));
        abB.setBounds (ab.translated (-1, 0).withWidth (39));
        labelAB = h.removeFromRight (44).withTrimmedRight (6);
    }

private:
    void buildBackground()
    {
        using namespace layout;
        const int W = MateoAudioProcessorEditor::baseWidth, H = MateoAudioProcessorEditor::baseHeight;
        background = juce::Image (juce::Image::ARGB, W, H, true);
        juce::Graphics g (background);

        // brushed dark face plate
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1214), 0.0f, 0.0f, juce::Colour (0xff0e0a0b), 0.0f, (float) H, false));
        g.fillAll();
        juce::Random rnd (1234);
        for (int y = wood; y < H - wood; ++y)
        {
            g.setColour (juce::Colours::white.withAlpha (rnd.nextFloat() * 0.022f));
            g.drawHorizontalLine (y, (float) wood, (float) (W - wood));
        }

        drawPanel (g, header.toFloat());
        drawPanel (g, rack.toFloat());
        drawPanel (g, layout::host.toFloat());
        drawPanel (g, spec.toFloat());
        drawPanel (g, layout::meters.toFloat());

        // header: logo + name
        drawLogo (g, juce::Rectangle<float> (46.0f, 46.0f).withCentre ({ (float) header.getX() + 36.0f, (float) header.getCentreY() }));
        g.setFont (displayFont (27.0f).withExtraKerningFactor (0.08f));
        g.setColour (colours::text);
        g.drawText ("MATEO", header.getX() + 68, header.getY() + 6, 200, 28, juce::Justification::centredLeft, false);
        g.setFont (font (10.5f, true).withExtraKerningFactor (0.42f));
        g.setColour (colours::red);
        g.drawText ("STUDIO CHAIN", header.getX() + 69, header.getY() + 32, 220, 16, juce::Justification::centredLeft, false);
        g.setFont (font (9.5f));
        g.setColour (colours::textFaint);
        g.drawText (utf8 ("9 modułów  •  VST3  •  v1.0"), header.getX() + 240, header.getY() + 32, 220, 16, juce::Justification::centredLeft, false);

        // rack titles and chain line
        drawSectionTitle (g, { rack.getX() + 12, rack.getY() + 12, rack.getWidth() - 24, 16 }, utf8 ("ŁAŃCUCH SYGNAŁU"));
        const int kh = Knob::preferredHeight (Knob::medium);
        drawSectionTitle (g, { rack.getX() + 12, rack.getBottom() - kh - 34, rack.getWidth() - 24, 16 }, "IN  /  OUT");
        const float lx = (float) rack.getX() + 10.0f + 7.0f;
        g.setColour (colours::red.withAlpha (0.35f));
        for (int i = 0; i < numModules - 1; ++i)
        {
            const float y0 = (float) (rack.getY() + tileTop + i * (tileH + tileGap) + tileH);
            g.fillRect (juce::Rectangle<float> (lx - 1.0f, y0, 2.0f, (float) tileGap));
        }

        // wood frame + screws
        g.drawImageAt (makeWoodFrame (W, H, wood), 0, 0);
        const float sOff = wood * 0.5f;
        drawScrew (g, { sOff, sOff }, 6.0f, 0.6f);
        drawScrew (g, { W - sOff, sOff }, 6.0f, 2.1f);
        drawScrew (g, { sOff, H - sOff }, 6.0f, 1.2f);
        drawScrew (g, { W - sOff, H - sOff }, 6.0f, 0.2f);
    }

    MateoAudioProcessor& proc;
    MateoAudioProcessorEditor& editor;
    SpectrumData spectrum;
    juce::OwnedArray<RackTile> tiles;
    ModuleHost host;
    SpectrumView spectrumView;
    Segments specMode;
    MeterColumn meters;
    Knob inGain, outGain;
    juce::TextButton abA { "A" }, abB { "B" }, resetAll { "RESET ALL" }, saveButton { "ZAPISZ" };
    std::unique_ptr<juce::AlertWindow> saveDialog;
    juce::TooltipWindow tooltips { this, 700 };
    juce::Rectangle<int> labelAB, labelPreset, labelView;
    PresetBar globalBar;
    juce::ComboBox sizeBox;
    juce::Image background;
    int shownGlobal = -2;
};
} // namespace mateo::ui

//==============================================================================
MateoAudioProcessorEditor::MateoAudioProcessorEditor (MateoAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    view = std::make_unique<mateo::ui::MainView> (p, *this);
    addAndMakeVisible (*view);
    setResizable (false, false);
    setUiScale (p.uiScale);
    startTimerHz (30);
}

MateoAudioProcessorEditor::~MateoAudioProcessorEditor()
{
    stopTimer();
    view.reset();
    setLookAndFeel (nullptr);
}

void MateoAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (mateo::ui::colours::bg); }

void MateoAudioProcessorEditor::resized()
{
    view->setBounds (0, 0, baseWidth, baseHeight);
}

void MateoAudioProcessorEditor::setUiScale (float s)
{
    s = juce::jlimit (0.6f, 2.0f, s);
    proc.uiScale = s;
    view->setTransform (juce::AffineTransform::scale (s));
    setSize (juce::roundToInt (baseWidth * s), juce::roundToInt (baseHeight * s));
}

void MateoAudioProcessorEditor::selectModule (int module) { view->selectModule (module); }
void MateoAudioProcessorEditor::openSaveDialogForTest() { view->openSaveDialogForTest(); }

void MateoAudioProcessorEditor::timerCallback() { view->tick(); }
