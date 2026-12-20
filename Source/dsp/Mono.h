#pragma once
// Reverbs y delays de una entrada y dos salidas, los que el hardware usa de dos en dos. Todo a 40 kHz.
// Plate, Gate y los dos Delay, medidos con los presets 6, 7, 76 y 82. Early Reflection es solo una lista de ecos.
#include "Blocks.h"
#include "Tables.h"
#include <cstring>

namespace hole
{
struct TapValue { int words = 1; float level = 0; };   // nivel con signo: negativo = fase invertida

enum MonoType { monoPlate, monoGate, monoEarly, monoDelay1, monoDelay2, numMonoTypes };
static constexpr int kMonoEarly = 23;

// Todos los mandos de una reverb mono. Los que acaban en L y R van seguidos
enum SlotField
{
    sPre1T, sPre1L, sPre2T, sPre2L, sErTL, sErTR, sErLL, sErLR,                    // Predelay y ecos directos
    sTime, sHigh, sSpread, sSize, sPhase,                                          // Plate
    sGateL, sGateR, sFormL, sFormR, sRevL, sRevR, sEnvL, sEnvR, sRelease,          // Gate
    sT1L, sT1R, sL1L, sL1R, sT2L, sT2R, sL2L, sL2R, sFbT, sFbL,                    // Delay 1
    sPeqF, sPeqG, sPeqQ, sRbF, sRbG, sRtF, sRtG, sBfL, sBfR, sBgL, sBgR, sTfL, sTfR, sTgL, sTgR,
    sDryL, sDryR,                                                                  // Delay 1 y 2
    sPfb, sPbF, sPbG, sPtF, sPtG, sMpL, sMpR, sMdL, sMdR, sFtL, sFtR, sFlL, sFlR,  // Delay 2
    sXbFL, sXbFR, sXbGL, sXbGR, sXtFL, sXtFR, sXtGL, sXtGR,
    numSlotFields
};
// unidad: t tiempo en palabras, % nivel de -1 a 1, s segundos, h Hz, d dB, n numero, f forma, b si o no
struct FieldInfo { const char* id; const char* name; char unit; float lo, hi, def; };
inline const FieldInfo& fieldInfo (int f)
{
    static const FieldInfo t[numSlotFields] {
        { "pt", "Predelay Time", 't', 1, 32767, 1 }, { "pl", "Predelay Level", '%', -1, 1, 1 }, { "qt", "2nd Predelay Time", 't', 1, 32767, 1 }, { "ql", "2nd Predelay Level", '%', -1, 1, 0 },
        { "etl", "Early Ref. Time L", 't', 1, 32767, 1 }, { "etr", "Early Ref. Time R", 't', 1, 32767, 1 }, { "ell", "Early Ref. Level L", '%', -1, 1, 0 }, { "elr", "Early Ref. Level R", '%', -1, 1, 0 },
        { "time", "Reverb Time", 's', 0.3f, 99, 2 }, { "high", "Rotate High", 'n', 0.004f, 1, 0.7f }, { "spr", "Spread", 'n', 0.5f, 2.5f, 1 }, { "size", "Size", 'n', 0.5f, 2.5f, 1 }, { "cph", "Center Inverse", 'b', 0, 1, 0 },
        { "gtl", "Gate Time L", 't', 1, 20480, 5000 }, { "gtr", "Gate Time R", 't', 1, 20480, 5000 }, { "gfl", "Envelope Form L", 'f', 0, 3, 0 }, { "gfr", "Envelope Form R", 'f', 0, 3, 0 },
        { "gdl", "Envelope Reverse L", 'b', 0, 1, 0 }, { "gdr", "Envelope Reverse R", 'b', 0, 1, 0 }, { "gel", "Envelope Time L", 's', 0.01f, 99.99f, 60 }, { "ger", "Envelope Time R", 's', 0.01f, 99.99f, 60 }, { "rel", "Release Form", 'n', 5, 100, 50 },
        { "t1l", "Tap 1 Time L", 't', 1, 65516, 10000 }, { "t1r", "Tap 1 Time R", 't', 1, 65516, 10000 }, { "l1l", "Tap 1 Level L", '%', -1, 1, 1 }, { "l1r", "Tap 1 Level R", '%', -1, 1, 0 },
        { "t2l", "Tap 2 Time L", 't', 1, 65516, 20000 }, { "t2r", "Tap 2 Time R", 't', 1, 65516, 20000 }, { "l2l", "Tap 2 Level L", '%', -1, 1, 0 }, { "l2r", "Tap 2 Level R", '%', -1, 1, 1 },
        { "fbt", "Feedback Time", 't', 1, 65516, 20000 }, { "fbl", "Feedback Level", '%', -1, 1, 0.5f },
        { "rpf", "Rotate PEQ Freq", 'h', 200, 18000, 1000 }, { "rpg", "Rotate PEQ Level", 'd', -12, 6, 0 }, { "rpq", "Rotate PEQ Q", 'q', 0.267f, 17.31f, 1.414f },
        { "rbf", "Rotate Bass Freq", 'h', 25, 6300, 1000 }, { "rbg", "Rotate Bass Level", 'd', -12, 6, 0 }, { "rtf", "Rotate Treble Freq", 'h', 100, 18000, 1000 }, { "rtg", "Rotate Treble Level", 'd', -12, 6, 0 },
        { "bfl", "Bass Freq L", 'h', 25, 6300, 1000 }, { "bfr", "Bass Freq R", 'h', 25, 6300, 1000 }, { "bgl", "Bass Level L", 'd', -12, 6, 0 }, { "bgr", "Bass Level R", 'd', -12, 6, 0 },
        { "tfl", "Treble Freq L", 'h', 100, 18000, 1000 }, { "tfr", "Treble Freq R", 'h', 100, 18000, 1000 }, { "tgl", "Treble Level L", 'd', -12, 6, 0 }, { "tgr", "Treble Level R", 'd', -12, 6, 0 },
        { "dryl", "Dry Output L", '%', -1, 1, 0 }, { "dryr", "Dry Output R", '%', -1, 1, 0 },
        { "pfb", "Predelay Feedback", '%', -1, 1, 0 }, { "pbf", "Predelay Bass Freq", 'h', 25, 6300, 1000 }, { "pbg", "Predelay Bass Level", 'd', -12, 6, 0 }, { "ptf", "Predelay Treble Freq", 'h', 100, 18000, 1000 }, { "ptg", "Predelay Treble Level", 'd', -12, 6, 0 },
        { "mpl", "Main In Predelay L", '%', -1, 1, 1 }, { "mpr", "Main In Predelay R", '%', -1, 1, 1 }, { "mdl", "Main In Dry L", '%', -1, 1, 0 }, { "mdr", "Main In Dry R", '%', -1, 1, 0 },
        { "ftl", "Feedback Time L", 't', 1, 16379, 10000 }, { "ftr", "Feedback Time R", 't', 1, 16379, 12000 }, { "fll", "Feedback Level L", '%', -1, 1, 0.5f }, { "flr", "Feedback Level R", '%', -1, 1, 0.5f },
        { "xbfl", "Feedback Bass Freq L", 'h', 25, 6300, 1000 }, { "xbfr", "Feedback Bass Freq R", 'h', 25, 6300, 1000 }, { "xbgl", "Feedback Bass Level L", 'd', -12, 6, 0 }, { "xbgr", "Feedback Bass Level R", 'd', -12, 6, 0 },
        { "xtfl", "Feedback Treble Freq L", 'h', 100, 18000, 1000 }, { "xtfr", "Feedback Treble Freq R", 'h', 100, 18000, 1000 }, { "xtgl", "Feedback Treble Level L", 'd', -12, 6, 0 }, { "xtgr", "Feedback Treble Level R", 'd', -12, 6, 0 } };
    return t[f];
}

struct SlotParams
{
    int type = monoPlate;
    float v[numSlotFields];
    TapValue early[kMonoEarly][2];
    SlotParams() { for (int i = 0; i < numSlotFields; ++i) v[i] = fieldInfo (i).def; }
};

class MonoSlot
{
public:
    MonoSlot()
    {
        in.make (17); loop.make (17); for (auto& l : line) l.make (15); for (auto& a : ap) for (auto& c : a) c.make (13); for (auto& a : diff) a.make (13);
        setNow (SlotParams());
    }
    void reset()
    {
        in.clear(); loop.clear(); for (auto& l : line) l.clear(); for (auto& a : ap) for (auto& c : a) c.clear(); for (auto& a : diff) a.clear();
        for (int i = 0; i < 3; ++i) lp[i] = back[i] = 0;
        peq.z1 = peq.z2 = 0; for (auto* f : { &rb, &rt, &pb, &pt }) f->z = 0; for (int s = 0; s < 2; ++s) bs[s].z = ts[s].z = xb[s].z = xt[s].z = 0;
    }
    void restart() { reset(); enter = 0; }      // vacio, y lo nuevo entra poco a poco: si no, el corte se oiria al salir del retraso
    void setNow (const SlotParams& p) { target = p; now = p; geometry (g1, p); g0 = g1; fade = duck = 1; pending = ducking = false; coefs(); for (int k = 0; k < 3; ++k) sg[k] = sgTo[k]; }
    void set (const SlotParams& p) { target = p; pending = true; }

