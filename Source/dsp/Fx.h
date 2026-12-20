#pragma once
// Efectos de antes y despues de la reverb, medidos con los presets 66, 69, 93, 96 y 98. Todo a 40 kHz.
#include "Blocks.h"
#include <atomic>

namespace hole
{
enum FxType { fxNone, fxPhaser, fxFlanger, fxExciter, fxMono, fxGate, fxPan, numFxTypes };
enum FxField
{
    fRate, fDepth, fLimit, fDirL, fDirR, fFxL, fFxR,      // Phaser y Flanger (Rate, tambien Autopan)
    fResL, fResR,                                         // Phaser
    fFb, fInL, fInR,                                      // Flanger
    fExcL, fExcR,                                         // Exciter estereo
    fExcM, fMonL, fMonR, fPeqF, fPeqG, fPeqQ,             // Exciter mono
    fTrig, fAttack, fRelease, fThresh, fHyst, fPreL, fPreR,   // Gate
    fMin, fMax, fWave, fInvL, fInvR,                      // Autopan
    fPanTrig, fPanThresh, fStep, fStart,                  // Autopan: disparo
    numFxFields
};
// unidad: r Hz lentos, % nivel, h Hz, d dB, q Q, m ms, p palabras, g disparo, o onda, a disparo del Autopan, e grados, b si o no
struct FxInfo { const char* id; const char* name; char unit; float lo, hi, def; };
inline const FxInfo& fxInfo (int f)
{
    static const FxInfo t[numFxFields] {
        { "rate", "LFO Freq", 'r', 0.1f, 20, 0.5f }, { "dep", "Depth", '%', 0, 1, 0.75f }, { "lim", "Depth Limit Max", '%', 0, 1, 1 },
        { "dirl", "Direct L", '%', -1, 1, 0.7f }, { "dirr", "Direct R", '%', -1, 1, 0.7f }, { "fxl", "Effect L", '%', -1, 1, 0.7f }, { "fxr", "Effect R", '%', -1, 1, 0.7f },
        { "resl", "Resonance L", '%', -1, 1, 0.5f }, { "resr", "Resonance R", '%', -1, 1, 0.5f },
        { "fb", "Feedback", '%', -1, 1, 0.5f }, { "inl", "Input L", '%', -1, 1, 0.5f }, { "inr", "Input R", '%', -1, 1, 0.5f },
        { "exl", "Exciter L", '%', -1, 1, 0.25f }, { "exr", "Exciter R", '%', -1, 1, 0.25f },
        { "exm", "Exciter", '%', -1, 1, 0.25f }, { "mil", "Input L ", '%', -1, 1, 1 }, { "mir", "Input R ", '%', -1, 1, 0 }, { "p2f", "PEQ 2 Freq", 'h', 63, 18000, 1000 }, { "p2g", "PEQ 2 Level", 'd', -12, 12, 0 }, { "p2q", "PEQ 2 Q", 'q', 0.267f, 34.62f, 1.414f },
        { "trg", "Trigger", 'g', 0, 5, 2 }, { "att", "Attack", 'm', 0, 500, 0 }, { "rel", "Release", 'm', 0, 5000, 50 }, { "thr", "Threshold", '%', 0, 1, 0.1f }, { "hys", "Hysteresis", '%', 0, 1, 0.07f }, { "pdl", "Predelay L", 'p', 0, 10, 0 }, { "pdr", "Predelay R", 'p', 0, 10, 0 },
        { "min", "Limit Min", '%', 0, 1, 0 }, { "max", "Limit Max", '%', 0, 1, 1 }, { "wav", "Wave", 'o', 0, 4, 0 }, { "ivl", "Phase L", 'b', 0, 1, 0 }, { "ivr", "Phase R", 'b', 0, 1, 0 },
        { "ptr", "Trigger ", 'a', 0, 4, 0 }, { "pth", "Trigger Threshold", '%', 0, 1, 0.5f }, { "stp", "LFO Step", 'e', 1, 360, 180 }, { "sta", "LFO Start", 'e', 0, 359, 180 } };
    return t[f];
}
// Los mandos que usa cada tipo, en el orden del panel
inline const std::vector<int>& fxFields (int type)
{
    static const std::vector<int> t[numFxTypes] { {}, { fRate, fDepth, fLimit, fResL, fResR, fDirL, fDirR, fFxL, fFxR }, { fRate, fDepth, fLimit, fFb, fInL, fInR, fDirL, fDirR, fFxL, fFxR }, { fExcL, fExcR },
        { fExcM, fMonL, fMonR, fPeqF, fPeqG, fPeqQ }, { fTrig, fAttack, fRelease, fThresh, fHyst, fPreL, fPreR }, { fRate, fMin, fMax, fWave, fInvL, fInvR, fPanTrig, fPanThresh, fStep, fStart } };
    return t[type >= 0 && type < numFxTypes ? type : 0];
}
struct FxParams { int type = fxNone; float v[numFxFields]; FxParams() { for (int i = 0; i < numFxFields; ++i) v[i] = fxInfo (i).def; } };

class Fx
{
public:
    Fx() { flange.make (7); for (auto& l : look) l.make (5); setNow (FxParams()); }
    void setNow (const FxParams& p) { target = now = p; amount = 1; clear(); coefs(); park(); }
    void set (const FxParams& p) { target = p; }
    void clear()
    {
        flange.clear(); for (auto& l : look) l.clear();
        for (int s = 0; s < 2; ++s) { for (auto& a : mem[s]) for (auto& m : a) m = 0; u[s] = hpX[s] = hpY[s] = av[s] = 0; excMix[s] = -1; }
        peq.z1 = peq.z2 = 0; env = gate = run = 0; open = false;
    }
    void reset() { clear(); lfo = 0; park(); }

