#pragma once
// VOX DMNT - nucleo DSP en C++ puro (sin dependencias). Sin AVX2: apto para CPUs antiguas.
#include <vector>
#include <cmath>
#include <algorithm>

namespace vox
{
constexpr float kTwoPi = 6.28318530718f;

inline float dbToLin (float db)  { return std::pow (10.0f, db * 0.05f); }
inline float linToDb (float x)   { return 20.0f * std::log10 (std::max (x, 1.0e-9f)); }
inline float onePoleCoef (float ms, double sr) { return std::exp (-1.0f / (std::max (ms, 0.01f) * 0.001f * (float) sr)); }

// ---------------------------------------------------------------- Pitch shifter
// Dos taps de retardo con ventana Hann (suma = 1). Cada vez que un tap reinicia su ciclo se alinea
// con el otro a un multiplo del periodo de la voz (estilo PSOLA): sin cancelaciones ni "warble".
class PitchShifter
{
public:
    void prepare (int windowSamples, int maxPeriodSamples = 700)
    {
        window = (float) windowSamples;
        maxPer = (float) maxPeriodSamples;
        size = windowSamples + maxPeriodSamples + 16;
        buf.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        w = 0;
        phase[0] = 0.0; phase[1] = 0.5;
        off[0] = off[1] = 0.0f;
    }

    float process (float x, float ratio, float period = 0.0f)
    {
        buf[(size_t) w] = x;

        float y = 0.0f;
        for (int i = 0; i < 2; ++i)
            y += read (off[i] + (float) phase[i] * window) * gain ((float) phase[i]);

        const double inc = (double) (1.0f - ratio) / (double) window;
        const float per = std::min (period, maxPer);
        for (int i = 0; i < 2; ++i)
        {
            phase[i] += inc;
            if (phase[i] >= 1.0)      { phase[i] -= 1.0; realign (i, per); }
            else if (phase[i] < 0.0)  { phase[i] += 1.0; realign (i, per); }
        }

        if (++w >= size) w = 0;
        return y;
    }

private:
    static float gain (float p) { return 0.5f - 0.5f * std::cos (kTwoPi * p); }

    void realign (int i, float per)
    {
        if (per < 20.0f) { off[i] = 0.0f; return; }
        const int j = 1 - i;
        const float dj = off[j] + (float) phase[j] * window;          // retardo actual del otro tap
        float o = std::fmod (dj - (float) phase[i] * window, per);    // nuevo retardo = dj (mod periodo)
        if (o < 0.0f) o += per;
        off[i] = o;
    }

    float read (float d) const
    {
        float pos = (float) w - d;
        while (pos < 0.0f) pos += (float) size;
        int i1 = (int) pos;
        const float f = pos - (float) i1;
        if (i1 >= size) i1 -= size;
        const int i0 = (i1 == 0) ? size - 1 : i1 - 1;
        const int i2 = (i1 + 1) % size;
        const int i3 = (i1 + 2) % size;
        const float a = buf[(size_t) i0], b = buf[(size_t) i1], c = buf[(size_t) i2], e = buf[(size_t) i3];
        const float c1 = 0.5f * (c - a);
        const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * e;
        const float c3 = 0.5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }

    std::vector<float> buf;
    int size = 0, w = 0;
    float window = 1.0f, maxPer = 700.0f;
    double phase[2] = { 0.0, 0.5 };
    float off[2] = { 0.0f, 0.0f };
};

// ---------------------------------------------------------------- Detector de tono (YIN)
class PitchDetector
{
public:
    void prepare (double sr)
    {
        inSr = sr;
        dec = std::max (1, (int) std::lround (sr / 22050.0));
        srD = (float) (sr / dec);
        tauMin = std::max (2, (int) (srD / 600.0f));
        tauMax = (int) (srD / 80.0f);
        frameLen = win + tauMax + 1;
        ring.assign (4096, 0.0f);
        frame.assign ((size_t) frameLen, 0.0f);
        d.assign ((size_t) tauMax + 2, 0.0f);
        cmnd.assign ((size_t) tauMax + 2, 0.0f);
        rw = 0; hop = 0; acc = 0.0f; accN = 0;
    }

    float hopSeconds() const { return (float) (hopSize * dec) / (float) inSr; }

