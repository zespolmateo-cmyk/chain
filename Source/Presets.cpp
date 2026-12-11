#include "Presets.h"
#include "Params.h"

namespace mateo
{
const std::vector<Preset>& modulePresets (int module)
{
    static const std::vector<Preset> heat {
        { "Czysty", {} },
        { "Ciepła lampa",     { { "heat_type", 0 }, { "heat_drive", 35 }, { "heat_weight", 20 }, { "heat_char", 2 } } },
        { "Taśma 15 ips",     { { "heat_type", 1 }, { "heat_drive", 45 }, { "heat_tilt", -10 }, { "heat_weight", 15 } } },
        { "Wokal z pazurem",  { { "heat_type", 2 }, { "heat_drive", 50 }, { "heat_overtones", 30 }, { "heat_tilt", 15 } } },
        { "Blask góry",       { { "heat_type", 0 }, { "heat_drive", 18 }, { "heat_overtones", 45 }, { "heat_char", 3 } } },
        { "Gruby bas",        { { "heat_type", 3 }, { "heat_drive", 40 }, { "heat_weight", 45 }, { "heat_char", 1 } } },
        { "Równoległy ogień", { { "heat_type", 2 }, { "heat_drive", 80 }, { "heat_mix", 35 } } },
    };

    static const std::vector<Preset> shape {
        { "Płasko", {} },
        { "Wokal - obecność", { { "eq_hpf_on", 1 }, { "eq_hpf_freq", 90 }, { "eq_hpf_slope", 1 },
                                { "eq_b2_gain", -2 }, { "eq_b2_freq", 300 }, { "eq_b2_q", 1.0f },
                                { "eq_b4_gain", 2.5f }, { "eq_b4_freq", 3500 }, { "eq_b4_q", 0.9f }, { "eq_air", 30 } } },
        { "Mix bus - uśmiech", { { "eq_b1_gain", 1.5f }, { "eq_b1_freq", 60 }, { "eq_b5_gain", 1.5f }, { "eq_b5_freq", 12000 }, { "eq_air", 20 } } },
        { "Master - porządki", { { "eq_hpf_on", 1 }, { "eq_hpf_freq", 25 }, { "eq_hpf_slope", 1 }, { "eq_b2_gain", -1 },
                                 { "eq_b2_freq", 220 }, { "eq_b2_q", 1.2f }, { "eq_air", 15 }, { "eq_sub", 10 } } },
        { "Mniej błota",       { { "eq_b2_gain", -3 }, { "eq_b2_freq", 350 }, { "eq_b2_q", 1.4f }, { "eq_b3_gain", -1.5f }, { "eq_b3_freq", 800 } } },
        { "Radio lo-fi",       { { "eq_hpf_on", 1 }, { "eq_hpf_freq", 400 }, { "eq_hpf_slope", 1 }, { "eq_lpf_on", 1 },
                                 { "eq_lpf_freq", 3500 }, { "eq_lpf_slope", 1 }, { "eq_b3_gain", 4 }, { "eq_b3_freq", 1500 } } },
    };

    static const std::vector<Preset> glue {
        { "Wokal - gładko",      { { "comp_thresh", -24 }, { "comp_ratio", 3 }, { "comp_attack", 15 }, { "comp_release", 150 }, { "comp_makeup", 4 } } },
        { "Mix bus - klej",      { { "comp_thresh", -16 }, { "comp_ratio", 2 }, { "comp_attack", 30 }, { "comp_release", 200 }, { "comp_makeup", 1.5f } } },
        { "Bębny - równolegle",  { { "comp_thresh", -30 }, { "comp_ratio", 8 }, { "comp_attack", 1 }, { "comp_release", 60 }, { "comp_makeup", 8 }, { "comp_mix", 40 } } },
        { "Master - delikatnie", { { "comp_thresh", -12 }, { "comp_ratio", 1.5f }, { "comp_attack", 30 }, { "comp_release", 300 }, { "comp_makeup", 1 } } },
        { "Bas - równo",         { { "comp_thresh", -20 }, { "comp_ratio", 4 }, { "comp_attack", 20 }, { "comp_release", 120 }, { "comp_makeup", 3 } } },
        { "Ściana (BRICK)",      { { "comp_limit", 1 }, { "comp_thresh", -6 }, { "comp_release", 80 } } },
    };

    static const std::vector<Preset> multi {
        { "Neutralny", {} },
        { "De-esser",         { { "mb_b5_thresh", -32 }, { "mb_b5_ratio", 6 }, { "mb_b5_attack", 1 }, { "mb_b5_release", 60 } } },
        { "Zwarty dół",       { { "mb_b1_thresh", -24 }, { "mb_b1_ratio", 4 }, { "mb_b2_thresh", -22 }, { "mb_b2_ratio", 3 } } },
        { "Mniej błota",      { { "mb_b3_thresh", -26 }, { "mb_b3_ratio", 3 } } },
        { "Master - gęsto",   { { "mb_b1_thresh", -20 }, { "mb_b2_thresh", -20 }, { "mb_b3_thresh", -20 }, { "mb_b4_thresh", -20 },
                                { "mb_b5_thresh", -20 }, { "mb_b6_thresh", -20 }, { "mb_b1_ratio", 2 }, { "mb_b2_ratio", 2 },
                                { "mb_b3_ratio", 2 }, { "mb_b4_ratio", 2 }, { "mb_b5_ratio", 2 }, { "mb_b6_ratio", 2 } } },
        { "Wokal - kontrola", { { "mb_b3_thresh", -24 }, { "mb_b3_ratio", 2.5f }, { "mb_b4_thresh", -26 }, { "mb_b4_ratio", 3 },
                                { "mb_b5_thresh", -30 }, { "mb_b5_ratio", 4 } } },
    };

    static const std::vector<Preset> motion {
        { "Chorus delikatny",    { { "mod_type", 0 }, { "mod_rate", 0.6f }, { "mod_depth", 35 }, { "mod_fb", 10 }, { "mod_mix", 30 } } },
        { "Chorus szeroki",      { { "mod_type", 0 }, { "mod_rate", 0.35f }, { "mod_depth", 80 }, { "mod_fb", 20 }, { "mod_mix", 50 } } },
        { "Flanger odrzutowiec", { { "mod_type", 1 }, { "mod_rate", 0.15f }, { "mod_depth", 85 }, { "mod_fb", 75 }, { "mod_mix", 50 } } },
        { "Phaser wolny",        { { "mod_type", 2 }, { "mod_rate", 0.25f }, { "mod_depth", 70 }, { "mod_fb", 50 }, { "mod_mix", 50 } } },
        { "Phaser szybki",       { { "mod_type", 2 }, { "mod_rate", 3.5f }, { "mod_depth", 50 }, { "mod_fb", 30 }, { "mod_mix", 50 } } },
    };

    static const std::vector<Preset> echo {
        { "Ćwierćnuty",         { { "dly_sync", 1 }, { "dly_div", 4 }, { "dly_fb", 35 }, { "dly_mix", 25 } } },
        { "Ping-pong 1/8 D",    { { "dly_div", 8 }, { "dly_pingpong", 1 }, { "dly_fb", 45 }, { "dly_mix", 30 } } },
        { "Slapback",           { { "dly_sync", 0 }, { "dly_time", 110 }, { "dly_fb", 8 }, { "dly_mix", 30 }, { "dly_highcut", 5000 } } },
        { "Stara taśma",        { { "dly_div", 5 }, { "dly_wow", 35 }, { "dly_wowrate", 0.8f }, { "dly_drive", 35 }, { "dly_tone", -40 },
                                  { "dly_fb", 50 }, { "dly_mix", 30 } } },
        { "Wokal z duckingiem", { { "dly_div", 4 }, { "dly_fb", 35 }, { "dly_mix", 30 }, { "dly_duck", 70 }, { "dly_duckrel", 300 } } },
        { "Szerokie echo",      { { "dly_div", 7 }, { "dly_offset", 15 }, { "dly_width", 150 }, { "dly_fb", 40 }, { "dly_mix", 25 } } },
    };

    static const std::vector<Preset> space {
        { "Mały pokój",      { { "rev_type", 0 }, { "rev_decay", 0.6f }, { "rev_predelay", 5 }, { "rev_mix", 15 }, { "rev_early", 70 } } },
        { "Sala koncertowa", { { "rev_type", 1 }, { "rev_decay", 2.4f }, { "rev_predelay", 25 }, { "rev_mix", 20 } } },
        { "Katedra",         { { "rev_type", 2 }, { "rev_decay", 6 }, { "rev_predelay", 40 }, { "rev_damp", 30 }, { "rev_mix", 30 } } },
        { "Płyta wokalna",   { { "rev_type", 3 }, { "rev_decay", 1.8f }, { "rev_predelay", 30 }, { "rev_damp", 20 }, { "rev_lowcut", 200 }, { "rev_mix", 18 } } },
        { "Ambient 10 s",    { { "rev_type", 2 }, { "rev_decay", 10 }, { "rev_predelay", 60 }, { "rev_damp", 35 }, { "rev_mix", 45 } } },
    };

    static const std::vector<Preset> image {
        { "Neutralny", {} },
        { "Mono bas 120 Hz", { { "img_monobass_on", 1 }, { "img_monobass", 120 } } },
        { "Szeroka góra",    { { "img_high_w", 150 }, { "img_mid_w", 110 }, { "img_low_w", 80 }, { "img_monobass_on", 1 }, { "img_monobass", 120 } } },
        { "Szeroki mix",     { { "img_width", 130 }, { "img_monobass_on", 1 }, { "img_monobass", 150 } } },
        { "Węższy",          { { "img_width", 70 } } },
        { "Mono (test)",     { { "img_width", 0 } } },
    };

    static const std::vector<Preset> finish {
        { "Streaming -14",   { { "lim_target", 0 }, { "lim_ceiling", -1.0f }, { "lim_release", 120 } } },
        { "Klub -9",         { { "lim_target", 4 }, { "lim_ceiling", -0.3f }, { "lim_release", 50 }, { "lim_drive", 6 } } },
        { "Głośny pop -11",  { { "lim_target", 3 }, { "lim_ceiling", -0.5f }, { "lim_release", 80 }, { "lim_drive", 4 } } },
        { "Apple Music -16", { { "lim_target", 2 }, { "lim_ceiling", -1.0f }, { "lim_release", 150 } } },
        { "Bezpiecznik",     { { "lim_ceiling", -0.3f }, { "lim_release", 50 } } },
    };

    static const std::vector<Preset> empty;

    switch (module)
    {
        case modHeat:   return heat;
        case modShape:  return shape;
        case modGlue:   return glue;
        case modMulti:  return multi;
        case modMotion: return motion;
        case modEcho:   return echo;
        case modSpace:  return space;
        case modImage:  return image;
        case modFinish: return finish;
        default:        return empty;
    }
}

const std::vector<Preset>& globalPresets()
{
    static const std::vector<Preset> presets {
        { "Czysty start", {} },
        { "Wokal - polerka", {
            { "heat_on", 1 }, { "heat_type", 0 }, { "heat_drive", 25 }, { "heat_weight", 10 }, { "heat_char", 2 },
            { "eq_hpf_on", 1 }, { "eq_hpf_freq", 90 }, { "eq_hpf_slope", 1 }, { "eq_b2_gain", -2 }, { "eq_b2_freq", 300 },
            { "eq_b4_gain", 2.5f }, { "eq_b4_freq", 3500 }, { "eq_air", 25 },
            { "comp_on", 1 }, { "comp_thresh", -24 }, { "comp_ratio", 3 }, { "comp_attack", 15 }, { "comp_release", 150 }, { "comp_makeup", 4 },
            { "mb_on", 1 }, { "mb_b5_thresh", -32 }, { "mb_b5_ratio", 6 }, { "mb_b5_attack", 1 }, { "mb_b5_release", 60 },
            { "dly_on", 1 }, { "dly_div", 4 }, { "dly_fb", 30 }, { "dly_mix", 15 }, { "dly_duck", 70 },
            { "rev_on", 1 }, { "rev_type", 3 }, { "rev_decay", 1.8f }, { "rev_predelay", 30 }, { "rev_mix", 14 }, { "rev_lowcut", 200 } } },
        { "Mix bus", {
            { "heat_on", 1 }, { "heat_type", 1 }, { "heat_drive", 20 },
            { "eq_b1_gain", 1.5f }, { "eq_b1_freq", 60 }, { "eq_b5_gain", 1.5f }, { "eq_b5_freq", 12000 }, { "eq_air", 15 },
            { "comp_on", 1 }, { "comp_thresh", -16 }, { "comp_ratio", 2 }, { "comp_attack", 30 }, { "comp_release", 200 }, { "comp_makeup", 1.5f },
            { "img_monobass_on", 1 }, { "img_monobass", 100 } } },
        { "Master streaming", {
            { "heat_on", 1 }, { "heat_type", 0 }, { "heat_drive", 12 },
            { "eq_hpf_on", 1 }, { "eq_hpf_freq", 25 }, { "eq_hpf_slope", 1 }, { "eq_b2_gain", -1 }, { "eq_b2_freq", 220 }, { "eq_air", 15 },
            { "comp_on", 1 }, { "comp_thresh", -12 }, { "comp_ratio", 1.5f }, { "comp_attack", 30 }, { "comp_release", 300 }, { "comp_makeup", 1 },
            { "mb_on", 1 }, { "mb_b1_thresh", -18 }, { "mb_b2_thresh", -18 }, { "mb_b3_thresh", -18 }, { "mb_b4_thresh", -18 },
            { "mb_b5_thresh", -18 }, { "mb_b6_thresh", -18 },
            { "mb_b1_ratio", 1.6f }, { "mb_b2_ratio", 1.6f }, { "mb_b3_ratio", 1.6f }, { "mb_b4_ratio", 1.6f }, { "mb_b5_ratio", 1.6f }, { "mb_b6_ratio", 1.6f },
            { "img_monobass_on", 1 }, { "img_monobass", 120 }, { "img_width", 110 },
            { "lim_on", 1 }, { "lim_target", 0 }, { "lim_ceiling", -1.0f }, { "lim_drive", 4 }, { "lim_release", 120 } } },
        { "Master klub", {
            { "heat_on", 1 }, { "heat_type", 2 }, { "heat_drive", 20 },
            { "eq_hpf_on", 1 }, { "eq_hpf_freq", 25 }, { "eq_hpf_slope", 1 }, { "eq_sub", 20 }, { "eq_air", 15 },
            { "comp_on", 1 }, { "comp_thresh", -14 }, { "comp_ratio", 2 }, { "comp_attack", 20 }, { "comp_release", 150 }, { "comp_makeup", 2 },
            { "mb_on", 1 }, { "mb_b1_thresh", -24 }, { "mb_b1_ratio", 4 }, { "mb_b2_thresh", -22 }, { "mb_b2_ratio", 3 },
            { "img_monobass_on", 1 }, { "img_monobass", 150 },
            { "lim_on", 1 }, { "lim_target", 4 }, { "lim_ceiling", -0.3f }, { "lim_drive", 8 }, { "lim_release", 50 } } },
    };
    return presets;
}
} // namespace mateo
