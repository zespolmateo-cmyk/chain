// Offline test: runs audio through Mateo Studio Chain and renders GUI screenshots.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <chrono>
#include <iostream>

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  [OK]   " : "  [FAIL] ") << what << std::endl;
    if (! ok) ++failures;
}

/** Music-like test signal: pink-ish noise, a bass line and a kick. */
void makeSignal (juce::AudioBuffer<float>& b, double fs, int offset, float gain)
{
    static juce::Random rnd (42);
    static float p0 = 0, p1 = 0, p2 = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (offset + i) / fs;
        const float w = rnd.nextFloat() * 2.0f - 1.0f;
        p0 = 0.99765f * p0 + w * 0.0990460f;
        p1 = 0.96300f * p1 + w * 0.2965164f;
        p2 = 0.57000f * p2 + w * 1.0526913f;
        const float pink = (p0 + p1 + p2 + w * 0.1848f) * 0.12f;
        const float beat = (float) std::fmod (t, 0.5);
        const float kick = std::exp (-beat * 18.0f) * std::sin (2.0f * 3.14159f * (55.0f + 90.0f * std::exp (-beat * 30.0f)) * beat) * 0.6f;
        const float bass = 0.18f * std::sin (2.0f * 3.14159f * 82.4f * (float) t);
        const float l = gain * (pink + kick + bass + 0.05f * std::sin (2.0f * 3.14159f * 660.0f * (float) t));
        const float r = gain * (pink * 0.8f + kick + bass + 0.05f * std::sin (2.0f * 3.14159f * 990.0f * (float) t));
        b.setSample (0, i, l);
        b.setSample (1, i, r);
    }
}

struct Stats { float peak = 0, rms = 0; bool finite = true; };

Stats run (MateoAudioProcessor& p, double seconds, float gain, int block = 512)
{
    const double fs = p.getCurrentSampleRate();
    juce::AudioBuffer<float> b (2, block);
    juce::MidiBuffer midi;
    Stats s;
    double sq = 0; long n = 0;
    const int total = (int) (seconds * fs);
    for (int pos = 0; pos < total; pos += block)
    {
        makeSignal (b, fs, pos, gain);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
            {
                const float v = b.getSample (c, i);
                if (! std::isfinite (v)) s.finite = false;
                s.peak = std::max (s.peak, std::abs (v));
                sq += (double) v * v; ++n;
            }
    }
    s.rms = (float) std::sqrt (sq / std::max (1L, n));
    return s;
}

void setP (MateoAudioProcessor& p, const juce::String& id, float v) { p.setParam (id, v); }