    // Devuelve true cuando hay un nuevo analisis; f0 = 0 si no hay voz.
    bool push (float x, float& f0)
    {
        acc += x;
        if (++accN < dec) return false;
        ring[(size_t) rw] = acc / (float) dec;
        acc = 0.0f; accN = 0;
        rw = (rw + 1) & 4095;
        if (++hop < hopSize) return false;
        hop = 0;
        f0 = analyse();
        return true;
    }

private:
    float analyse()
    {
        double energy = 0.0;
        for (int k = 0; k < frameLen; ++k)
        {
            const float v = ring[(size_t) ((rw - frameLen + k) & 4095)];
            frame[(size_t) k] = v;
            energy += (double) v * v;
        }
        if (std::sqrt (energy / frameLen) < 0.003) return 0.0f;

        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            const float* a = frame.data();
            const float* b = frame.data() + tau;
            for (int j = 0; j < win; ++j) { const float df = a[j] - b[j]; sum += df * df; }
            d[(size_t) tau] = sum;
        }
        cmnd[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += d[(size_t) tau];
            cmnd[(size_t) tau] = d[(size_t) tau] * (float) tau / (running + 1.0e-12f);
        }
        int tau = tauMin;
        bool found = false;
        while (tau < tauMax)
        {
            if (cmnd[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                found = true;
                break;
            }
            ++tau;
        }
        if (! found || tau < 2 || tau + 1 > tauMax) return 0.0f;

        const float x0 = cmnd[(size_t) tau - 1], x1 = cmnd[(size_t) tau], x2 = cmnd[(size_t) tau + 1];
        const float den = x0 - 2.0f * x1 + x2;
        const float shift = std::fabs (den) > 1.0e-9f ? 0.5f * (x0 - x2) / den : 0.0f;
        const float tauI = (float) tau + std::max (-1.0f, std::min (1.0f, shift));
        return srD / tauI;
    }

    static constexpr int win = 640;
    static constexpr int hopSize = 128;
    int dec = 2, tauMin = 2, tauMax = 300, frameLen = 1100, rw = 0, hop = 0, accN = 0;
    double inSr = 44100.0;
    float srD = 22050.0f, acc = 0.0f;
    std::vector<float> ring, frame, d, cmnd;
};

// scale: 0 cromatica, 1 mayor, 2 menor, 3 pentatonica menor, 4 pentatonica mayor
inline bool noteAllowed (int note, int key, int scale)
{
    static const bool masks[5][12] = {
        { 1,1,1,1,1,1,1,1,1,1,1,1 },
        { 1,0,1,0,1,1,0,1,0,1,0,1 },
        { 1,0,1,1,0,1,0,1,1,0,1,0 },
        { 1,0,0,1,0,1,0,1,0,0,1,0 },
        { 1,0,1,0,1,0,0,1,0,1,0,0 } };
    const int pc = ((note - key) % 12 + 12) % 12;
    return masks[std::max (0, std::min (4, scale))][pc];
}

inline float snapToScale (float midi, int key, int scale)
{
    const int base = (int) std::lround (midi);
    float best = (float) base, bd = 1.0e9f;
    for (int off = -3; off <= 3; ++off)
    {
        const int c = base + off;
        if (! noteAllowed (c, key, scale)) continue;
        const float dist = std::fabs (midi - (float) c);
        if (dist < bd) { bd = dist; best = (float) c; }
    }
    return best;
}

// ---------------------------------------------------------------- Biquad (RBJ)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0.0f; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (float nb0, float nb1, float nb2, float a0, float na1, float na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    static float clampF (float f, double sr) { return std::max (10.0f, std::min (f, (float) (sr * 0.45))); }

    void setHighpass (double sr, float f, float q = 0.7071f)
    {
        const float w0 = kTwoPi * clampF (f, sr) / (float) sr, cw = std::cos (w0), al = std::sin (w0) / (2.0f * q);
        set ((1 + cw) * 0.5f, -(1 + cw), (1 + cw) * 0.5f, 1 + al, -2 * cw, 1 - al);
    }
    void setLowpass (double sr, float f, float q = 0.7071f)
    {
        const float w0 = kTwoPi * clampF (f, sr) / (float) sr, cw = std::cos (w0), al = std::sin (w0) / (2.0f * q);
        set ((1 - cw) * 0.5f, 1 - cw, (1 - cw) * 0.5f, 1 + al, -2 * cw, 1 - al);
    }
    void setPeaking (double sr, float f, float q, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w0 = kTwoPi * clampF (f, sr) / (float) sr, cw = std::cos (w0), al = std::sin (w0) / (2.0f * q);
        set (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
    }
    void setLowShelf (double sr, float f, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w0 = kTwoPi * clampF (f, sr) / (float) sr, cw = std::cos (w0), sw = std::sin (w0);
        const float beta = 2.0f * std::sqrt (A) * (sw * 0.5f * 1.41421356f);
        set (A * ((A + 1) - (A - 1) * cw + beta), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - beta),
             (A + 1) + (A - 1) * cw + beta, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - beta);
    }
    void setHighShelf (double sr, float f, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w0 = kTwoPi * clampF (f, sr) / (float) sr, cw = std::cos (w0), sw = std::sin (w0);
        const float beta = 2.0f * std::sqrt (A) * (sw * 0.5f * 1.41421356f);
        set (A * ((A + 1) + (A - 1) * cw + beta), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - beta),
             (A + 1) - (A - 1) * cw + beta, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - beta);
    }
};

