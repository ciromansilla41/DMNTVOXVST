#pragma once
// Tabla unica de parametros: la usan el procesador (layout) y el editor (controles).

namespace vp
{
enum ParamId
{
    TUNE_ON, KEY, SCALE, SPEED, AMOUNT, SHIFT,
    GATE_ON, GATE_THR, GATE_REL,
    EQ_ON, LOWCUT, MUD, AIR,
    COMP_ON, COMP_THR, COMP_RATIO, COMP_GAIN,
    DS_ON, DS_FREQ, DS_AMT,
    DRV_ON, DRIVE, TONE,
    MOD_ON, DOUBLE, DLY_TIME, DLY_FB, DLY_MIX,
    VERB_ON, DECAY, PREDELAY, VERB_MIX,
    LIM_ON, CEIL, LIM_GAIN,
    NUM_PARAMS
};

enum Kind { Knob, Toggle, Choice };

struct Def
{
    const char* id;
    const char* name;
    Kind kind;
    float mn, mx, def;
    float centre;        // >0: curva logaritmica con ese valor en el centro del recorrido
    const char* unit;    // "%", "Hz", "dB", "ms", "s", "st", ":1", ""
    int module;
    const char* choices; // solo Choice, separado por |
};

inline constexpr int numModules = 9;
inline constexpr const char* moduleNames[numModules] =
    { "TUNE", "GATE", "EQ", "COMP", "DE-ESS", "DRIVE", "DOUBLE / DELAY", "VERB", "LIMIT" };

inline constexpr Def defs[NUM_PARAMS] =
{
    { "tune_on",  "On",       Toggle, 0, 1, 1, 0, "",   0, nullptr },
    { "key",      "Key",      Choice, 0, 11, 0, 0, "",  0, "C|C#|D|D#|E|F|F#|G|G#|A|A#|B" },
    { "scale",    "Scale",    Choice, 0, 2, 0, 0, "",   0, "Chromatic|Major|Minor" },
    { "speed",    "Speed",    Knob, 0, 1, 0.50f, 0, "%", 0, nullptr },
    { "amount",   "Amount",   Knob, 0, 1, 1.00f, 0, "%", 0, nullptr },
    { "shift",    "Shift",    Knob, -12, 12, 0.0f, 0, "st", 0, nullptr },

    { "gate_on",  "On",       Toggle, 0, 1, 1, 0, "",   1, nullptr },
    { "gate_thr", "Thresh",   Knob, -80, -20, -55.0f, 0, "dB", 1, nullptr },
    { "gate_rel", "Release",  Knob, 20, 500, 120.0f, 0, "ms", 1, nullptr },

    { "eq_on",    "On",       Toggle, 0, 1, 1, 0, "",   2, nullptr },
    { "lowcut",   "Low Cut",  Knob, 20, 300, 90.0f, 90, "Hz", 2, nullptr },
    { "mud",      "Mud",      Knob, -9, 0, -2.0f, 0, "dB", 2, nullptr },
    { "air",      "Air",      Knob, -6, 9, 2.0f, 0, "dB", 2, nullptr },

    { "comp_on",  "On",       Toggle, 0, 1, 1, 0, "",   3, nullptr },
    { "comp_thr", "Thresh",   Knob, -40, 0, -18.0f, 0, "dB", 3, nullptr },
    { "comp_ratio","Ratio",   Knob, 1, 10, 3.0f, 0, ":1", 3, nullptr },
    { "comp_gain","Gain",     Knob, 0, 12, 3.0f, 0, "dB", 3, nullptr },

    { "ds_on",    "On",       Toggle, 0, 1, 1, 0, "",   4, nullptr },
    { "ds_freq",  "Freq",     Knob, 4000, 10000, 6500.0f, 6500, "Hz", 4, nullptr },
    { "ds_amt",   "Amount",   Knob, 0, 1, 0.40f, 0, "%", 4, nullptr },

    { "drv_on",   "On",       Toggle, 0, 1, 1, 0, "",   5, nullptr },
    { "drive",    "Drive",    Knob, 0, 1, 0.20f, 0, "%", 5, nullptr },
    { "tone",     "Tone",     Knob, 0, 1, 0.85f, 0, "%", 5, nullptr },

    { "mod_on",   "On",       Toggle, 0, 1, 1, 0, "",   6, nullptr },
    { "double",   "Double",   Knob, 0, 1, 0.30f, 0, "%", 6, nullptr },
    { "dly_time", "Time",     Knob, 40, 800, 280.0f, 250, "ms", 6, nullptr },
    { "dly_fb",   "Feedback", Knob, 0, 0.9f, 0.30f, 0, "%", 6, nullptr },
    { "dly_mix",  "Delay",    Knob, 0, 1, 0.12f, 0, "%", 6, nullptr },

    { "verb_on",  "On",       Toggle, 0, 1, 1, 0, "",   7, nullptr },
    { "decay",    "Decay",    Knob, 0.3f, 10, 4.11f, 3.0f, "s", 7, nullptr },
    { "predelay", "Pre-Delay",Knob, 0, 200, 51.0f, 0, "ms", 7, nullptr },
    { "verb_mix", "Mix",      Knob, 0, 1, 0.51f, 0, "%", 7, nullptr },

    { "lim_on",   "On",       Toggle, 0, 1, 1, 0, "",   8, nullptr },
    { "ceil",     "Ceiling",  Knob, -12, 0, -1.0f, 0, "dB", 8, nullptr },
    { "lim_gain", "Gain",     Knob, -12, 18, 0.0f, 0, "dB", 8, nullptr },
};
} // namespace vp
