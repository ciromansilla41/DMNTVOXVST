#pragma once
// VOX DMNT - efectos adicionales (C++ puro): quitaruido espectral, R-Vox, EQ + Air, Doubler.
#include "Dsp.h"
#include <complex>

namespace vox
{
// ---------------------------------------------------------------- FFT radix-2 (tamano fijo)
class Fft
{
public:
    void prepare (int n)
    {
        N = n;
        cosT.resize ((size_t) n / 2); sinT.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) { cosT[(size_t) i] = std::cos (kTwoPi * (float) i / (float) n); sinT[(size_t) i] = -std::sin (kTwoPi * (float) i / (float) n); }
        rev.resize ((size_t) n);
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    // transformada directa (inverse=false) o inversa sin escala (inverse=true)
    void run (float* re, float* im, bool inverse) const
    {
        for (int i = 0; i < N; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len / 2, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const float wr = cosT[(size_t) (k * step)], wi = inverse ? -sinT[(size_t) (k * step)] : sinT[(size_t) (k * step)];
                    const int a = i + k, b = a + half;
                    const float tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti;
                    re[a] += tr;        im[a] += ti;
                }
        }
    }
private:
    int N = 256;
    std::vector<float> cosT, sinT;
    std::vector<int> rev;
};

// ---------------------------------------------------------------- Quitaruido espectral
// STFT 256 / salto 64 (raiz de Hann), ruido por estadistica de minimos (sin perfil manual),
// ganancia tipo Wiener suavizada en tiempo y frecuencia. Latencia fija = N muestras (5.8 ms a 44.1 kHz).
class NoiseRemover
{
public:
    static constexpr int N = 256, HOP = 64, BINS = N / 2 + 1;

    void prepare (double s)
    {
        sr = s;
        fft.prepare (N);
        for (int i = 0; i < N; ++i) win[i] = std::sqrt (0.5f - 0.5f * std::cos (kTwoPi * ((float) i + 0.5f) / (float) N));
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (inBuf[c], inBuf[c] + N, 0.0f);
            std::fill (outAcc[c], outAcc[c] + N, 0.0f);
        }
        inPos = 0; hopCount = 0;
        std::fill (pSm, pSm + BINS, 0.0f);
        std::fill (gSm, gSm + BINS, 1.0f);
        std::fill (curMin, curMin + BINS, 1.0e9f);
        for (auto& b : subMin) std::fill (b, b + BINS, 1.0e9f);
        subCount = 0; subIdx = 0; frames = 0; amtSm = 0.0f;
        outRead = 0;
    }
    int latency() const { return N; }

    // amount 0..1 (0 = transparente), sens 0..1 (mas = mas agresivo)
    void set (float amount, float sens)
    {
        amtTarget = std::max (0.0f, std::min (1.0f, amount));
        sensV = std::max (0.0f, std::min (1.0f, sens));
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        inBuf[0][inPos] = inL; inBuf[1][inPos] = inR;
        if (++inPos >= N) inPos = 0;

        // salida: acumulador circular, se emite la muestra mas antigua y se limpia
        outL = outAcc[0][outRead]; outR = outAcc[1][outRead];
        outAcc[0][outRead] = outAcc[1][outRead] = 0.0f;
        if (++outRead >= N) outRead = 0;

        if (++hopCount >= HOP) { hopCount = 0; frame(); }
    }