    // early: ecos sueltos; tail: lo que tiene cola
    void process (float x, float* early, float* tail)
    {
        if ((count++ & 31) == 0) control();
        const float* v = now.v; early[0] = early[1] = tail[0] = tail[1] = 0;
        if (enter < 1) { x *= enter; enter = std::min (1.0f, enter + 1.0f / 400); }
        in.push (x);
        if (now.type == monoPlate) plate (tail);
        else if (now.type == monoGate) gate (tail);
        else if (now.type == monoEarly) { for (int s = 0; s < 2; ++s) early[s] = v[sPre1L] * list (in, g0.en[s], g0.et[s], g0.eg[s], g1.en[s], g1.et[s], g1.eg[s]); }
        else if (now.type == monoDelay1)
        {
            float f = fbLev * rd (loop, g0.fb, g1.fb, 1);
            loop.push (rt.run (rb.run (peq.run (x + f))));       // los filtros estan a la entrada de la linea: tambien el primer eco pasa por ellos
            for (int s = 0; s < 2; ++s) early[s] = ts[s].run (bs[s].run (v[sL1L + s] * rd (loop, g0.t1[s], g1.t1[s]) + v[sL2L + s] * rd (loop, g0.t2[s], g1.t2[s]))) + v[sDryL + s] * x;
        }
        else
        {
            const float p = rd (loop, g0.pre1, g1.pre1, 1);
            loop.push (x + pt.run (pb.run (pfbLev * p)));
            for (int s = 0; s < 2; ++s)
            {
                const float m = v[sMpL + s] * v[sPre1L] * p + v[sMdL + s] * x + xt[s].run (xb[s].run (xfb[s] * rd (line[s], g0.ft[s], g1.ft[s], 1)));
                line[s].push (m); early[s] = m + v[sDryL + s] * x;
            }
        }
        if (now.type == monoPlate || now.type == monoGate) for (int s = 0; s < 2; ++s) early[s] = v[sErLL + s] * rd (in, g0.er[s], g1.er[s]);
        for (int s = 0; s < 2; ++s) { early[s] *= duck; tail[s] *= duck; }
        for (int k = 0; k < 3; ++k) sg[k] += 0.004f * (sgTo[k] - sg[k]);
        if (fade < 1) fade = std::min (1.0f, fade + 1.0f / 1200);
        duck = ducking ? std::max (0.0f, duck - 1.0f / 200) : std::min (1.0f, duck + 1.0f / 200);
    }

