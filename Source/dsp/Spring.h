#pragma once
// Muelle: reverb de muelles, medida con una unidad de tres muelles por lado (tomas del usuario, 21/12/2026). Todo a 40 kHz.
// Cada lado: empuje que satura -> filtros del transductor -> retraso de 23,7 ms (primer golpe, limpio)
// -> tres muelles en paralelo. Cada muelle es una vuelta con su retraso, una cadena de difusores estirados (los agudos
// tardan mas en cada vuelta: el "piu") y filtros que se comen graves y agudos vuelta a vuelta.
#include "Blocks.h"
#include <array>
#include <vector>
#include <utility>

namespace hole
{
// Difusor estirado: (a + z^-K) / (1 + a z^-K). Con a > 0 retrasa mas los agudos, hasta 40000 / (2 K) Hz
struct Stretched
{
    static constexpr int K = 5;
    float xs[K] {}, ys[K] {}; int p = 0;
    float run (float x, float a) { const float xo = xs[p], yo = ys[p]; const float y = a * x + xo - a * yo; xs[p] = x; ys[p] = y; p = p + 1 == K ? 0 : p + 1; return y; }
    void clear() { for (int i = 0; i < K; ++i) xs[i] = ys[i] = 0; p = 0; }
};

struct SpringParams
{
    float drive = 4;        // Empuje, como el Input de la unidad (1 a 10): cada numero, unos 3,9 dB mas; satura enseguida
    float time = 1;         // Duracion: 1 = la de la unidad (unos 2,7 s en los medios)
    float tone = 0;         // Brillo: 0 = el de la unidad; de -1 (mas oscuro) a 1 (mas brillante)
    bool whistle = false;   // Silbidos: los agudos que la unidad suelta tarde (4 a 7 kHz, hacia 1-2 s). Apagados de salida
};

// Silbidos: agudos que tardan en salir. Cinco vueltas en fila (cada una alimenta a la siguiente), asi que el sonido crece
// y llega a lo mas alto hacia 1,5 s antes de apagarse. Solo de 4 a 7 kHz
struct Whistles
{
    static constexpr int kLoops = 5, kAp = 4;
    Line l[2][kLoops]; std::array<std::array<std::array<Stretched, kAp>, kLoops>, 2> ap {}; Biquad bin[2], bout[2]; float back[2][kLoops] {}, g[kLoops] {}, lp[2][kLoops] {};
    Whistles() { for (auto& s : l) for (auto& q : s) q.make (12); }
    void clear() { for (auto& s : l) for (auto& q : s) q.clear(); for (auto& s : ap) for (auto& c : s) for (auto& a : c) a.clear(); for (int s = 0; s < 2; ++s) { bin[s].z1 = bin[s].z2 = bout[s].z1 = bout[s].z2 = 0; for (int k = 0; k < kLoops; ++k) back[s][k] = lp[s][k] = 0; } }
    static constexpr float kD[2][kLoops] { { 1531, 1877, 2269, 1693, 2053 }, { 1553, 1901, 2243, 1721, 2027 } };
    void design (double seconds)
    {
        const double pi = 3.14159265358979, w = 2 * pi * 5300 / 40000, al = std::sin (w) / (2 * 1.3), c = std::cos (w), n = 1 + al;      // paso banda de 4 a 7 kHz
        for (auto* f : { &bin[0], &bin[1], &bout[0], &bout[1] }) { f->b0 = (float) (al / n); f->b1 = 0; f->b2 = (float) (-al / n); f->a1 = (float) (-2 * c / n); f->a2 = (float) ((1 - al) / n); }
        for (int k = 0; k < kLoops; ++k) g[k] = (float) std::pow (10.0, -3.0 * kD[0][k] / 40000 / seconds);
    }
    float run (int s, float x)
    {
        float y = bin[s].run (x);
        for (int k = 0; k < kLoops; ++k)
        {
            l[s][k].push (y + back[s][k]);
            float v = l[s][k].at ((int) kD[s][k]);
            for (auto& q : ap[s][k]) v = q.run (v, 0.6f);
            lp[s][k] = v;
            back[s][k] = g[k] * lp[s][k]; y = lp[s][k];
        }
        return bout[s].run (y);
    }
};

class Spring
{
public:
#ifndef SPR_M
#define SPR_M 25
#endif
    static constexpr int kStages = SPR_M, kSprings = 3;
    // Medido: primer golpe a 23,7 ms en todas las frecuencias; primeros rebotes entre 52 y 66 ms
    float pre = 948, apA = 0.5f, t60 = 2.7f, lpHz = 11600, hpHz = 25, mixC = 1, tailLev = 0.75f;
    static constexpr float kD[2][kSprings] { { 1070, 1214, 1366 }, { 1086, 1232, 1350 } };      // vuelta de cada muelle, en palabras (40 kHz); el lado R, algo distinto a proposito
    float D[2][kSprings] { { kD[0][0], kD[0][1], kD[0][2] }, { kD[1][0], kD[1][1], kD[1][2] } };
    // Para el mapa: el primer golpe y los rebotes de cada muelle (ms y nivel), sin contar la mezcla entre ellos
    static std::vector<std::pair<float, float>> echoes (int side, float seconds)
    {
        std::vector<std::pair<float, float>> v { { 23.7f, 1.0f } };
        const double th = Stretched::K * 2 * 3.14159265358979 * 1000 / 40000, tau = Stretched::K * 0.75 / (1.25 + std::cos (th)) * kStages;
        for (int k = 0; k < kSprings; ++k) { const double L = kD[side][k] + tau, g = std::pow (10.0, -3.0 * L / 40000 / (2.7 * std::max (0.1f, seconds))); double a = 0.75 / kSprings;
            for (int n = 1; n <= 8; ++n) { a *= g; v.push_back ({ (float) (23.7 + n * L / 40), (float) a }); } }
        return v;
    }

