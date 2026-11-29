#pragma once
// Tabla unica de parametros (procesador + editor) y presets de fabrica.

namespace vp
{
enum ParamId
{
    AT_ON, MODE, KEY, SCALE, RETUNE, FLEX, HUMAN, SHIFT,
    NR_ON, NR_AMT, NR_SENS,
    RV_ON, RV_COMP, RV_GATE,
    DS_ON, DS_FREQ, DS_AMT,
    EQ_ON, EQ_HPF, EQ_LOW, EQ_MUD, EQ_PRES,
    AIR_ON, AIR_AMT, AIR_FRESH,
    COMP_ON, COMP_THR, COMP_RATIO, COMP_ATK, COMP_REL, COMP_GAIN, COMP_MIX,
    DBL_ON, DBL_SPREAD, DBL_WIDTH, DBL_MIX,
    CHO_ON, CHO_RATE, CHO_DEPTH, CHO_MIX,
    DLY_ON, DLY_TIME, DLY_FB, DLY_MIX,
    VERB_ON, VERB_SIZE, VERB_DAMP, VERB_MIX,
    IN_GAIN, OUT_GAIN, MIX, LIM_ON, LIM_GAIN, LIM_CEIL,
    NUM_PARAMS
};

// Knob: perilla continua | Toggle: on/off | Choice: lista desplegable | Stepped: perilla por pasos | Radio: botones
enum Kind { Knob, Toggle, Choice, Stepped, Radio };

struct Def
{
    const char* id;
    const char* name;
    Kind kind;
    float mn, mx, def;
    float centre;        // >0: recorrido logaritmico con ese valor en el centro
    const char* unit;    // "%", "Hz", "dB", "ms", "st", ":1", ""
    const char* choices; // para Choice / Stepped / Radio, separado por |
};

inline constexpr Def defs[NUM_PARAMS] =
{
    { "at_on",     "Autotune On", Toggle, 0, 1, 1, 0, "", nullptr },
    { "mode",      "Mode",        Radio,  0, 2, 0, 0, "", "CLASSIC|AUTO|CHROMA" },
    { "key",       "Key",         Choice, 0, 11, 0, 0, "", "C|C#|D|D#|E|F|F#|G|G#|A|A#|B" },
    { "scale",     "Scale",       Choice, 0, 3, 0, 0, "", "MAJOR|MINOR|PENT MINOR|PENT MAJOR" },
    { "retune",    "Retune Speed",Knob, 1, 400, 20.0f, 40, "ms", nullptr },
    { "flex",      "Flex-Tune",   Knob, 0, 1, 1.0f, 0, "%", nullptr },
    { "human",     "Humanize",    Knob, 0, 1, 0.30f, 0, "%", nullptr },
    { "shift",     "Shift",       Knob, -12, 12, 0.0f, 0, "st", nullptr },

    { "nr_on",     "Noise Remover On", Toggle, 0, 1, 1, 0, "", nullptr },
    { "nr_amt",    "Reduction",   Knob, 0, 1, 0.30f, 0, "%", nullptr },
    { "nr_sens",   "Sensitivity", Knob, 0, 1, 0.50f, 0, "%", nullptr },

    { "rv_on",     "R-Vox On",    Toggle, 0, 1, 1, 0, "", nullptr },
    { "rv_comp",   "Comp",        Knob, 0, 1, 0.40f, 0, "%", nullptr },
    { "rv_gate",   "Gate",        Knob, 0, 1, 0.0f, 0, "%", nullptr },

    { "ds_on",     "De-Esser On", Toggle, 0, 1, 1, 0, "", nullptr },
    { "ds_freq",   "Frequency",   Knob, 3000, 10000, 6500.0f, 6000.0f, "Hz", nullptr },
    { "ds_amt",    "Amount",      Knob, 0, 1, 0.40f, 0, "%", nullptr },

    { "eq_on",     "EQ On",       Toggle, 0, 1, 1, 0, "", nullptr },
    { "eq_hpf",    "Low Cut",     Knob, 20, 300, 80.0f, 80.0f, "Hz", nullptr },
    { "eq_low",    "Low",         Knob, -12, 12, 0.0f, 0, "dB", nullptr },
    { "eq_mud",    "Body",        Knob, -12, 12, 0.0f, 0, "dB", nullptr },
    { "eq_pres",   "Presence",    Knob, -12, 12, 0.0f, 0, "dB", nullptr },

    { "air_on",    "Air On",      Toggle, 0, 1, 1, 0, "", nullptr },
    { "air_amt",   "Air",         Knob, 0, 1, 0.30f, 0, "%", nullptr },
    { "air_fresh", "Fresh",       Knob, 0, 1, 0.20f, 0, "%", nullptr },

    { "comp_on",   "Compresor On",Toggle, 0, 1, 1, 0, "", nullptr },
    { "comp_thr",  "Threshold",   Knob, -40, 0, -18.0f, 0, "dB", nullptr },
    { "comp_ratio","Ratio",       Knob, 1, 10, 4.0f, 0, ":1", nullptr },
    { "comp_atk",  "Attack",      Knob, 0.5f, 60, 8.0f, 8.0f, "ms", nullptr },
    { "comp_rel",  "Release",     Knob, 20, 600, 120.0f, 120.0f, "ms", nullptr },
    { "comp_gain", "Make Up",     Knob, 0, 12, 3.0f, 0, "dB", nullptr },
    { "comp_mix",  "Mix",         Knob, 0, 1, 1.0f, 0, "%", nullptr },

    { "dbl_on",    "Doubler On",  Toggle, 0, 1, 1, 0, "", nullptr },
    { "dbl_spread","Spread",      Knob, 0, 1, 0.50f, 0, "%", nullptr },
    { "dbl_width", "Width",       Knob, 0, 1, 0.80f, 0, "%", nullptr },
    { "dbl_mix",   "Mix",         Knob, 0, 1, 0.20f, 0, "%", nullptr },

    { "cho_on",    "Chorus On",   Toggle, 0, 1, 1, 0, "", nullptr },
    { "cho_rate",  "Rate",        Knob, 0.1f, 5, 1.2f, 1.0f, "Hz", nullptr },
    { "cho_depth", "Depth",       Knob, 0, 1, 0.40f, 0, "%", nullptr },
    { "cho_mix",   "Mix",         Knob, 0, 1, 0.50f, 0, "%", nullptr },

    { "dly_on",    "Delay On",    Toggle, 0, 1, 1, 0, "", nullptr },
    { "dly_time",  "Time",        Stepped, 0, 7, 4, 0, "", "1/16|1/8T|1/8|1/8D|1/4|1/4D|1/2|1 BAR" },
    { "dly_fb",    "Feedback",    Knob, 0, 0.9f, 0.35f, 0, "%", nullptr },
    { "dly_mix",   "Mix",         Knob, 0, 1, 0.30f, 0, "%", nullptr },

    { "verb_on",   "Reverb On",   Toggle, 0, 1, 1, 0, "", nullptr },
    { "verb_size", "Size",        Knob, 0, 1, 0.60f, 0, "%", nullptr },
    { "verb_damp", "Damp",        Knob, 0, 1, 0.50f, 0, "%", nullptr },
    { "verb_mix",  "Mix",         Knob, 0, 1, 0.25f, 0, "%", nullptr },

    { "in_gain",   "Input",       Knob, -24, 12, 0.0f, 0, "dB", nullptr },
    { "out_gain",  "Output",      Knob, -24, 12, 0.0f, 0, "dB", nullptr },
    { "mix",       "Mix",         Knob, 0, 1, 1.0f, 0, "%", nullptr },
    { "lim_on",    "Limiter",     Toggle, 0, 1, 1, 0, "", nullptr },
    { "lim_gain",  "Limit Gain",  Knob, 0, 12, 0.0f, 0, "dB", nullptr },
    { "lim_ceil",  "Ceiling",     Knob, -6, -0.1f, -1.0f, 0, "dB", nullptr },
};

// ---- Tablas de tiempos en compases (unidades de negra)
inline constexpr float delayQuarters[8] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f };