// ---------------------------------------------------------------- Gate
struct Gate
{
    void prepare (double s) { sr = s; env = 0; gain = 1; open = false; hold = 0; atk = onePoleCoef (2.0f, sr); envRel = onePoleCoef (10.0f, sr); holdLen = (int) (0.05 * sr); }
    void set (float thrDb, float relMs) { thr = dbToLin (thrDb); closeThr = thr * 0.708f; rel = onePoleCoef (relMs, sr); }
    void process (float& l, float& r)
    {
        const float a = std::max (std::fabs (l), std::fabs (r));
        env = a > env ? a : a + (env - a) * envRel;
        if (env > thr) { open = true; hold = holdLen; }
        else if (env < closeThr) { if (hold > 0) --hold; else open = false; }
        const float target = open ? 1.0f : 0.01f;
        gain = target > gain ? target + (gain - target) * atk : target + (gain - target) * rel;
        l *= gain; r *= gain;
    }
    double sr = 44100; float thr = 0.003f, closeThr = 0.002f, env = 0, gain = 1, atk = 0, rel = 0, envRel = 0; bool open = false; int hold = 0, holdLen = 2205;
};

// ---------------------------------------------------------------- Compresor (deteccion pico+RMS, rodilla suave, release dependiente del programa, mezcla paralela)
struct Compressor
{
    void prepare (double s)
    {
        sr = s; gr = 0; avgGr = 0; ms = 0;
        for (int c = 0; c < 2; ++c) { sc[c].reset(); sc[c].setHighpass (sr, 90.0f); }
        rmsC = 1.0f - onePoleCoef (10.0f, sr);
        avgC = 1.0f - onePoleCoef (300.0f, sr);
        set (thr, ratio, makeup, 8.0f, 120.0f, 1.0f);
    }
    void set (float t, float r, float mk, float atkMs = 8.0f, float relMs = 120.0f, float mixAmt = 1.0f)
    {
        thr = t; ratio = std::max (1.0f, r); makeup = mk; mix = std::min (1.0f, std::max (0.0f, mixAmt));
        atk = onePoleCoef (std::max (0.1f, atkMs), sr);
        relFast = onePoleCoef (std::max (5.0f, relMs), sr);
        relSlow = onePoleCoef (std::max (5.0f, relMs) * 3.0f, sr);
    }
    float grDb() const { return gr; }
    void process (float& l, float& r)
    {
        const float a = std::max (std::fabs (sc[0].process (l)), std::fabs (sc[1].process (r)));
        ms += (a * a - ms) * rmsC;
        const float det = 0.5f * (a + 1.41421356f * std::sqrt (ms));
        const float over = linToDb (det) - thr;
        const float knee = 8.0f, slope = 1.0f / ratio - 1.0f;
        float tgt;
        if (2.0f * over < -knee) tgt = 0.0f;
        else if (2.0f * std::fabs (over) <= knee) { const float t = over + knee * 0.5f; tgt = slope * t * t / (2.0f * knee); }
        else tgt = slope * over;
        avgGr += (gr - avgGr) * avgC;
        const float dep = std::min (1.0f, std::max (0.0f, -avgGr / 8.0f));
        const float rel = relFast + dep * (relSlow - relFast);
        gr = tgt < gr ? tgt + (gr - tgt) * atk : tgt + (gr - tgt) * rel;
        const float g = dbToLin (gr + makeup);
        l = l + mix * (l * g - l);
        r = r + mix * (r * g - r);
    }
    double sr = 44100; Biquad sc[2]; float thr = -18, ratio = 3, makeup = 0, mix = 1, gr = 0, avgGr = 0, ms = 0, atk = 0, relFast = 0, relSlow = 0, rmsC = 0.01f, avgC = 0.001f;
};