    Spring() { for (auto& l : line) l.make (12);
               pline[0].make (11); pline[1].make (11); design(); }

    void clear()
    {
        for (auto& l : line) l.clear();
        pline[0].clear(); pline[1].clear(); wh.clear();
        for (auto& s : ap) for (auto& c : s) for (auto& a : c) a.clear();
        for (int s = 0; s < 2; ++s) { hp1[s].z1 = hp1[s].z2 = 0; lp1[s].z1 = lp1[s].z2 = 0; lp2[s].z1 = lp2[s].z2 = 0; env = 0; pk[s] = 0; ol[s].z = oh[s].z = 0; for (int k = 0; k < kSprings; ++k) { back[s][k] = 0; dl[s][k].z = 0; dh[s][k].z = 0; } }
    }

    void set (const SpringParams& p) { if (p.whistle && ! prm.whistle) wh.clear(); if (p.time != prm.time || p.tone != prm.tone || p.drive != prm.drive || p.whistle != prm.whistle) { prm = p; design(); } }

    // Diseña los filtros y la perdida de cada vuelta
    void design()
    {
        const double pi = 3.14159265358979;
        auto bq = [&] (Biquad& f, bool high, double hz, double q)
        {
            const double w = 2 * pi * hz / 40000, al = std::sin (w) / (2 * q), c = std::cos (w), n = 1 + al;
            if (high) { f.b0 = (float) ((1 + c) / 2 / n); f.b1 = (float) (-(1 + c) / n); f.b2 = f.b0; }
            else { f.b0 = (float) ((1 - c) / 2 / n); f.b1 = (float) ((1 - c) / n); f.b2 = f.b0; }
            f.a1 = (float) (-2 * c / n); f.a2 = (float) ((1 - al) / n);
        };
        for (int s = 0; s < 2; ++s) { bq (hp1[s], true, 230, 0.75); bq (lp1[s], false, 7600, 1.1); bq (lp2[s], false, 9000, 0.6); }
        const double T = t60 * std::max (0.1f, prm.time), lh = lpHz * std::pow (2.0, 1.5 * prm.tone);
        // retraso de la cadena a 1 kHz, para la perdida por vuelta
        const double th = Stretched::K * 2 * pi * 1000 / 40000, a = apA, tau = Stretched::K * (1 - a * a) / (1 + 2 * a * std::cos (th) + a * a) * kStages;
        for (int s = 0; s < 2; ++s) for (int k = 0; k < kSprings; ++k)
        {
            const double L = D[s][k] + tau;
            dl[s][k].lowpass1 (std::min (lh, 18000.0)); dh[s][k].highpass1 (hpHz);
            const double r = 1000 / std::min (lh, 18000.0), q = hpHz / 1000.0, at1k = std::sqrt ((1 + r * r) * (1 + q * q));      // lo que pierden los filtros a 1 kHz, se devuelve
            g[s][k] = (float) (std::pow (10.0, -3.0 * L / 40000 / T) * at1k);
        }
        for (int s = 0; s < 2; ++s) { ol[s].lowpass1 (9000); oh[s].highpass1 (110); }
        drive = (float) std::pow (10.0, 3.9 * (prm.drive - 2) / 20);
        wh.design (kWhT60 * std::max (0.1f, prm.time)); whLev = kWhLev * std::pow (std::max (0.1f, prm.time), prm.time < 1 ? -1.5f : -2.3f);      // con mas Duracion se acumula mas: se compensa
    }