    // Para el dibujo: ecos de este modulo por un lado. tail: pertenece a la cola
    struct Echo { float words, gain; bool tail; };
    static std::vector<Echo> echoes (const SlotParams& p, int s)
    {
        std::vector<Echo> o; const float* v = p.v; Geo g; geometry (g, p);
        auto add = [&o] (double t, float a, bool tail) { if (std::abs (a) > 0.002f && o.size() < 400) o.push_back ({ (float) t, a, tail }); };
        if (p.type == monoPlate)
        {
            float a[6]; Tables::tapWeights (7219, v[sTime], a);
            for (auto q : { std::pair<int, float> { g.pre1, v[sPre1L] }, { g.pre2, v[sPre2L] } }) for (int i : { s, 2 }) for (int k = 0; k < 6; ++k) if (g.out[i][k] > 0) add (q.first + g.out[i][k], q.second * a[k], true);
        }
        if (p.type == monoGate) for (auto q : { std::pair<int, float> { g.pre1, v[sPre1L] }, { g.pre2, v[sPre2L] } }) for (int k = 0; k < g.gn[s]; ++k) add (q.first + g.gt[s][k], 0.5f * q.second * g.gg[s][k], true);
        if (p.type == monoPlate || p.type == monoGate) add (g.er[s], v[sErLL + s], false);
        if (p.type == monoEarly) for (int k = 0; k < g.en[s]; ++k) add (g.et[s][k], v[sPre1L] * g.eg[s][k], false);
        if (p.type == monoDelay1) { float a = 1; add (1, v[sDryL + s], false); for (int n = 0; n < 60; ++n, a *= v[sFbL]) { add (g.t1[s] + (double) n * g.fb, a * v[sL1L + s], false); add (g.t2[s] + (double) n * g.fb, a * v[sL2L + s], false); } }
        if (p.type == monoDelay2)
        {
            add (1, v[sDryL + s], false); float a = 1;
            for (int n = 0; n < 30; ++n, a *= v[sFlL + s]) { add (1 + (double) n * g.ft[s], a * v[sMdL + s], false); float b = a; for (int m = 1; m < 12; ++m, b *= v[sPfb]) add ((double) n * g.ft[s] + (double) m * g.pre1, b * v[sMpL + s] * v[sPre1L], false); }
        }
        return o;
    }

private:
    struct Geo { int pre1, pre2, er[2], out[3][6], len[3], diff[2], ap[2][3], gn[2], gt[2][kGateTaps], t1[2], t2[2], fb, ft[2], en[2], et[2][kMonoEarly]; float gg[2][kGateTaps], eg[2][kMonoEarly]; };