// ---------------------------------------------------------------- De-esser adaptativo (crossover LR4; mide la sibilancia respecto al nivel total)
struct DeEsser
{
    void prepare (double s)
    {
        sr = s; envHi = envAll = 0; gr = 0;
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) { hp[c][k].reset(); lp[c][k].reset(); }
        atk = onePoleCoef (0.4f, sr); rel = onePoleCoef (20.0f, sr); grAtk = onePoleCoef (0.8f, sr); grRel = onePoleCoef (35.0f, sr);
    }
    void set (float freq, float amount)
    {
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) { hp[c][k].setHighpass (sr, freq); lp[c][k].setLowpass (sr, freq); }
        ratio = 1.0f + 7.0f * amount;
        thrRel = -4.0f - 8.0f * amount;
    }
    float grDb() const { return gr; }
    void process (float& l, float& r)
    {
        float* io[2] = { &l, &r };
        float hi[2], lo[2];
        for (int c = 0; c < 2; ++c)
        {
            hi[c] = hp[c][1].process (hp[c][0].process (*io[c]));
            lo[c] = lp[c][1].process (lp[c][0].process (*io[c]));
        }
        const float aH = std::max (std::fabs (hi[0]), std::fabs (hi[1]));
        const float aA = std::max (std::fabs (l), std::fabs (r));
        envHi  = aH > envHi  ? aH + (envHi  - aH) * atk : aH + (envHi  - aH) * rel;
        envAll = aA > envAll ? aA + (envAll - aA) * atk : aA + (envAll - aA) * rel;
        const float dbAll = linToDb (envAll);
        float tgt = 0.0f;
        if (dbAll > -55.0f)
        {
            const float over = (linToDb (envHi) - dbAll) - thrRel;   // cuanto domina la banda aguda
            if (over > 0.0f) tgt = -std::min (12.0f, over * (1.0f - 1.0f / ratio));
        }
        gr = tgt < gr ? tgt + (gr - tgt) * grAtk : tgt + (gr - tgt) * grRel;
        const float g = dbToLin (gr);
        l = lo[0] + hi[0] * g;
        r = lo[1] + hi[1] * g;
    }
    double sr = 44100; Biquad hp[2][2], lp[2][2];
    float envHi = 0, envAll = 0, gr = 0, ratio = 1, thrRel = -8, atk = 0, rel = 0, grAtk = 0, grRel = 0;
};

// ---------------------------------------------------------------- Saturacion / tono
inline float saturate (float x, float drive01)
{
    const float g = 1.0f + drive01 * 8.0f;
    return std::tanh (g * x) / std::sqrt (g);
}
inline float toneCoeff (float tone01, double sr)
{
    const float fc = std::min (800.0f * std::pow (22.0f, tone01), (float) (sr * 0.45));
    return 1.0f - std::exp (-kTwoPi * fc / (float) sr);
}
struct TiltLowpass
{
    float z1 = 0.0f, z2 = 0.0f;
    void reset() { z1 = z2 = 0.0f; }
    float process (float x, float a) { z1 += a * (x - z1); z2 += a * (z1 - z2); return z2; }
};

// ---------------------------------------------------------------- Retardo modulado (voz de chorus)
class ModDelay
{
public:
    void prepare (double s, float baseMs, float maxDepthMs, float phase0)
    {
        sr = s;
        base = baseMs * 0.001f * (float) sr;
        maxDepth = maxDepthMs * 0.001f * (float) sr;
        depth = 0.0f; inc = 0.0f;
        ph = phase0;
        size = (int) (base + maxDepth) + 8;
        buf.assign ((size_t) size, 0.0f);
        w = 0;
    }
    void setDepthMs (float ms) { depth = std::max (0.0f, std::min (ms * 0.001f * (float) sr, maxDepth)); }
    void setRateHz (float hz)  { inc = hz / (float) sr; }
    float process (float x)
    {
        buf[(size_t) w] = x;
        const float d = base + depth * std::sin (kTwoPi * ph);
        ph += inc;
        if (ph >= 1.0f) ph -= 1.0f;
        float pos = (float) w - d;
        while (pos < 0.0f) pos += (float) size;
        int i1 = (int) pos;
        const float f = pos - (float) i1;
        if (i1 >= size) i1 -= size;
        const int i2 = (i1 + 1) % size;
        if (++w >= size) w = 0;
        return buf[(size_t) i1] + f * (buf[(size_t) i2] - buf[(size_t) i1]);
    }
private:
    std::vector<float> buf;
    double sr = 44100;
    float base = 1.0f, maxDepth = 0.0f, depth = 0.0f, inc = 0.0f, ph = 0.0f;
    int size = 8, w = 0;
};