    // Un lado: x ya pasado por la Entrada. Devuelve el primer golpe y la cola por separado (mutes)
    void process (const float* in, float* click, float* tail)
    {
        for (int s = 0; s < 2; ++s)
        {
            // Empuje y saturacion: techo de pico en -6,5 dBFS con el Input en 2 (medido); recorte con codo corto
            // Empuje y techo: la unidad no recorta en seco (da pocos armonicos aun apretada): sujeta el nivel como un limitador
            // rapido y, encima, redondea un poco. Medido con la rampa y los tonos a tres niveles, Input 2 a 8
            float x = in[s] * drive * kClipIn;
            const float a = std::abs (x); pk[s] = a > pk[s] ? pk[s] + kAtk * (a - pk[s]) : pk[s] * kRel;
            if (pk[s] > 1) x /= std::pow (pk[s], kLim);
            x = std::tanh (x);
            x = lp2[s].run (lp1[s].run (hp1[s].run (x)));
            pline[s].push (x);
            const float d = pline[s].at ((int) pre);
            click[s] = d;
            float t = 0, mix = 0;
            for (int k = 0; k < kSprings; ++k) mix += back[s][k];
            mix *= mixC * 2.0f / kSprings;      // mezcla de Householder entre los tres: no pierde nada y espesa los rebotes
            for (int k = 0; k < kSprings; ++k)
            {
                const float v = d + back[s][k] - mix;
                line[s * kSprings + k].push (v);
                t += back[s][k];
                float y = line[s * kSprings + k].at ((int) D[s][k]);
                for (auto& q : ap[s][k]) y = q.run (y, apA);
                const float f = dh[s][k].run (dl[s][k].run (y));
                back[s][k] = hl > 0 ? (g[s][k] + hl * (trim - g[s][k])) * (f + hl * (y - f)) : g[s][k] * f;      // Infinite: sin perdidas, poco a poco
            }
            if (hl > 0) env = std::max (std::abs (t), env * 0.99998f);
            tail[s] = oh[s].run (ol[s].run (t * (tailLev / kSprings)));      // la cola sale algo mas oscura y con menos graves que el golpe (medido)
            if (prm.whistle) tail[s] += whLev * wh.run (s, d);
        }
    }

    // Infinite y Freeze: 0 normal, 1 sin perdidas. Si sube mucho, se frena un poco
    void hold (float h) { hl = h; trim = env > 1.5f ? 0.998f : 1.0f; if (h <= 0) env = 0; }

    #ifndef SPR_ATK
#define SPR_ATK 0.025f
#endif
#ifndef SPR_REL
#define SPR_REL 0.99983f
#endif
#ifndef SPR_LIM
#define SPR_LIM 0.92f
#endif
    static constexpr float kAtk = SPR_ATK, kRel = SPR_REL, kLim = SPR_LIM;      // ataque 1 ms, suelta en unos 150 ms
#ifndef SPR_CLIP
#define SPR_CLIP 1.33f
#endif
    static constexpr float kClipIn = SPR_CLIP;      // 1 / pico que satura con el Input en 2 (unos -2,5 dBFS)
    float makeup() const { return 1.0f / kClipIn / 2.4547f; }      // referencia: Empuje 4 (10^(7,8/20)). Como en la unidad, cada numero sube el volumen hasta que satura

private:
    struct One { float b0 = 1, b1 = 0, a1 = 0, z = 0;
        float run (float x) { const float y = b0 * x + z; z = b1 * x - a1 * y; return y; }
        void lowpass1 (double hz) { const double k = std::tan (3.14159265358979 * hz / 40000); b0 = b1 = (float) (k / (1 + k)); a1 = (float) ((k - 1) / (1 + k)); }
        void highpass1 (double hz) { const double k = std::tan (3.14159265358979 * hz / 40000); b0 = (float) (1 / (1 + k)); b1 = -b0; a1 = (float) ((k - 1) / (1 + k)); } };
#ifndef SPR_WHLEV
#define SPR_WHLEV 0.001f
#endif
    static constexpr float kWhLev = SPR_WHLEV, kWhT60 = 3.5f;      // Silbidos: nivel (a unos -30 dB de la cola al empezar, en lo mas alto) y duracion de cada vuelta
    Whistles wh; float whLev = kWhLev;
    SpringParams prm;
    Line line[2 * kSprings], pline[2];
    std::array<std::array<std::array<Stretched, kStages>, kSprings>, 2> ap {};
    Biquad hp1[2], lp1[2], lp2[2];
    One dl[2][kSprings], dh[2][kSprings], ol[2], oh[2];
    float pk[2] {}, back[2][kSprings] {}, g[2][kSprings] {}, drive = 1, hl = 0, trim = 1, env = 0;
};
}