    static void geometry (Geo& g, const SlotParams& p)
    {
        using T = Tables; std::memset (&g, 0, sizeof g); const float* v = p.v;
        auto t = [v] (int f) { return std::clamp ((int) std::lround (v[f]), 1, (int) fieldInfo (f).hi); };
        g.pre1 = p.type == monoDelay2 ? std::min (16375, t (sPre1T)) : t (sPre1T); g.pre2 = t (sPre2T); g.fb = t (sFbT);
        for (int s = 0; s < 2; ++s) { g.er[s] = t (sErTL + s); g.t1[s] = t (sT1L + s); g.t2[s] = t (sT2L + s); g.ft[s] = t (sFtL + s); }
        if (p.type == monoPlate)
        {
            const int size = T::position (std::min (1.5f, v[sSize]), 10), spread = T::position (std::min (1.5f, v[sSpread]), 10);
            static constexpr int from[3] { 0, 1, 3 };                         // izquierda, derecha, centro. El ultimo eco del centro falta cuando no cabe: medido a Size 0,8, 1,0 y 1,1, no a 0,5
            for (int i = 0; i < 3; ++i) { for (int k = 0; k < 6; ++k) { g.out[i][k] = T::between (T::kOut[from[i]][k], size); if (i == 2 && k == 5 && g.out[i][k] > 6500) g.out[i][k] = 0; } g.len[i] = T::between (T::kLen[from[i]], size); }
            for (int k = 0; k < 2; ++k) g.diff[k] = T::between (T::kIn[0][k], spread);
            for (int s = 0; s < 2; ++s) for (int k = 0; k < 3; ++k) g.ap[s][k] = T::between (T::kAp[s][s][k], spread);
        }
        else if (p.type == monoGate)
        {
            const int size = T::position (v[sSize], 0), spread = T::position (v[sSpread], 0);
            for (int s = 0; s < 2; ++s)
            {
                g.gn[s] = T::gateList ({ t (sGateL + s), (int) std::lround (v[sFormL + s]), v[sRevL + s] > 0.5f, v[sEnvL + s] }, s, size, true, g.gt[s], g.gg[s]);
                for (int k = 0; k < 3; ++k) g.ap[s][k] = T::between (T::kAp[s][s][k], spread);
            }
        }
        else if (p.type == monoEarly)
            for (int s = 0; s < 2; ++s) for (const auto& e : p.early) if (e[s].level != 0) { const int n = g.en[s]++; g.et[s][n] = std::min (65534, g.pre1 + std::max (1, e[s].words)); g.eg[s][n] = e[s].level; }
    }