// Chorus estereo de 2 voces por canal, con filtro de graves en la senal procesada (no enturbia el cuerpo de la voz)
struct Chorus
{
    void prepare (double sr)
    {
        v[0][0].prepare (sr, 14.0f, 10.0f, 0.00f);
        v[0][1].prepare (sr, 20.0f, 10.0f, 0.50f);
        v[1][0].prepare (sr, 17.0f, 10.0f, 0.25f);
        v[1][1].prepare (sr, 24.0f, 10.0f, 0.75f);
        for (int c = 0; c < 2; ++c) { whp[c].reset(); whp[c].setHighpass (sr, 180.0f); }
    }
    void set (float rateHz, float depthMs)
    {
        static const float mul[2][2] = { { 1.00f, 0.83f }, { 0.92f, 0.77f } };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 2; ++k)
            {
                v[c][k].setRateHz (rateHz * mul[c][k]);
                v[c][k].setDepthMs (depthMs);
            }
    }
    void process (float l, float r, float mix, float& ol, float& orr)
    {
        const float a = whp[0].process (v[0][0].process (l) + v[0][1].process (l));
        const float b = whp[1].process (v[1][0].process (r) + v[1][1].process (r));
        const float comp = 1.0f / (1.0f + 0.5f * mix);
        ol  = (l + 0.5f * mix * a) * comp;
        orr = (r + 0.5f * mix * b) * comp;
    }
    ModDelay v[2][2];
    Biquad whp[2];
};

// ---------------------------------------------------------------- Delay ping-pong
class StereoDelay
{
public:
    void prepare (double s)
    {
        sr = s;
        size = (int) (sr * 4.1) + 8;
        bufL.assign ((size_t) size, 0.0f); bufR.assign ((size_t) size, 0.0f);
        w = 0; lpL = lpR = 0.0f;
        lpA = 1.0f - std::exp (-kTwoPi * 3000.0f / (float) sr);
        cur = target = 0.25f * (float) sr;
    }
    void setTimeMs (float ms) { target = std::max (1.0f, std::min (ms * 0.001f * (float) sr, (float) (size - 4))); }
    void process (float inL, float inR, float fb, float& wetL, float& wetR)
    {
        cur += (target - cur) * 0.0005f;
        const float dL = read (bufL, cur), dR = read (bufR, cur);
        lpL += lpA * (dL - lpL);
        lpR += lpA * (dR - lpR);
        bufL[(size_t) w] = 0.5f * (inL + inR) + fb * lpR;
        bufR[(size_t) w] = lpL;
        if (++w >= size) w = 0;
        wetL = dL; wetR = dR;
    }
private:
    float read (const std::vector<float>& b, float d) const
    {
        float pos = (float) w - d;
        while (pos < 0.0f) pos += (float) size;
        int i1 = (int) pos;
        const float f = pos - (float) i1;
        if (i1 >= size) i1 -= size;
        const int i2 = (i1 + 1) % size;
        return b[(size_t) i1] + f * (b[(size_t) i2] - b[(size_t) i1]);
    }
    std::vector<float> bufL, bufR;
    double sr = 44100;
    int size = 8, w = 0;
    float cur = 1000, target = 1000, lpL = 0, lpR = 0, lpA = 0.3f;
};

// ---------------------------------------------------------------- Reverb FDN (8 lineas moduladas) + reflexiones tempranas, RT60 y pre-delay
class Reverb
{
public:
    static constexpr int N = 8;

    void prepare (double s)
    {
        sr = s;
        static const int base[N] = { 1087, 1283, 1481, 1699, 1907, 2111, 2347, 2593 };
        const int modMax = (int) std::ceil (10.0 * sr / 44100.0);
        modDepth = 6.0f * (float) (sr / 44100.0);
        for (int i = 0; i < N; ++i)
        {
            len[i] = std::max (64, (int) std::lround (base[i] * sr / 44100.0));
            size[i] = len[i] + modMax + 8;
            line[i].assign ((size_t) size[i], 0.0f);
            w[i] = 0; lp[i] = 0.0f; g[i] = 0.9f;
            phase[i] = (float) i / (float) N;
            rate[i] = (0.17f + 0.043f * (float) i) / (float) sr;
        }
        pd.assign ((size_t) (0.5 * sr) + 2, 0.0f);
        pdW = 0;
        er.assign ((size_t) (0.08 * sr) + 2, 0.0f);
        erW = 0;
        ap1.prepare (std::max (8, (int) std::lround (142 * sr / 44100.0)), 0.6f);
        ap2.prepare (std::max (8, (int) std::lround (107 * sr / 44100.0)), 0.6f);
        hpA = 1.0f - std::exp (-kTwoPi * 150.0f / (float) sr);
        hpL = hpR = 0.0f;
        setParams (4.0f, 50.0f);
    }