    // Ajustes suavizados. Se llama cada 32 muestras
    void control()
    {
        seenLevel.store (now.type == fxGate ? env : 0.0f, std::memory_order_relaxed); seenOpen.store (open, std::memory_order_relaxed);
        if (now.type != target.type) { if (amount <= 0) { now = target; clear(); coefs(); park(); } return; }
        bool c = false; const bool wait = target.v[fPanTrig] > 0.5f && (now.v[fPanTrig] < 0.5f || now.v[fStart] != target.v[fStart]);
        for (int i = 0; i < numFxFields; ++i)
        {
            const float d = target.v[i] - now.v[i]; if (d == 0) continue;
            if (std::abs (d) < 1e-5f * (1 + std::abs (target.v[i])) || fxInfo (i).unit == 'g' || fxInfo (i).unit == 'a' || fxInfo (i).unit == 'e' || fxInfo (i).unit == 'o' || fxInfo (i).unit == 'p') now.v[i] = target.v[i]; else now.v[i] += 0.04f * d;
            c = true;
        }
        if (c) coefs();
        if (wait) park();
    }

    // pre: lo que entra a la reverb, para disparar el gate desde ahi
    void process (float* x, const float* pre)
    {
        const bool off = now.type != target.type;
        amount = off ? std::max (0.0f, amount - 1.0f / 200) : std::min (1.0f, amount + 1.0f / 200);
        if (now.type == fxNone) return;
        const float* v = now.v; float y[2] { x[0], x[1] };
        if (now.type == fxPhaser || now.type == fxFlanger || (now.type == fxPan && v[fPanTrig] < 0.5f)) { lfo += v[fRate] * (1.0f / 40000); if (lfo >= 1) lfo -= 1; }
        // Barrido en triangulo. El limite fija por donde empieza; Depth, cuanto baja desde ahi
        const float sweep = 1 - v[fLimit] + std::min (v[fDepth], v[fLimit]) * (1 - std::abs (2 * lfo - 1));
        if (now.type == fxPhaser)
        {
            const float a = -std::min (0.9999f, sweep);
            for (int s = 0; s < 2; ++s)
            {
                float o = u[s];                                   // cuatro pasa-todos iguales, de tres muestras cada uno
                for (int k = 0; k < 4; ++k) { float* m = mem[s][k]; const float w = a * o + m[2] - a * m[5]; m[2] = m[1]; m[1] = m[0]; m[0] = o; m[5] = m[4]; m[4] = m[3]; m[3] = w; o = w; }
                u[s] = x[s] + std::clamp (v[fResL + s], -0.995f, 0.995f) * o;
                y[s] = v[fDirL + s] * x[s] + v[fFxL + s] * o;
            }
        }
        else if (now.type == fxFlanger)
        {   // una sola linea de 64 palabras para los dos lados
            const float D = std::max (1.0f, 64 * sweep); const int n = (int) D; const float f = D - (float) n;
            const float d = flange.at (n - 1) * (1 - f) + flange.at (n) * f;
            flange.push (v[fInL] * x[0] + v[fInR] * x[1] + std::clamp (v[fFb], -0.995f, 0.995f) * d);
            for (int s = 0; s < 2; ++s) y[s] = v[fDirL + s] * x[s] + v[fFxL + s] * d;
        }
        else if (now.type == fxExciter) for (int s = 0; s < 2; ++s) y[s] = excite (s, x[s], v[fExcL + s]);
        else if (now.type == fxMono) { const float m = u[0]; u[0] = v[fMonL] * x[0] + v[fMonR] * x[1]; y[0] = y[1] = peq.run (excite (0, m, v[fExcM])); }      // sale una muestra mas tarde, como en el hardware
        else if (now.type == fxGate)
        {
            const int t = (int) (v[fTrig] + 0.5f); const float* from = t < 3 ? pre : x;
            const float in = std::abs (t % 3 == 2 ? 0.5f * (from[0] + from[1]) : from[t % 3]);
            follow (in);
            const float th = v[fThresh], hy = std::min (v[fHyst], th);
            if (env >= th) open = true; else if (env <= th - hy) open = false;           // medido con el 63 y el 66: cierra en Threshold menos Hysteresis
            gate = open ? 1 - (1 - gate) * up : gate * down; if (gate < 1e-5f) gate = 0;
            for (int s = 0; s < 2; ++s) { look[s].push (x[s]); y[s] = gate * look[s].at ((int) (v[fPreL + s] + 0.5f)); }
        }
        else
        {
            const int t = (int) (v[fPanTrig] + 0.5f);
            if (t > 0)
            {   // Al llegar al umbral, el barrido avanza LFO Step grados y espera ahi. Si la senal sigue por encima, encadena otro tramo.
                // Medido con el 69 a 180 y 90 grados. Un solo lado cuenta la mitad
                follow (0.5f * std::abs ((t < 3 ? pre : x)[(t - 1) & 1]));
                if (run <= 0 && env >= v[fPanThresh] && env > 0) run = v[fStep] / 360;
                if (run > 0) { const float d = std::min (run, v[fRate] * (1.0f / 40000)); run -= d; lfo += d; if (run < 1e-6f) run = 0; if (lfo >= 1) lfo -= 1; }
            }
            // Especial 1: parabola que se demora en su lado y pasa deprisa por el contrario; Especial 2, al reves (medidas con el 69)
            const int shape = (int) (v[fWave] + 0.5f); const float tri = 1 - std::abs (2 * lfo - 1);
            // Cuadrada (propia, el hardware no la tiene): salta al otro lado con un fundido de 5 ms, al mismo tiempo que el seno pasa por la mitad
            if (shape == 4) { const float to = lfo >= 0.25f && lfo < 0.75f ? 1.0f : 0.0f; sq += std::clamp (to - sq, -1.0f / 200, 1.0f / 200); } else sq = 0.5f - 0.5f * std::cos (6.2831853f * lfo);
            const float w = shape == 4 ? sq : shape == 1 ? tri : shape == 2 ? tri * tri : shape == 3 ? tri * (2 - tri) : 0.5f - 0.5f * std::cos (6.2831853f * lfo);
            // Cada entrada cruza al otro lado y vuelve; Phase invierte lo que cruza (medido en el 69)
            const float at = v[fMin] + (std::max (v[fMax], v[fMin]) - v[fMin]) * w;
            y[0] = (1 - at) * x[0] + at * (1 - 2 * v[fInvR]) * x[1]; y[1] = (1 - at) * x[1] + at * (1 - 2 * v[fInvL]) * x[0];
        }
        for (int s = 0; s < 2; ++s) x[s] += amount * (y[s] - x[s]);
    }