    float rd (const Line& l, int d0, int d1, int adj = 0) const { const float a = l.at (d1 - adj); return fade >= 1 ? a : a * fade + l.at (d0 - adj) * (1 - fade); }
    float list (const Line& l, int n0, const int* t0, const float* a0, int n1, const int* t1, const float* a1) const
    {
        float a = 0, b = 0; for (int k = 0; k < n1; ++k) a += a1[k] * l.at (t1[k]);
        if (fade < 1) { for (int k = 0; k < n0; ++k) b += a0[k] * l.at (t0[k]); a = a * fade + b * (1 - fade); }
        return a;
    }
    float diffuse (Line& d, float y, int d0, int d1, float c) const { const float z = rd (d, d0, d1, 1), w = y - c * z; d.push (w); return c * w + z; }

    void plate (float* tail)
    {
        const float* v = now.v;
        float f = v[sPre1L] * rd (in, g0.pre1, g1.pre1);
        f = diffuse (diff[0], f, g0.diff[0], g1.diff[0], 0.5625f); f = diffuse (diff[1], f, g0.diff[1], g1.diff[1], 0.65f);
        f += v[sPre2L] * rd (in, g0.pre2, g1.pre2);                           // el segundo se salta los difusores de entrada
        float y[3];
        for (int i = 0; i < 3; ++i)
        {
            lp[i] += high * (f + back[i] - lp[i]); line[i].push (lp[i]); y[i] = 0;
            for (int k = 0; k < 6; ++k) if (g1.out[i][k] > 0) y[i] += w[k] * rd (line[i], g0.out[i][k] > 0 ? g0.out[i][k] : g1.out[i][k], g1.out[i][k]);
            back[i] = -fb[i] * rd (line[i], g0.len[i], g1.len[i], 1);
        }
        for (int s = 0; s < 2; ++s) { float o = y[s] + (s == 1 ? phase : 1.0f) * y[2]; for (int k = 0; k < 3; ++k) o = diffuse (ap[s][k], o, g0.ap[s][k], g1.ap[s][k], sg[k]); tail[s] = o; }
    }

    void gate (float* tail)
    {
        loop.push (now.v[sPre1L] * rd (in, g0.pre1, g1.pre1) + now.v[sPre2L] * rd (in, g0.pre2, g1.pre2));
        for (int s = 0; s < 2; ++s)
        {
            float o = 0.5f * list (loop, g0.gn[s], g0.gt[s], g0.gg[s], g1.gn[s], g1.gt[s], g1.gg[s]);
            for (int k = 0; k < 3; ++k) o = diffuse (ap[s][k], o, g0.ap[s][k], g1.ap[s][k], sg[k]);
            tail[s] = o;
        }
    }