    void setParams (float decaySec, float preMs)
    {
        decaySec = std::max (0.1f, decaySec);
        float gm = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            g[i] = std::pow (10.0f, -3.0f * (float) len[i] / ((float) sr * decaySec * kRtComp));
            gm += g[i];
        }
        gm /= (float) N;
        outScale = kOut * std::pow (std::max (1.0f - gm * gm, 1.0e-4f), kLevelExp);
        preSamples = std::max (0, std::min ((int) (preMs * 0.001f * (float) sr), (int) pd.size() - 1));
    }

    void process (float inL, float inR, float& oL, float& oR)
    {
        float x = 0.5f * (inL + inR);
        pd[(size_t) pdW] = x;
        int rp = pdW - preSamples;
        if (rp < 0) rp += (int) pd.size();
        x = pd[(size_t) rp];
        if (++pdW >= (int) pd.size()) pdW = 0;

        // reflexiones tempranas (7..41 ms), distintas en L y R
        er[(size_t) erW] = x;
        static const float tL[5] = { 0.0071f, 0.0133f, 0.0227f, 0.0311f, 0.0409f }, gL[5] = { 0.70f, -0.55f, 0.45f, -0.35f, 0.28f };
        static const float tR[5] = { 0.0089f, 0.0171f, 0.0193f, 0.0289f, 0.0373f }, gR[5] = { -0.68f, 0.52f, -0.42f, 0.36f, -0.30f };
        float eL = 0.0f, eR = 0.0f;
        for (int k = 0; k < 5; ++k)
        {
            int a = erW - (int) (tL[k] * (float) sr); if (a < 0) a += (int) er.size();
            int b = erW - (int) (tR[k] * (float) sr); if (b < 0) b += (int) er.size();
            eL += gL[k] * er[(size_t) a];
            eR += gR[k] * er[(size_t) b];
        }
        if (++erW >= (int) er.size()) erW = 0;

        x = ap2.process (ap1.process (x));

        float v[N];
        float sum = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            // lectura con retardo modulado (interpolacion lineal)
            phase[i] += rate[i]; if (phase[i] >= 1.0f) phase[i] -= 1.0f;
            const float d = (float) len[i] + modDepth * std::sin (kTwoPi * phase[i]);
            float p = (float) w[i] - d;
            if (p < 0.0f) p += (float) size[i];
            int i1 = (int) p; const float f = p - (float) i1;
            if (i1 >= size[i]) i1 -= size[i];
            int i2 = i1 + 1; if (i2 >= size[i]) i2 = 0;
            const float dd = line[i][(size_t) i1] + f * (line[i][(size_t) i2] - line[i][(size_t) i1]);
            lp[i] += damp * (dd - lp[i]);
            v[i] = lp[i] * g[i];
            sum += v[i];
        }
        const float s2 = sum * (2.0f / (float) N);
        for (int i = 0; i < N; ++i)
        {
            line[i][(size_t) w[i]] = 0.5f * x + v[i] - s2;
            if (++w[i] >= size[i]) w[i] = 0;
        }
        float tl = (lp[0] - lp[2] + lp[4] - lp[6]) * outScale + 0.30f * eL;
        float tr = (lp[1] - lp[3] + lp[5] - lp[7]) * outScale + 0.30f * eR;
        hpL += hpA * (tl - hpL); hpR += hpA * (tr - hpR);
        oL = tl - hpL; oR = tr - hpR;        // sin graves turbios
    }

    void setDamp (float d01) { damp = 0.95f - 0.5f * std::max (0.0f, std::min (1.0f, d01)); }

    float kOut = 1.0f;
    static constexpr float kRtComp = 1.2f;    // compensa el acortamiento por damping
    static constexpr float kLevelExp = 0.2f;  // nivel casi constante vs decay

private:
    struct Allpass
    {
        void prepare (int n, float gain) { buf.assign ((size_t) n, 0.0f); p = 0; gg = gain; }
        float process (float x)
        {
            const float dd = buf[(size_t) p];
            const float vn = x + gg * dd;
            buf[(size_t) p] = vn;
            if (++p >= (int) buf.size()) p = 0;
            return dd - gg * vn;
        }
        std::vector<float> buf; int p = 0; float gg = 0.6f;
    };

    double sr = 44100;
    std::vector<float> line[N], pd, er;
    int len[N], size[N], w[N], pdW = 0, erW = 0, preSamples = 0;
    float lp[N], g[N], phase[N], rate[N], modDepth = 6.0f, outScale = 0.3f, damp = 0.7f, hpA = 0.02f, hpL = 0, hpR = 0;
    Allpass ap1, ap2;
};

// ---------------------------------------------------------------- Limiter con lookahead (minimo deslizante + promedio movil: techo garantizado, sin distorsion de recorte)
class Limiter
{
public:
    void prepare (double sr)
    {
        la = std::max (4, (int) (0.0015 * sr));
        dl[0].assign ((size_t) la - 1, 0.0f); dl[1].assign ((size_t) la - 1, 0.0f);
        tb.assign ((size_t) la, 1.0f);     // ganancias objetivo recientes
        mb.assign ((size_t) la, 1.0f);     // minimos con release
        wp = 0; tp = 0; mp = 0; sum = (double) la; mPrev = 1.0f;
        relC = onePoleCoef (60.0f, sr);
    }
    int latency() const { return la - 1; }