void savePng (juce::Component& c, const juce::File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, out);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::String ("/tmp/mateo_shots"));
    outDir.createDirectory();

    auto proc = std::make_unique<MateoAudioProcessor>();
    const double fs = 48000.0;
    proc->setPlayConfigDetails (2, 2, fs, 512);
    proc->prepareToPlay (fs, 512);
    std::cout << "Latency: " << proc->getLatencySamples() << " samples" << std::endl;

    // 1) default state must be transparent apart from the latency
    {
        const int block = 512, lat = proc->getLatencySamples();
        juce::AudioBuffer<float> in (2, block * 40), b (2, block);
        makeSignal (in, fs, 0, 0.3f);
        juce::MidiBuffer midi;
        double err = 0, ref = 0;
        for (int k = 0; k < 40; ++k)
        {
            b.copyFrom (0, 0, in, 0, k * block, block);
            b.copyFrom (1, 0, in, 1, k * block, block);
            proc->processBlock (b, midi);
            for (int i = 0; i < block; ++i)
            {
                const int src = k * block + i - lat;
                if (src < 0) continue;
                for (int c = 0; c < 2; ++c)
                {
                    const double d = b.getSample (c, i) - in.getSample (c, src);
                    err += d * d; ref += (double) in.getSample (c, src) * in.getSample (c, src);
                }
            }
        }
        const double errDb = 10.0 * std::log10 (err / ref + 1e-30);
        check (errDb < -100.0, "default chain is transparent (error " + juce::String (errDb, 1) + " dB)");
    }

    // 2) loudness meter calibration: 1 kHz sine at -20 dBFS in both channels -> -20 LUFS
    {
        proc->loudness.reset();
        const int n = (int) (fs * 5.0);
        std::vector<float> l ((size_t) n), r ((size_t) n);
        for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = 0.1f * (float) std::sin (2.0 * mateo::kPi * 997.0 * i / fs);
        proc->loudness.process (l.data(), r.data(), n);
        const float I = proc->loudness.integrated.load(), tp = proc->loudness.truePeakMax.load();
        check (std::abs (I + 20.0f) < 0.15f, "integrated loudness of -20 dBFS sine = " + juce::String (I, 2) + " LUFS");
        check (std::abs (tp + 20.0f) < 0.2f, "true peak of -20 dBFS sine = " + juce::String (tp, 2) + " dBTP");
        proc->loudness.reset();
    }

    // 3) every module preset: finite output, sensible level
    for (int m = 0; m < mateo::numModules; ++m)
    {
        const auto& list = mateo::modulePresets (m);
        for (int i = 0; i < (int) list.size(); ++i)
        {
            proc->resetAll();
            proc->applyModulePreset (m, i);
            auto s = run (*proc, 3.0, 0.4f);
            const bool ok = s.finite && s.peak < 8.0f && s.rms > 1.0e-4f;
            check (ok, juce::String (mateo::moduleInfo (m).name) + " / " + juce::String::fromUTF8 (list[(size_t) i].name)
                           + "  peak " + juce::String (mateo::gainToDb (s.peak), 1) + " dB, rms " + juce::String (mateo::gainToDb (s.rms), 1) + " dB");
        }
    }

    // 4) extremes: everything on, max settings
    {
        proc->resetAll();
        for (auto* prm : proc->getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                if (rp->getParameterID().endsWith ("_on")) rp->setValueNotifyingHost (1.0f);
        setP (*proc, "heat_drive", 100); setP (*proc, "comp_thresh", -60); setP (*proc, "comp_ratio", 20);
        setP (*proc, "dly_fb", 100); setP (*proc, "dly_drive", 100); setP (*proc, "rev_decay", 10); setP (*proc, "rev_mix", 100);
        setP (*proc, "mod_type", 1); setP (*proc, "mod_fb", 95); setP (*proc, "eq_b3_gain", 18); setP (*proc, "eq_b3_q", 10);
        setP (*proc, "lim_drive", 24); setP (*proc, "img_width", 200);
        auto s = run (*proc, 8.0, 0.9f);
        check (s.finite, "extreme settings stay finite");
        check (s.peak <= mateo::dbToGain (-1.0f) * 1.001f, "limiter ceiling respected at extremes, peak " + juce::String (mateo::gainToDb (s.peak), 2) + " dB");
        setP (*proc, "rev_freeze", 1);
        s = run (*proc, 6.0, 0.9f);
        check (s.finite, "freeze stays finite");
    }

    // 5) limiter true-peak control
    {
        proc->resetAll();
        setP (*proc, "lim_on", 1); setP (*proc, "lim_drive", 12); setP (*proc, "lim_ceiling", -1.0f);
        proc->loudness.resetRequest.store (true);
        run (*proc, 10.0, 0.5f);
        const float tp = proc->loudness.truePeakMax.load();
        check (tp <= -0.7f, "limiter output true peak " + juce::String (tp, 2) + " dBTP (ceiling -1.0)");
    }

    // 6) loudness match
    {
        proc->resetAll();
        setP (*proc, "lim_target", 0);
        proc->loudness.resetRequest.store (true);
        run (*proc, 8.0, 0.2f);
        const float before = proc->loudness.integrated.load();
        proc->matchLoudness();
        run (*proc, 0.2, 0.2f);
        proc->loudness.resetRequest.store (true);
        run (*proc, 10.0, 0.2f);
        const float after = proc->loudness.integrated.load();
        check (std::abs (after + 14.0f) < 1.5f, "match to -14 LUFS: before " + juce::String (before, 1) + ", after " + juce::String (after, 1));
    }

    // 7) state save / restore and A/B
    {
        proc->resetAll();
        setP (*proc, "comp_thresh", -30.0f);
        juce::MemoryBlock mb;
        proc->getStateInformation (mb);
        setP (*proc, "comp_thresh", -5.0f);
        proc->setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (proc->value ("comp_thresh") + 30.0f) < 0.05f, "state restore");
        proc->switchAB (1);
        setP (*proc, "comp_thresh", -10.0f);
        proc->switchAB (0);
        const bool a = std::abs (proc->value ("comp_thresh") + 30.0f) < 0.05f;
        proc->switchAB (1);
        const bool b = std::abs (proc->value ("comp_thresh") + 10.0f) < 0.05f;
        check (a && b, "A/B switching keeps both settings");
        proc->switchAB (0);
    }

    // 7b) user presets
    {
        const auto folder = proc->getUserPresetFolder();
        const bool existed = folder.exists();
        proc->resetAll();
        setP (*proc, "rev_on", 1); setP (*proc, "rev_decay", 4.5f);
        const bool saved = proc->saveUserPreset (juce::String::fromUTF8 ("Test wokal ąę"));
        proc->resetAll();
        const int idx = proc->getUserPresetNames().indexOf (juce::String::fromUTF8 ("Test wokal ąę"));
        const bool loaded = idx >= 0 && proc->loadUserPreset (idx);
        check (saved && loaded && std::abs (proc->value ("rev_decay") - 4.5f) < 0.01f && proc->value ("rev_on") > 0.5f,
               "user preset save / load (" + folder.getFullPathName() + ")");
        folder.getChildFile (juce::String::fromUTF8 ("Test wokal ąę") + ".mateopreset").deleteFile();
        if (! existed) folder.getParentDirectory().deleteRecursively();
    }

    // 8) CPU: global presets, real-time factor
    for (int g = 0; g < (int) mateo::globalPresets().size(); ++g)
    {
        proc->applyGlobalPreset (g);
        const auto t0 = std::chrono::steady_clock::now();
        auto s = run (*proc, 10.0, 0.3f);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (s.finite, juce::String::fromUTF8 (mateo::globalPresets()[(size_t) g].name) + ": 10 s audio in "
                             + juce::String (secs * 1000.0, 0) + " ms (" + juce::String (100.0 * secs / 10.0, 1) + "% of one core)");
    }

    // 9) GUI screenshots
    {
        proc->applyGlobalPreset (3);
        setP (*proc, "dly_on", 1); setP (*proc, "rev_on", 1); setP (*proc, "mod_on", 1);
        auto* ed = dynamic_cast<MateoAudioProcessorEditor*> (proc->createEditor());
        for (int m = 0; m < mateo::numModules; ++m)
        {
            ed->selectModule (m);
            for (int k = 0; k < 12; ++k) { run (*proc, 0.05, 0.3f); ed->tickForTest(); }
            savePng (*ed, outDir.getChildFile ("module_" + juce::String (m + 1) + "_" + juce::String (mateo::moduleInfo (m).name) + ".png"));
        }
        proc->eqGraphView = false;
        ed->selectModule (0);
        ed->selectModule (1);
        for (int k = 0; k < 6; ++k) { run (*proc, 0.05, 0.3f); ed->tickForTest(); }
        savePng (*ed, outDir.getChildFile ("module_2_SHAPE_knobs.png"));
        delete ed;
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " TEST(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
