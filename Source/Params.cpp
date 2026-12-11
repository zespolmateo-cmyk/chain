#include "Params.h"
#include "DSP/Echo.h"

namespace mateo
{
namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using StrFn = std::function<juce::String (float, int)>;

    juce::String fmtPct (float v)    { return juce::String ((int) std::round (v)) + "%"; }
    juce::String fmtBipct (float v)  { const int i = (int) std::round (v); return (i > 0 ? "+" : "") + juce::String (i) + "%"; }
    juce::String fmtRatio (float v)  { return v >= 19.95f ? juce::String ("INF") : juce::String (v, 1) + ":1"; }
    juce::String fmtSec (float v)    { return juce::String (v, v < 1.0f ? 2 : 1) + " s"; }
    juce::String fmtRate (float v)   { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; }
    juce::String fmtPan (float v)
    {
        const int i = (int) std::round (v);
        if (i == 0) return "C";
        return (i < 0 ? "L" : "R") + juce::String (std::abs (i));
    }
    juce::String fmtOffset (float v) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " ms"; }

    void addFloat (Layout& l, const juce::String& id, const juce::String& name, float lo, float hi, float def,
                   float centre, std::function<juce::String (float)> fmt, float interval = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, interval);
        if (centre > lo && centre < hi) r.setSkewForCentre (centre);
        auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([fmt] (float v, int) { return fmt (v); });
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, attrs));
    }

    void addBool (Layout& l, const juce::String& id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }

    void addChoice (Layout& l, const juce::String& id, const juce::String& name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }
} // namespace