private:
    void frame()
    {
        // suavizado del parametro por cuadro (evita saltos al activar/desactivar)
        amtSm += (amtTarget - amtSm) * 0.15f;

        float re[2][N], im[2][N];
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < N; ++i)
            {
                int idx = inPos + i; if (idx >= N) idx -= N;     // inPos = la muestra mas antigua
                re[c][i] = inBuf[c][idx] * win[i];
                im[c][i] = 0.0f;
            }
            fft.run (re[c], im[c], false);
        }

        // potencia (L+R)/2 por bin
        float pw[BINS];
        for (int k = 0; k < BINS; ++k)
            pw[k] = 0.5f * (re[0][k] * re[0][k] + im[0][k] * im[0][k] + re[1][k] * re[1][k] + im[1][k] * im[1][k]);

        // estimador de ruido: minimos de subventanas sobre potencia suavizada
        constexpr int SUBS = 8, SUBLEN = 120;   // 8 x 120 cuadros x 64 muestras ~ 1.4 s a 44.1 kHz
        for (int k = 0; k < BINS; ++k)
            pSm[k] = (frames == 0) ? pw[k] : 0.8f * pSm[k] + 0.2f * pw[k];
        float pF[BINS];                                                     // + suavizado en frecuencia (menos varianza = menos "ruido musical")
        for (int k = 0; k < BINS; ++k)
        {
            auto at = [&] (int i) { return pSm[std::max (0, std::min (BINS - 1, i))]; };
            pF[k] = (at (k - 2) + 2.0f * at (k - 1) + 3.0f * at (k) + 2.0f * at (k + 1) + at (k + 2)) * (1.0f / 9.0f);
            curMin[k] = std::min (curMin[k], pF[k]);
        }
        if (++subCount >= SUBLEN)
        {
            subCount = 0;
            for (int k = 0; k < BINS; ++k) { subMin[subIdx][k] = curMin[k]; curMin[k] = pF[k]; }
            subIdx = (subIdx + 1) % SUBS;
        }
        ++frames;

        const float over = 1.0f + 1.2f * sensV + 1.2f * amtSm;            // sobre-sustraccion
        const float floorDb = -30.0f * amtSm;                               // reduccion maxima
        const float gMin = dbToLin (floorDb);
        float gain[BINS];
        for (int k = 0; k < BINS; ++k)
        {
            float nz = curMin[k];
            for (int b = 0; b < SUBS; ++b) nz = std::min (nz, subMin[b][k]);
            nz = std::min (nz * 1.35f, kNoiseCap);                           // sesgo de la estadistica de minimos; tope: un tono sostenido fuerte no es ruido
            const float snr = pF[k] / std::max (nz * over, 1.0e-12f);
            float gt = snr > 1.0f ? std::sqrt (1.0f - 1.0f / snr) : 0.0f;  // Wiener (raiz)
            gt = std::max (gMin, std::min (1.0f, gt));
            if (frames < 40) gt = 1.0f;                                     // aprendiendo
            gain[k] = gt;
        }
        // suavizado en frecuencia (3 puntos) y en tiempo (ataque rapido, caida lenta)
        float gf[BINS];
        for (int k = 0; k < BINS; ++k)
        {
            const float a = gain[std::max (0, k - 1)], b = gain[k], c = gain[std::min (BINS - 1, k + 1)];
            gf[k] = 0.25f * a + 0.5f * b + 0.25f * c;
            const float t = gf[k] > gSm[k] ? 0.7f : 0.25f;
            gSm[k] += (gf[k] - gSm[k]) * t;
        }

        // aplicar y volver al tiempo
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < BINS; ++k) { re[c][k] *= gSm[k]; im[c][k] *= gSm[k]; }
            for (int k = 1; k < N / 2; ++k) { re[c][N - k] = re[c][k]; im[c][N - k] = -im[c][k]; }
            im[c][0] = 0.0f; im[c][N / 2] = 0.0f;
            fft.run (re[c], im[c], true);
            // posicion de escritura: el cuadro termina en inPos-1; su inicio va en outRead
            for (int i = 0; i < N; ++i)
            {
                int idx = outRead + i; if (idx >= N) idx -= N;
                outAcc[c][idx] += re[c][i] * win[i] * (1.0f / (float) N) * 0.5f;   // 0.5: suma de ventanas con 75% de solape
            }
        }
    }

    static constexpr float kNoiseCap = 0.02f;   // potencia por bin de ruido blanco ~ -38 dBFS
    double sr = 44100;
    Fft fft;
    float win[N];
    float inBuf[2][N], outAcc[2][N];
    float pSm[BINS], gSm[BINS], curMin[BINS], subMin[8][BINS];
    int inPos = 0, outRead = 0, hopCount = 0, subCount = 0, subIdx = 0, frames = 0;
    float amtTarget = 0.0f, amtSm = 0.0f, sensV = 0.5f;
};