// ---- Presets de fabrica (aproximaciones de estilo; no tocan Key ni Scale)
struct PV { int id; float v; };
struct Preset { const char* name; const PV* pv; int n; };

inline constexpr PV presetDefault[] = { { AT_ON, 1 } };

// Voz limpia estilo cadena de estudio: sin autotune duro, limpieza + compresion + aire
inline constexpr PV presetClean[] = {
    { AT_ON, 0 }, { NR_AMT, 0.45f }, { RV_COMP, 0.45f }, { RV_GATE, 0.10f },
    { DS_AMT, 0.50f }, { EQ_HPF, 90 }, { EQ_MUD, -2.0f }, { EQ_PRES, 2.0f }, { AIR_AMT, 0.40f }, { AIR_FRESH, 0.25f },
    { COMP_THR, -20 }, { COMP_RATIO, 3 }, { COMP_ATK, 10 }, { COMP_REL, 140 }, { COMP_GAIN, 3 },
    { DBL_MIX, 0.0f }, { CHO_MIX, 0.0f }, { DLY_MIX, 0.0f }, { VERB_SIZE, 0.35f }, { VERB_MIX, 0.10f } };

inline constexpr PV presetUzi[] = {
    { MODE, 0 }, { RETUNE, 5 }, { FLEX, 1.0f }, { HUMAN, 0.0f }, { SHIFT, 0 },
    { NR_AMT, 0.35f }, { RV_COMP, 0.55f }, { DS_AMT, 0.55f },
    { EQ_MUD, -2.0f }, { EQ_PRES, 2.5f }, { AIR_AMT, 0.50f }, { AIR_FRESH, 0.35f },
    { COMP_THR, -20 }, { COMP_RATIO, 4 }, { COMP_GAIN, 4 },
    { DBL_SPREAD, 0.55f }, { DBL_WIDTH, 1.0f }, { DBL_MIX, 0.30f },
    { CHO_RATE, 1.5f }, { CHO_DEPTH, 0.45f }, { CHO_MIX, 0.30f },
    { DLY_TIME, 2 }, { DLY_FB, 0.40f }, { DLY_MIX, 0.25f },
    { VERB_SIZE, 0.55f }, { VERB_DAMP, 0.45f }, { VERB_MIX, 0.25f },
    { OUT_GAIN, 0 }, { MIX, 1.0f }, { LIM_ON, 1 } };