    void control()
    {
        if (pending && now.type != target.type && duck > 0) ducking = true;
        else if (pending && now.type != target.type) { restart(); now = target; geometry (g1, now); g0 = g1; fade = 1; pending = ducking = false; coefs(); for (int k = 0; k < 3; ++k) sg[k] = sgTo[k]; return; }
        else if (pending && fade >= 1)
        {
            ducking = pending = false; Geo g; geometry (g, target); g0 = g1;
            if (std::memcmp (&g, &g1, sizeof g) != 0) { g1 = g; fade = 0; }
        }
        bool c = false;
        for (int i = 0; i < numSlotFields; ++i)
        {
            const float d = target.v[i] - now.v[i]; if (d == 0) continue;
            if (std::abs (d) < 1e-5f * (1 + std::abs (target.v[i]))) now.v[i] = target.v[i]; else now.v[i] += 0.04f * d;
            c = true;
        }
        if (c) coefs();
    }

    void coefs()
    {
        const float* v = now.v;
        if (now.type == monoPlate)
        {
            static constexpr double L[3] { 7129, 7219, 7283 };
            const double real = 0.985 + std::clamp (0.266 * (1.0 / v[sTime] - 0.476), 0.0, 0.165);       // duracion real frente a la del panel: medida a 1,2 y 2,1 s
            for (int i = 0; i < 3; ++i) fb[i] = (float) std::pow (10.0, std::min (-0.02, -60.0 * L[i] / 40000 / (real * v[sTime])) / 20);
            Tables::tapWeights (7219, v[sTime], w); Tables::timeSpread (v[sTime] * 10, sgTo);
            high = v[sHigh] * (1 - 0.01f * (1 - v[sHigh])); phase = 1 - 2 * v[sPhase];
        }
        if (now.type == monoGate) Tables::gateSpread (v[sRelease], sgTo);
        // Lo que vuelve nunca crece, aunque los filtros de la vuelta suban
        auto safe = [] (float level, float db) { const float m = 0.998f * std::pow (10.0f, -db / 20); return std::clamp (level, -m, m); };
        auto up = [] (float db) { return std::max (0.0f, db); };
        if (now.type == monoDelay1)
        {
            peq.peak (v[sPeqF], v[sPeqG], v[sPeqQ]); rb.bass (v[sRbF], v[sRbG]); rt.treble (v[sRtF], v[sRtG]);
            for (int s = 0; s < 2; ++s) { bs[s].bass (v[sBfL + s], v[sBgL + s]); ts[s].treble (v[sTfL + s], v[sTgL + s]); }
            fbLev = safe (v[sFbL], up (v[sPeqG]) + up (v[sRbG]) + up (v[sRtG]));
        }
        if (now.type == monoDelay2)
        {
            pb.bass (v[sPbF], v[sPbG]); pt.treble (v[sPtF], v[sPtG]); pfbLev = safe (v[sPfb], up (v[sPbG]) + up (v[sPtG]));
            for (int s = 0; s < 2; ++s) { xb[s].bass (v[sXbFL + s], v[sXbGL + s]); xt[s].treble (v[sXtFL + s], v[sXtGL + s]); xfb[s] = safe (v[sFlL + s], up (v[sXbGL + s]) + up (v[sXtGL + s])); }
        }
    }

    Line in, loop, line[3], ap[2][3], diff[2];
    Geo g0 {}, g1 {};
    SlotParams target, now;
    float lp[3] {}, back[3] {}, fb[3] {}, w[6] {}, sg[3] {}, sgTo[3] {}, high = 1, phase = 1, fbLev = 0, pfbLev = 0, xfb[2] {}, fade = 1, duck = 1, enter = 1;
    Biquad peq; First rb, rt, pb, pt, bs[2], ts[2], xb[2], xt[2];
    bool pending = false, ducking = false;
    unsigned count = 0;
};
}