    // Para la pantalla: lo que oye el gate y si esta abierto
    std::atomic<float> seenLevel { 0 }; std::atomic<bool> seenOpen { false };

private:
    // Nivel que oyen los disparos: sube al instante y cae 95 dB por segundo (medido)
    void follow (float in) { if (in >= env) env = in; else env = env < 1e-6f ? 0.0f : env * 0.9997266f; }
    // Autopan con disparo: espera en LFO Start
    void park() { if (now.type == fxPan && now.v[fPanTrig] > 0.5f) { lfo = now.v[fStart] / 360; run = env = 0; } }

    // No anade distorsion: gira la fase y cambia el nivel de los agudos. A cero no toca nada
    float excite (int s, float x, float e)
    {
        const float h = hpB * (x - hpX[s]) - hpA * hpY[s]; hpX[s] = x; hpY[s] = h;
        const float o = x - (2.505f + 1.717f * e) * h, y = 0.5f * (o + av[s]); av[s] = o;
        const float want = std::abs (e) > 0.002f ? 1.0f : 0.0f;
        if (excMix[s] < 0) excMix[s] = want; else excMix[s] += std::clamp (want - excMix[s], -1.0f / 400, 1.0f / 400);
        return x + excMix[s] * (y - x);
    }
    void coefs()
    {
        const float* v = now.v; const double k = std::tan (3.14159265358979 * 2974 / 40000);
        hpB = (float) (1 / (1 + k)); hpA = (float) ((k - 1) / (1 + k));
        peq.peak (v[fPeqF], v[fPeqG], v[fPeqQ]);
        // Release: lo que tarda en bajar 20 dB (medido). Attack, igual por suposicion
        up = v[fAttack] < 0.03f ? 0.0f : std::pow (10.0f, -1.0f / (v[fAttack] * 40)); down = v[fRelease] < 0.03f ? 0.0f : std::pow (10.0f, -1.0f / (v[fRelease] * 40));
    }

    FxParams target, now;
    Line flange, look[2]; Biquad peq;
    float mem[2][4][6] {}, u[2] {}, hpX[2] {}, hpY[2] {}, av[2] {}, excMix[2] { -1, -1 }, hpA = 0, hpB = 0, lfo = 0, amount = 1, env = 0, gate = 0, up = 0, down = 0, run = 0, sq = 0;
    bool open = false;
};
}