inline constexpr PV presetTravis[] = {
    { MODE, 0 }, { RETUNE, 8 }, { FLEX, 1.0f }, { HUMAN, 0.10f }, { SHIFT, 0 },
    { NR_AMT, 0.35f }, { RV_COMP, 0.60f }, { DS_AMT, 0.45f },
    { EQ_LOW, 1.5f }, { EQ_MUD, -2.5f }, { EQ_PRES, 1.5f }, { AIR_AMT, 0.35f }, { AIR_FRESH, 0.30f },
    { COMP_THR, -18 }, { COMP_RATIO, 5 }, { COMP_GAIN, 3 },
    { DBL_SPREAD, 0.70f }, { DBL_WIDTH, 1.0f }, { DBL_MIX, 0.40f },
    { CHO_RATE, 0.8f }, { CHO_DEPTH, 0.60f }, { CHO_MIX, 0.50f },
    { DLY_TIME, 3 }, { DLY_FB, 0.50f }, { DLY_MIX, 0.35f },
    { VERB_SIZE, 0.75f }, { VERB_DAMP, 0.60f }, { VERB_MIX, 0.40f },
    { OUT_GAIN, 0 }, { MIX, 1.0f }, { LIM_ON, 1 } };

inline constexpr PV presetDrake[] = {
    { MODE, 0 }, { RETUNE, 60 }, { FLEX, 0.70f }, { HUMAN, 0.50f }, { SHIFT, 0 },
    { NR_AMT, 0.40f }, { RV_COMP, 0.45f }, { DS_AMT, 0.50f },
    { EQ_LOW, 1.0f }, { EQ_MUD, -1.5f }, { EQ_PRES, 1.5f }, { AIR_AMT, 0.40f }, { AIR_FRESH, 0.20f },
    { COMP_THR, -20 }, { COMP_RATIO, 3 }, { COMP_GAIN, 3 },
    { DBL_SPREAD, 0.40f }, { DBL_WIDTH, 0.70f }, { DBL_MIX, 0.15f },
    { CHO_RATE, 1.0f }, { CHO_DEPTH, 0.30f }, { CHO_MIX, 0.10f },
    { DLY_TIME, 2 }, { DLY_FB, 0.20f }, { DLY_MIX, 0.12f },
    { VERB_SIZE, 0.40f }, { VERB_DAMP, 0.50f }, { VERB_MIX, 0.15f },
    { OUT_GAIN, 0 }, { MIX, 1.0f }, { LIM_ON, 1 } };

inline constexpr int numPresets = 5;
inline constexpr Preset presets[numPresets] = {
    { "Default",         presetDefault, (int) (sizeof (presetDefault) / sizeof (PV)) },
    { "Clean Vocal",     presetClean,   (int) (sizeof (presetClean) / sizeof (PV)) },
    { "Lil Uzi Vert",    presetUzi,     (int) (sizeof (presetUzi) / sizeof (PV)) },
    { "Travis Scott",    presetTravis,  (int) (sizeof (presetTravis) / sizeof (PV)) },
    { "Drake",           presetDrake,   (int) (sizeof (presetDrake) / sizeof (PV)) },
};
} // namespace vp