// ---------------------------------------------------------------- R-Vox: compresor de una perilla + expansor (gate suave)
struct RVox
{
    void prepare (double s)
    {
        sr = s; gr = 0; avgGr = 0; env = 0; gEnv = 0; gGain = 1.0f;
        atk = onePoleCoef (4.0f, sr); relFast = onePoleCoef (50.0f, sr); relSlow = onePoleCoef (350.0f, sr);
        avgC = 1.0f - onePoleCoef (400.0f, sr);
        gAtk = onePoleCoef (1.5f, sr); gRel = onePoleCoef (90.0f, sr); gDet = onePoleCoef (25.0f, sr);
        for (int c = 0; c < 2; ++c) { sc[c].reset(); sc[c].setHighpass (sr, 110.0f); }
    }
    // comp 0..1 (umbral -2..-32 dB, compensacion automatica), gate 0..1 (umbral -85..-40 dB)
    void set (float compAmt, float gateAmt)
    {
        comp = std::max (0.0f, std::min (1.0f, compAmt));
        thr = -2.0f - 30.0f * comp;
        makeup = 0.45f * (-thr) * (1.0f - 1.0f / ratio);
        if (comp < 0.001f) makeup = 0.0f;
        gate = std::max (0.0f, std::min (1.0f, gateAmt));
        gThr = -85.0f + 45.0f * gate;
    }
    void process (float& l, float& r)
    {
        // --- compresor
        const float a = std::max (std::fabs (sc[0].process (l)), std::fabs (sc[1].process (r)));
        const float over = linToDb (a) - thr;
        const float knee = 10.0f, slope = 1.0f / ratio - 1.0f;
        float tgt = 0.0f;
        if (comp > 0.001f)
        {
            if (2.0f * over < -knee) tgt = 0.0f;
            else if (2.0f * std::fabs (over) <= knee) { const float t = over + knee * 0.5f; tgt = slope * t * t / (2.0f * knee); }
            else tgt = slope * over;
        }
        avgGr += (gr - avgGr) * avgC;
        const float dep = std::min (1.0f, std::max (0.0f, -avgGr / 8.0f));
        const float rel = relFast + dep * (relSlow - relFast);
        gr = tgt < gr ? tgt + (gr - tgt) * atk : tgt + (gr - tgt) * rel;
        float g = dbToLin (gr + makeup);

        // --- expansor (detecta antes de comprimir para no subir el ruido con la compensacion)
        const float pk = std::max (std::fabs (l), std::fabs (r));
        env = pk > env ? pk : pk + (env - pk) * gDet;
        float gt = 1.0f;
        if (gate > 0.001f)
        {
            const float dbIn = linToDb (env);
            if (dbIn < gThr) gt = dbToLin (std::max (-30.0f, (dbIn - gThr) * 1.0f));   // 2:1 hacia abajo, maximo -30 dB
        }
        gGain = gt < gGain ? gt + (gGain - gt) * gAtk : gt + (gGain - gt) * gRel;
        g *= gGain;
        l *= g; r *= g;
    }
    float grDb() const { return gr; }
    double sr = 44100; Biquad sc[2];
    float comp = 0, gate = 0, thr = -2, ratio = 4.0f, makeup = 0, gThr = -85, gr = 0, avgGr = 0, env = 0, gEnv = 0, gGain = 1;
    float atk = 0, relFast = 0, relSlow = 0, avgC = 0.001f, gAtk = 0, gRel = 0, gDet = 0;
};