    void process (float& l, float& r, float ceil, bool active)
    {
        const float pk = std::max (std::fabs (l), std::fabs (r));
        const float t = (active && pk > ceil) ? ceil / pk : 1.0f;
        tb[(size_t) tp] = t;
        if (++tp >= la) tp = 0;
        float mn = 1.0f;
        for (int i = 0; i < la; ++i) mn = std::min (mn, tb[(size_t) i]);
        // release suave: sube despacio, baja de inmediato
        const float rise = mPrev + (1.0f - mPrev) * (1.0f - relC);
        mPrev = std::min (mn, rise);
        sum += (double) mPrev - (double) mb[(size_t) mp];
        mb[(size_t) mp] = mPrev;
        if (++mp >= la) mp = 0;
        const float g = std::min (1.0f, (float) (sum / (double) la));

        const float dlL = dl[0][(size_t) wp], dlR = dl[1][(size_t) wp];
        dl[0][(size_t) wp] = l; dl[1][(size_t) wp] = r;
        if (++wp >= la - 1) wp = 0;

        const float lim = active ? ceil : 4.0f;
        l = std::max (-lim, std::min (lim, dlL * g));
        r = std::max (-lim, std::min (lim, dlR * g));
    }
private:
    std::vector<float> dl[2], tb, mb;
    int la = 66, wp = 0, tp = 0, mp = 0;
    double sum = 66.0;
    float mPrev = 1.0f, relC = 0.0f;
};

// ---------------------------------------------------------------- AutoTune
// Detector YIN (mediana de 3) -> nota objetivo con histeresis -> correccion suavizada -> cambio de tono.
// mode: 0 CLASSIC (tonalidad elegida), 1 AUTO (aprende la tonalidad), 2 CHROMA (cualquier semitono).
// scaleIdx (UI): 0 mayor, 1 menor, 2 pentatonica menor, 3 pentatonica mayor.
class AutoTune
{
public:
    void prepare (double s, int windowSamples)
    {
        sr = s;
        const int maxPer = (int) (sr / 75.0) + 8;
        shifter[0].prepare (windowSamples, maxPer);
        shifter[1].prepare (windowSamples, maxPer);
        det.prepare (sr);
        hopMs = det.hopSeconds() * 1000.0f;
        shiftC = 1.0f - onePoleCoef (20.0f, sr);
        reset();
    }
    void reset()
    {
        shifter[0].reset(); shifter[1].reset();
        corrTarget = corrSm = shiftSm = 0.0f;
        unvoiced = 0; curNote = -1; histCount = 0; histPos = 0;
        dispMidi = -1.0f; detMidi = -1.0f; period = 0.0f; heldMs = 0.0f;
        for (float& h : keyHist) h = 0.0f;
        autoMajor = -1; autoRoot = -1; autoScale = 0; hopCount = 0; corrC = 0.1f;
    }

    // por bloque. retuneMs: tiempo de correccion; flex: cuanto se aplica la correccion (0..1);
    // humanize: ralentiza la correccion en notas sostenidas (0..1); shiftSt: transposicion en semitonos.
    void setParams (bool onFlag, int mode_, int k, int scaleIdx, float retuneMs, float flex, float human, float shiftSt)
    {
        on = onFlag; mode = mode_; key = k; scale = scaleIdx;
        baseTauMs = std::max (1.0f, retuneMs); amount = flex; humanize = human; shift = shiftSt;
    }

    float displayNote() const { return dispMidi; }              // nota MIDI objetivo, -1 si no hay voz
    float lastMidi() const { return detMidi; }                  // tono detectado (fraccional), -1 si no hay voz
    float appliedSemis() const { return corrSm + shiftSm; }     // correccion aplicada ahora (semitonos)
    int   detectedKey() const { return autoRoot; }              // tonica detectada (0..11) o -1
    int   detectedScale() const { return autoScale; }           // 0 mayor, 1 menor