juce::String formatDb (float v) { return (v > 0.049f ? "+" : "") + juce::String (v, 1) + " dB"; }
juce::String formatHz (float v)
{
    if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
    return juce::String ((int) std::round (v)) + " Hz";
}
juce::String formatMs (float v)
{
    if (v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " s";
    return juce::String (v, v < 10.0f ? 1 : 0) + " ms";
}

const ModuleInfo& moduleInfo (int index)
{
    static const ModuleInfo infos[numModules] = {
        { "HEAT",    "Saturacja i barwa",          "heat_", "heat_on" },
        { "SHAPE",   "Korektor 5-pasmowy",         "eq_",   "eq_on" },
        { "GLUE",    "Kompresor opto",             "comp_", "comp_on" },
        { "MULTI-6", "Dynamika w 6 pasmach",       "mb_",   "mb_on" },
        { "MOTION",  "Chorus / Flanger / Phaser",  "mod_",  "mod_on" },
        { "ECHO",    "Delay z synchronizacj\xc4\x85", "dly_", "dly_on" },
        { "SPACE",   "Pog\xc5\x82os",              "rev_",  "rev_on" },
        { "IMAGE",   "Obraz stereo",               "img_",  "img_on" },
        { "FINISH",  "Limiter i g\xc5\x82o\xc5\x9bno\xc5\x9b\xc4\x87", "lim_", "lim_on" },
    };
    return infos[juce::jlimit (0, numModules - 1, index)];
}

juce::StringArray heatTypeNames()      { return { "TUBE", "TAPE", "SOLID", "DIODE" }; }
juce::StringArray heatCharacterNames() { return { "OFF", "DARK", "WARM", "BRIGHT" }; }
juce::StringArray eqTypeNames()        { return { "LOW SHELF", "BELL", "HIGH SHELF" }; }
juce::StringArray slopeNames()         { return { "12 dB", "24 dB" }; }
juce::StringArray motionTypeNames()    { return { "CHORUS", "FLANGER", "PHASER" }; }
juce::StringArray spaceTypeNames()     { return { "ROOM", "HALL", "CATHEDRAL", "PLATE" }; }

juce::StringArray echoDivisionNames()
{
    juce::StringArray s;
    for (int i = 0; i < Echo::numDivisions; ++i) s.add (Echo::divisionName (i));
    return s;
}

juce::StringArray targetNames()
{
    return { "Spotify  -14 LUFS", "YouTube  -14 LUFS", "Apple Music  -16 LUFS", utf8 ("Pop / g\xc5\x82o\xc5\x9bny  -11 LUFS"),
             "Klub / dance  -9 LUFS", "Radio / TV  -23 LUFS", "Podcast  -16 LUFS" };
}

float targetLufs (int index)
{
    static const float t[] = { -14.0f, -14.0f, -16.0f, -11.0f, -9.0f, -23.0f, -16.0f };
    return t[juce::jlimit (0, 6, index)];
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    Layout l;
    auto db = [] (float v) { return formatDb (v); };
    auto hz = [] (float v) { return formatHz (v); };
    auto ms = [] (float v) { return formatMs (v); };
    auto pct = [] (float v) { return fmtPct (v); };
    auto bip = [] (float v) { return fmtBipct (v); };

    // ---- global
    addFloat (l, "in_gain", "Input", -24.0f, 24.0f, 0.0f, 0.0f, db, 0.1f);
    addFloat (l, "out_gain", "Output", -24.0f, 24.0f, 0.0f, 0.0f, db, 0.1f);

    // ---- HEAT
    addBool   (l, "heat_on", "Heat On", true);
    addChoice (l, "heat_type", "Heat Type", heatTypeNames(), 0);
    addFloat  (l, "heat_drive", "Heat Drive", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "heat_tilt", "Heat Tilt", -100.0f, 100.0f, 0.0f, 0.0f, bip);
    addFloat  (l, "heat_weight", "Heat Weight", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "heat_overtones", "Heat Overtones", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "heat_mix", "Heat Mix", 0.0f, 100.0f, 100.0f, 0.0f, pct);
    addChoice (l, "heat_char", "Heat Character", heatCharacterNames(), 0);
    addBool   (l, "heat_match", "Heat Level Match", true);

    // ---- SHAPE
    addBool (l, "eq_on", "EQ On", true);
    const int   defType[5] = { 0, 1, 1, 1, 2 };
    const float defFreq[5] = { 80.0f, 250.0f, 1000.0f, 4000.0f, 10000.0f };
    for (int b = 1; b <= 5; ++b)
    {
        const juce::String p = "eq_b" + juce::String (b) + "_", n = "EQ " + juce::String (b) + " ";
        addBool   (l, p + "on", n + "On", true);
        addChoice (l, p + "type", n + "Type", eqTypeNames(), defType[b - 1]);
        addFloat  (l, p + "freq", n + "Freq", 20.0f, 20000.0f, defFreq[b - 1], 1000.0f, hz);
        addFloat  (l, p + "gain", n + "Gain", -18.0f, 18.0f, 0.0f, 0.0f, db, 0.1f);
        addFloat  (l, p + "q", n + "Q", 0.1f, 10.0f, 0.71f, 1.0f, [] (float v) { return juce::String (v, 2); });
    }
    addBool   (l, "eq_hpf_on", "HPF On", false);
    addFloat  (l, "eq_hpf_freq", "HPF Freq", 20.0f, 1000.0f, 30.0f, 120.0f, hz);
    addChoice (l, "eq_hpf_slope", "HPF Slope", slopeNames(), 0);
    addBool   (l, "eq_lpf_on", "LPF On", false);
    addFloat  (l, "eq_lpf_freq", "LPF Freq", 1000.0f, 20000.0f, 18000.0f, 6000.0f, hz);
    addChoice (l, "eq_lpf_slope", "LPF Slope", slopeNames(), 0);
    addFloat  (l, "eq_air", "EQ Air", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "eq_sub", "EQ Sub", 0.0f, 100.0f, 0.0f, 0.0f, pct);

    // ---- GLUE
    addBool  (l, "comp_on", "Glue On", false);
    addFloat (l, "comp_thresh", "Glue Threshold", -60.0f, 0.0f, -18.0f, 0.0f, db, 0.1f);
    addFloat (l, "comp_ratio", "Glue Ratio", 1.0f, 20.0f, 4.0f, 4.0f, [] (float v) { return fmtRatio (v); });
    addFloat (l, "comp_attack", "Glue Attack", 0.1f, 100.0f, 10.0f, 10.0f, ms);
    addFloat (l, "comp_release", "Glue Release", 10.0f, 1000.0f, 150.0f, 150.0f, ms);
    addFloat (l, "comp_makeup", "Glue Makeup", -12.0f, 24.0f, 0.0f, 0.0f, db, 0.1f);
    addFloat (l, "comp_mix", "Glue Mix", 0.0f, 100.0f, 100.0f, 0.0f, pct);
    addBool  (l, "comp_limit", "Glue Brick", false);

    // ---- MULTI-6
    addBool  (l, "mb_on", "Multi On", false);
    addFloat (l, "mb_x1", "Multi X1", 20.0f, 300.0f, 80.0f, 80.0f, hz);
    addFloat (l, "mb_x2", "Multi X2", 80.0f, 1000.0f, 250.0f, 250.0f, hz);
    addFloat (l, "mb_x3", "Multi X3", 250.0f, 4000.0f, 1000.0f, 1000.0f, hz);
    addFloat (l, "mb_x4", "Multi X4", 1000.0f, 10000.0f, 4000.0f, 3500.0f, hz);
    addFloat (l, "mb_x5", "Multi X5", 3000.0f, 18000.0f, 10000.0f, 8000.0f, hz);
    const float mbAtt[6] = { 25.0f, 15.0f, 10.0f, 5.0f, 3.0f, 2.0f };
    const float mbRel[6] = { 220.0f, 170.0f, 130.0f, 100.0f, 80.0f, 60.0f };
    for (int b = 1; b <= 6; ++b)
    {
        const juce::String p = "mb_b" + juce::String (b) + "_", n = "Band " + juce::String (b) + " ";
        addFloat (l, p + "thresh", n + "Threshold", -60.0f, 0.0f, 0.0f, 0.0f, db, 0.1f);
        addFloat (l, p + "ratio", n + "Ratio", 1.0f, 20.0f, 2.0f, 4.0f, [] (float v) { return fmtRatio (v); });
        addFloat (l, p + "gain", n + "Gain", -12.0f, 12.0f, 0.0f, 0.0f, db, 0.1f);
        addFloat (l, p + "attack", n + "Attack", 0.1f, 200.0f, mbAtt[b - 1], 15.0f, ms);
        addFloat (l, p + "release", n + "Release", 10.0f, 1000.0f, mbRel[b - 1], 150.0f, ms);
        addBool  (l, p + "solo", n + "Solo", false);
    }

    // ---- MOTION
    addBool   (l, "mod_on", "Motion On", false);
    addChoice (l, "mod_type", "Motion Type", motionTypeNames(), 0);
    addFloat  (l, "mod_rate", "Motion Rate", 0.02f, 10.0f, 0.8f, 1.0f, [] (float v) { return fmtRate (v); });
    addFloat  (l, "mod_depth", "Motion Depth", 0.0f, 100.0f, 50.0f, 0.0f, pct);
    addFloat  (l, "mod_fb", "Motion Feedback", 0.0f, 95.0f, 20.0f, 0.0f, pct);
    addFloat  (l, "mod_mix", "Motion Mix", 0.0f, 100.0f, 50.0f, 0.0f, pct);

    // ---- ECHO
    addBool   (l, "dly_on", "Echo On", false);
    addBool   (l, "dly_sync", "Echo Sync", true);
    addFloat  (l, "dly_time", "Echo Time", 1.0f, 2000.0f, 375.0f, 300.0f, ms);
    addChoice (l, "dly_div", "Echo Division", echoDivisionNames(), 4);
    addFloat  (l, "dly_fb", "Echo Feedback", 0.0f, 100.0f, 35.0f, 0.0f, pct);
    addFloat  (l, "dly_mix", "Echo Mix", 0.0f, 100.0f, 25.0f, 0.0f, pct);
    addBool   (l, "dly_pingpong", "Echo Ping-Pong", false);
    addFloat  (l, "dly_lowcut", "Echo Low Cut", 20.0f, 2000.0f, 150.0f, 200.0f, hz);
    addFloat  (l, "dly_highcut", "Echo High Cut", 1000.0f, 20000.0f, 8000.0f, 6000.0f, hz);
    addFloat  (l, "dly_tone", "Echo Tone", -100.0f, 100.0f, 0.0f, 0.0f, bip);
    addFloat  (l, "dly_drive", "Echo Drive", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "dly_wow", "Echo Wow", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "dly_wowrate", "Echo Wow Rate", 0.1f, 5.0f, 0.6f, 1.0f, [] (float v) { return fmtRate (v); });
    addFloat  (l, "dly_offset", "Echo L/R Offset", -50.0f, 50.0f, 0.0f, 0.0f, [] (float v) { return fmtOffset (v); }, 0.1f);
    addFloat  (l, "dly_width", "Echo Width", 0.0f, 150.0f, 100.0f, 0.0f, pct);
    addFloat  (l, "dly_duck", "Echo Duck", 0.0f, 100.0f, 0.0f, 0.0f, pct);
    addFloat  (l, "dly_duckrel", "Echo Duck Release", 20.0f, 1000.0f, 250.0f, 200.0f, ms);

    // ---- SPACE
    addBool   (l, "rev_on", "Space On", false);
    addChoice (l, "rev_type", "Space Type", spaceTypeNames(), 1);
    addFloat  (l, "rev_decay", "Space Decay", 0.1f, 10.0f, 2.0f, 2.0f, [] (float v) { return fmtSec (v); });
    addFloat  (l, "rev_predelay", "Space Pre-Delay", 0.0f, 200.0f, 20.0f, 40.0f, ms);
    addFloat  (l, "rev_damp", "Space Damp", 0.0f, 100.0f, 40.0f, 0.0f, pct);
    addFloat  (l, "rev_early", "Space Early", 0.0f, 100.0f, 50.0f, 0.0f, pct);
    addFloat  (l, "rev_lowcut", "Space Low Cut", 20.0f, 1000.0f, 120.0f, 150.0f, hz);
    addFloat  (l, "rev_mix", "Space Mix", 0.0f, 100.0f, 20.0f, 0.0f, pct);
    addBool   (l, "rev_freeze", "Space Freeze", false);

    // ---- IMAGE
    addBool  (l, "img_on", "Image On", true);
    addFloat (l, "img_width", "Image Width", 0.0f, 200.0f, 100.0f, 0.0f, pct);
    addBool  (l, "img_monobass_on", "Mono Bass On", false);
    addFloat (l, "img_monobass", "Mono Bass Freq", 20.0f, 500.0f, 120.0f, 120.0f, hz);
    addFloat (l, "img_x1", "Image X1", 40.0f, 1000.0f, 250.0f, 250.0f, hz);
    addFloat (l, "img_x2", "Image X2", 1000.0f, 12000.0f, 4000.0f, 4000.0f, hz);
    const char* bandIds[3] = { "low", "mid", "high" };
    const char* bandNames[3] = { "Low", "Mid", "High" };
    for (int b = 0; b < 3; ++b)
    {
        addFloat (l, juce::String ("img_") + bandIds[b] + "_w", juce::String ("Image ") + bandNames[b] + " Width",
                  0.0f, 200.0f, 100.0f, 0.0f, pct);
        addFloat (l, juce::String ("img_") + bandIds[b] + "_pan", juce::String ("Image ") + bandNames[b] + " Pan",
                  -100.0f, 100.0f, 0.0f, 0.0f, [] (float v) { return fmtPan (v); });
    }

    // ---- FINISH
    addBool   (l, "lim_on", "Finish On", false);
    addFloat  (l, "lim_drive", "Finish Drive", 0.0f, 24.0f, 0.0f, 0.0f, db, 0.1f);
    addFloat  (l, "lim_ceiling", "Finish Ceiling", -12.0f, 0.0f, -1.0f, 0.0f, [] (float v) { return juce::String (v, 1) + " dBTP"; }, 0.1f);
    addFloat  (l, "lim_release", "Finish Release", 1.0f, 1000.0f, 80.0f, 80.0f, ms);
    addChoice (l, "lim_target", "Finish Target", targetNames(), 0);

    return l;
}
} // namespace mateo