// ---------------------------------------------------------------- EQ basico de 4 bandas (HPF, graves, cuerpo/mud, presencia)
struct Eq4
{
    void prepare (double s) { sr = s; for (int c = 0; c < 2; ++c) { hp[c].reset(); lo[c].reset(); mid[c].reset(); pr[c].reset(); } set (80.0f, 0.0f, 0.0f, 0.0f); }
    void set (float hpfHz, float lowDb, float mudDb, float presDb)
    {
        for (int c = 0; c < 2; ++c)
        {
            hp[c].setHighpass (sr, hpfHz);
            lo[c].setLowShelf (sr, 120.0f, lowDb);
            mid[c].setPeaking (sr, 320.0f, 1.1f, mudDb);
            pr[c].setPeaking (sr, 3500.0f, 0.8f, presDb);
        }
    }
    void process (float& l, float& r)
    {
        l = pr[0].process (mid[0].process (lo[0].process (hp[0].process (l))));
        r = pr[1].process (mid[1].process (lo[1].process (hp[1].process (r))));
    }
    double sr = 44100; Biquad hp[2], lo[2], mid[2], pr[2];
};

// ---------------------------------------------------------------- Air + Fresh: brillo (shelf alto) y excitador armonico suave
struct Air
{
    void prepare (double s)
    {
        sr = s;
        for (int c = 0; c < 2; ++c) { sh[c].reset(); xh[c].reset(); xh2[c].reset(); }
        set (0.0f, 0.0f);
    }
    void set (float air01, float fresh01)
    {
        air = std::max (0.0f, std::min (1.0f, air01));
        fresh = std::max (0.0f, std::min (1.0f, fresh01));
        for (int c = 0; c < 2; ++c)
        {
            sh[c].setHighShelf (sr, 11000.0f, 9.0f * air);
            xh[c].setHighpass (sr, 4500.0f, 0.7071f);
            xh2[c].setHighpass (sr, 4500.0f, 0.7071f);
        }
    }
    void process (float& l, float& r)
    {
        float* io[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            float x = sh[c].process (*io[c]);
            if (fresh > 0.001f)
            {
                const float h = xh[c].process (x);
                // armonicos pares/impares suaves del contenido agudo, vuelta a filtrar para quedarse solo con el brillo
                const float e = xh2[c].process (2.4f * h * std::fabs (h) - 1.6f * h * h * h);
                x += fresh * 0.35f * e;
            }
            *io[c] = x;
        }
    }
    double sr = 44100; Biquad sh[2], xh[2], xh2[2]; float air = 0, fresh = 0;
};

// ---------------------------------------------------------------- Doubler: 4 voces con retardo corto y modulacion lenta (ADT), repartidas en estereo
struct Doubler
{
    void prepare (double s)
    {
        a1.prepare (s, 16.0f, 4.0f, 0.00f);
        a2.prepare (s, 23.0f, 4.0f, 0.37f);
        b1.prepare (s, 19.0f, 4.0f, 0.62f);
        b2.prepare (s, 28.0f, 4.0f, 0.13f);
        a1.setRateHz (0.31f); a2.setRateHz (0.47f); b1.setRateHz (0.41f); b2.setRateHz (0.27f);
        for (int c = 0; c < 2; ++c) { whp[c].reset(); whp[c].setHighpass (s, 120.0f); }
        set (0.5f, 0.8f);
    }
    // spread 0..1 (profundidad de modulacion = desafinado/variacion), width 0..1
    void set (float spread, float width)
    {
        const float d = 0.3f + 3.2f * std::max (0.0f, std::min (1.0f, spread));
        a1.setDepthMs (d); a2.setDepthMs (d * 0.85f); b1.setDepthMs (d * 0.95f); b2.setDepthMs (d * 0.8f);
        wid = std::max (0.0f, std::min (1.0f, width));
    }
    void process (float l, float r, float mix, float& ol, float& orr)
    {
        const float m = 0.5f * (l + r);
        const float aL = 0.5f * (a1.process (m) + a2.process (m));
        const float bR = 0.5f * (b1.process (m) + b2.process (m));
        const float c = 0.5f * (aL + bR);
        const float wl = whp[0].process (wid * aL + (1.0f - wid) * c);
        const float wr = whp[1].process (wid * bR + (1.0f - wid) * c);
        const float k = 0.85f * mix;
        ol = (l + k * wl) / (1.0f + 0.35f * mix);
        orr = (r + k * wr) / (1.0f + 0.35f * mix);
    }
    ModDelay a1, a2, b1, b2; Biquad whp[2]; float wid = 0.8f;
};
} // namespace vox