    void process (float inL, float inR, float& outL, float& outR)
    {
        float f0 = 0.0f;
        if (det.push (0.5f * (inL + inR), f0))
            analyse (f0);

        corrSm  += ((on ? corrTarget * amount : 0.0f) - corrSm) * corrC;
        shiftSm += ((on ? shift : 0.0f) - shiftSm) * shiftC;
        const float ratio = std::exp2 ((corrSm + shiftSm) / 12.0f);
        const float yl = shifter[0].process (inL, ratio, period);
        const float yr = shifter[1].process (inR, ratio, period);
        outL = yl; outR = yr;
    }

private:
    void updateAutoKey (float mm, float weight)
    {
        const int pc = ((int) std::lround (mm) % 12 + 12) % 12;
        const float decay = std::exp (-hopMs * 0.001f / 8.0f);   // memoria ~8 s
        for (int i = 0; i < 12; ++i) keyHist[i] *= decay;
        keyHist[pc] += weight;

        if (++hopCount < 64) return;
        hopCount = 0;
        float total = 0.0f;
        for (float h : keyHist) total += h;
        if (total < 30.0f) return;                                 // poca informacion todavia

        float bestScore = -1.0f, curScore = -1.0f;
        int best = -1;
        for (int root = 0; root < 12; ++root)
        {
            float sc = 0.0f;
            for (int i = 0; i < 12; ++i)
                if (noteAllowed (i, root, 1)) sc += keyHist[i];
            if (sc > bestScore) { bestScore = sc; best = root; }
            if (root == autoMajor) curScore = sc;
        }
        if (autoMajor < 0 || bestScore > curScore * 1.1f + 1.0f) autoMajor = best;   // histeresis

        // mayor y su relativa menor comparten notas: se elige por cual tonica pesa mas
        const int minorTonic = (autoMajor + 9) % 12;
        if (keyHist[minorTonic] > keyHist[autoMajor] * 1.1f) { autoRoot = minorTonic; autoScale = 1; }
        else                                                 { autoRoot = autoMajor;  autoScale = 0; }
    }

    void analyse (float f0)
    {
        if (f0 > 40.0f)
        {
            const float m = 69.0f + 12.0f * std::log2 (f0 / 440.0f);
            hist[histPos] = m;
            histPos = (histPos + 1) % 3;
            if (histCount < 3) ++histCount;
            float mm = m;
            if (histCount == 3)
            {
                const float a = hist[0], b = hist[1], c = hist[2];
                mm = std::max (std::min (a, b), std::min (std::max (a, b), c));   // mediana
            }
            unvoiced = 0;
            detMidi = mm;
            updateAutoKey (mm, heldMs < 300.0f ? 1.0f : 0.15f);   // una nota larga no domina el aprendizaje

            int k = key, sc = scale + 1;                       // escala interna: 0 cromatica, 1 mayor, 2 menor, 3 pent. menor, 4 pent. mayor
            if (mode == 2)      sc = 0;
            else if (mode == 1) { if (autoRoot >= 0) { k = autoRoot; sc = autoScale == 0 ? 1 : 2; } else sc = 0; }

            const int cand = (int) std::lround (snapToScale (mm, k, sc));
            const int prev = curNote;
            if (curNote < 0 || std::fabs (mm - (float) curNote) > 1.5f || ! noteAllowed (curNote, k, sc))
                curNote = cand;
            else if (cand != curNote && std::fabs (mm - (float) curNote) >= std::fabs (mm - (float) cand) + 0.25f)
                curNote = cand;   // histeresis: solo cambia de nota si se aleja claramente

            heldMs = (curNote == prev) ? heldMs + hopMs : 0.0f;
            const float tau = baseTauMs * (1.0f + humanize * 8.0f * std::min (1.0f, heldMs / 400.0f));
            corrC = 1.0f - onePoleCoef (tau, sr);

            corrTarget = std::max (-2.5f, std::min (2.5f, (float) curNote - mm));
            dispMidi = (float) curNote;
            period = (float) sr / (440.0f * std::exp2 ((mm - 69.0f) / 12.0f));
        }
        else if (++unvoiced > 8)
        {
            corrTarget = 0.0f; curNote = -1; histCount = 0; dispMidi = -1.0f; detMidi = -1.0f; period = 0.0f; heldMs = 0.0f;
            corrC = 1.0f - onePoleCoef (std::min (baseTauMs, 40.0f), sr);
        }
    }

    double sr = 44100;
    PitchShifter shifter[2];
    PitchDetector det;
    bool on = true;
    int mode = 0, key = 0, scale = 0, unvoiced = 0, curNote = -1, histCount = 0, histPos = 0;
    int autoMajor = -1, autoRoot = -1, autoScale = 0, hopCount = 0;
    float amount = 1.0f, humanize = 0.0f, shift = 0.0f, baseTauMs = 20.0f, hopMs = 5.8f;
    float corrC = 0.1f, shiftC = 0.01f, corrTarget = 0.0f, corrSm = 0.0f, shiftSm = 0.0f;
    float dispMidi = -1.0f, detMidi = -1.0f, period = 0.0f, heldMs = 0.0f;
    float hist[3] = { 0, 0, 0 };
    float keyHist[12] = { 0 };
};

} // namespace vox
