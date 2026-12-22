#pragma once
// Algoritmos estereo (Hall, Room, Plate, Gate y Early Reflection) y los dobles, reconstruidos a partir de medidas del hardware. Todo a 40 kHz.
// Tiempos en "palabras": 1 palabra = 0,025 ms.
#include "Fx.h"
#include "Mono.h"
#include "Space.h"
#include "Spring.h"
#ifndef KDARK
#define KDARK 0.02f
#endif
#include <array>
#include <complex>

namespace hole
{
enum Tap { pre1, pre2, crossPre, er1, er2, er2nd, crossEr, er3, pre2nd, crossPre2, numTaps };   // los tres ultimos, solo en Plate. En Gate, crossPre es Center Predelay

struct EqParams { bool on = false; float bassHz = 500, bassDb = 0, midHz = 1000, midDb = 0, midQ = 1.04f, trebleHz = 4000, trebleDb = 0; };

enum Algorithm { algHall, algRoom, algPlate, algGate, algEarly, algDual, algSpring, numAlgorithms };      // Muelle: propio (Spring.h), medido con una unidad de muelles
inline bool tapExists (int algorithm, int tap) { return algorithm == algDual || algorithm == algSpring ? false : algorithm == algEarly ? tap == pre1 : algorithm == algGate ? tap <= er1 : tap < er3 || algorithm == algPlate; }
// Size y Spread llegan mas lejos en unos tipos que en otros
inline float maxSpread (int algorithm) { return algorithm == algRoom || algorithm == algGate ? 2.5f : 1.5f; }
inline float maxSize (int algorithm) { return algorithm == algGate ? 2.5f : 1.5f; }

struct GateParams { GateVoice voice[3]; float center[2] { 0.2f, 0.2f }; float release = 50; };
static constexpr int kEarly = 48;         // ecos por lado de Early Reflection

// Dobles: la entrada izquierda va a la reverb 1 y la derecha, a la 2. La 1 puede alimentar ademas a la 2
struct DualParams { SlotParams slot[2]; float send[2] { 0, 0 }, out1[2] { 1, 1 }; };

struct HallParams
{
    int algorithm = algHall;
    TapValue tap[numTaps][2];
    float reverbLevel[2] { 1, 1 };
    float time = 2.0f;        // segundos
    float timeScale = 1.0f;   // escala de todos los retrasos de la linea de entrada
    float presence = 1.0f, rotateHigh = 0.625f, rotateBassHz = 630, rotateBassDb = 0;
    float spread = 1, size = 1;
    EqParams eq[2], preEq[2];   // despues y antes de la reverb, cada lado el suyo
    FxParams fx[2];             // 0 antes, 1 despues
    float output[2] { 1, 1 };   // nivel de la reverb, antes del efecto de despues
    float delayMs = 2.807f;     // retraso de toda la reverb: el del hardware, ajustable de 2,4 a 11 ms
    GateParams gate;
    TapValue early[kEarly][2];  // Early Reflection: cada eco, despues del Predelay
    float earlySend = 0;        // lo que entra por la izquierda y suena tambien en la derecha
    float direct[2] { 0, 0 };   // sonido sin reverb (Early Reflection y dobles)
    float pan[2] { 0, 0 };      // cruce de la entrada: 0 cada lado en el suyo, 0,5 mono, 1 cambiado
    DualParams dual;
    bool muteEarly = false, muteTail = false;     // no tocan los niveles
    float volume[2] { 1, 1 };   // de las reflexiones y de la cola, al lado de cada mute
    // Extras propios (Space.h). A 0 o apagados, el hardware tal cual
    float color = 0;            // COLOR: de la claridad del hardware (0) al empaste (1), sin oscurecer
    float move = 0;             // Movimiento: la cola se mueve y, como en Blackhole, pierde agudos antes
    float feedback = 0, fbLowHz = 150, fbHighHz = 7000;   // lo que sale vuelve a entrar, con Graves y Brillo
    bool infinite = false, freeze = false;               // la cola no se apaga (Hall, Room y Plate); Freeze cierra ademas la entrada
    float shimmer = 0, shimmerSemis = 12;                // Shimmer: otra vuelta, aparte del Feedback, que sube (o baja) de tono cada vez
    SpringParams spring;                                 // Muelle: Empuje, Duracion y Brillo
    bool turbo = false; float turboMs = 50, turboFb = 0.9f, turboAmt = 1;     // Turbo: delay con feedback delante de la reverb (propio)
    bool eqMs = false;          // el ecualizador de despues trabaja en Medio (eq[0]) y Lados (eq[1]) en vez de L y R (propio)
    float width = 1;            // Ancho de la reverb: 0 mono, 1 tal cual, 2 el doble de lados (propio)
};

struct Eq
{
    First bass, treble; Biquad mid;
    float run (float x) { return treble.run (mid.run (bass.run (x))); }
    void clear() { bass.z = treble.z = 0; mid.z1 = mid.z2 = 0; }
    void set (const EqParams& p) { bass.bass (p.bassHz, p.bassDb); treble.treble (p.trebleHz, p.trebleDb); mid.peak (p.midHz, p.midDb, p.midQ); }
};

class Hall
{
public:
    Hall()
    {
        for (auto& l : pline) l.make (17);
        for (auto& l : line) l.make (15);
        for (auto& e : ap) for (auto& s : e) for (auto& c : s) for (auto& a : c) a.make (13);
        for (auto& l : gline) l.make (15);
        for (auto& s : in2) for (auto& a : s) a.make (13);
        static constexpr float LA[6][2] { { 113, 211 }, { 127, 233 }, { 139, 251 }, { 149, 263 }, { 157, 277 }, { 167, 293 } };
        for (int i = 0; i < 6; ++i) for (int k = 0; k < 2; ++k) loopAp[i][k].make (LA[i][k], 0.31f + 0.11f * (float) i + 0.2f * (float) k, 0.17f * (float) i + 0.5f * (float) k);
        setNow (HallParams());
    }

    void reset()
    {
        for (auto& q : slot) q.reset();
        for (auto& q : fx) q.reset();
        for (auto& l : pline) l.clear();
        for (auto& l : line) l.clear();
        for (auto& e : ap) for (auto& s : e) for (auto& c : s) for (auto& a : c) a.clear();
        for (auto& l : gline) l.clear();
        for (auto& s : in2) for (auto& a : s) a.clear();
        for (int i = 0; i < 6; ++i) { lp[i] = 0; shelf[i].z = 0; back[i] = 0; }
        for (int s = 0; s < 2; ++s) { pres[s] = 0; pre[s].clear(); post[s].clear(); }
        clearSpace();
    }
    void clearSpace() { turbo.clear(); spring.clear(); glue.clear(); loop.clear(); for (auto& l : loopAp) for (auto& a : l) a.clear(); tankEnv = 0; }

    // Aplica los ajustes de golpe (al empezar)
    void setNow (const HallParams& p) { target = p; now = p; spring.set (p.spring); geometry (g1, p); g0 = g1; fade = 1; pending = false; levels (1); coefs(); for (int k = 0; k < 3; ++k) spreadG[k] = spreadTo[k]; mute[0] = p.muteEarly ? 0.0f : 1.0f; mute[1] = p.muteTail ? 0.0f : 1.0f; for (int i = 0; i < 2; ++i) vol[i] = p.volume[i]; duck = enter = 1; ducking = false; for (int i = 0; i < 2; ++i) { slot[i].setNow (p.dual.slot[i]); fx[i].setNow (p.fx[i]); } inGate = hasHold (p) && p.freeze ? 0.0f : 1.0f; turbo.setNow (p.turbo, p.turboMs); widthNow = std::clamp (p.width, 0.0f, 2.0f); msNow = p.eqMs; }
    static bool hasHold (const HallParams& p) { return (p.infinite || p.freeze) && (p.algorithm <= algPlate || p.algorithm == algSpring); }
    // Aplica los ajustes sin chasquidos: tiempos con un fundido, lo demas suavizado
    void set (const HallParams& p) { target = p; pending = true; for (int i = 0; i < 2; ++i) { slot[i].set (p.dual.slot[i]); fx[i].set (p.fx[i]); } }

    void process (float inL, float inR, float& outL, float& outR)
    {
        if ((count++ & 31) == 0) { control(); for (auto& q : fx) q.control(); }
        float in[2] { (1 - pan[0]) * inL + pan[1] * inR, pan[0] * inL + (1 - pan[1]) * inR };
        turbo.run (in, target.turbo, target.turboMs, target.turboFb, target.turboAmt);
        float direct[2], early2[2], feed[2], dry[2] { in[0], in[1] }, heard[2];       // heard: lo que oyen los disparos "Entrada", tras el efecto y el ecualizador de antes (medido con el 63)
        fx[0].process (dry, in);

        for (int s = 0; s < 2; ++s)
        {
            heard[s] = now.preEq[s].on ? pre[s].run (dry[s]) : dry[s];
            const float x0 = (heard[s] * rev[s] + loop.sig[s]) * inGate;      // Feedback: lo que salio vuelve a entrar; Freeze cierra la entrada
            sx[s] = x0 * enter;
            pres[s] += now.presence * (x0 - pres[s]);
            pline[s].push (now.algorithm == algEarly && s == 1 ? pres[1] + earlySend * pres[0] : pres[s]);
        }
        if (now.algorithm == algSpring) { springs (outL, outR); space (outL, outR); after (outL, outR, heard); finish (outL, outR); return; }
        if (now.algorithm >= algEarly) { simple (outL, outR); space (outL, outR); after (outL, outR, heard); finish (outL, outR); return; }
        const bool plate = now.algorithm == algPlate, gate = now.algorithm == algGate;
        float tank[2] { 0, 0 };
        if (gate)
        {
            // Cada reverb corta es una lista fija de ecos, sin nada que vuelva. La central sale por los dos lados
            float c = 0, v[3];
            for (int s = 0; s < 2; ++s)
            {
                direct[s] = t (er1, s, s); early2[s] = 0; feed[s] = 0;
                gline[s].push (enter * (t (pre1, s, s) + t (pre2, s, s)));
                c += t (crossPre, s, s);
            }
            gline[2].push (enter * c);
            for (int i = 0; i < 3; ++i)
            {
                float a = 0, b = 0;
                for (int k = 0; k < g1.gateCount[i]; ++k) a += g1.gateGain[i][k] * gline[i].at (g1.gateTap[i][k]);
                if (fade < 1) { for (int k = 0; k < g0.gateCount[i]; ++k) b += g0.gateGain[i][k] * gline[i].at (g0.gateTap[i][k]); a = a * fade + b * (1 - fade); }
                v[i] = a;
            }
            for (int s = 0; s < 2; ++s) tank[s] = kGateGain * (v[s] + centerLev[s] * v[2]);
        }
        else for (int s = 0; s < 2; ++s)
        {
            // Medido: en Hall el Cross Predelay no cruza (en Plate se supone igual); el Cross Early Ref. cruza en Room y no en Plate
            direct[s] = t (er1, s, s) + t (er2, s, s) + t (crossEr, plate ? s : 1 - s, s);
            early2[s] = t (er2nd, s, s);
            feed[s]   = t (pre1, s, s) + t (pre2, s, s) + t (crossPre, s, s);
            if (plate)      // un Spread antes de la cola, con dos difusores; el 2nd Predelay se lo salta
            {
                direct[s] += t (er3, s, s);
                for (int k = 0; k < 2; ++k) feed[s] = diffuse (in2[s][k], feed[s], g0.in[s][k], g1.in[s][k], kPlateIn[k]);
                feed[s] += t (pre2nd, s, s) + t (crossPre2, s, s);
            }
            feed[s] *= enter;
        }

        if (! gate && color > 0) { const float m = 0.5f * std::min (1.0f, color), a = feed[0], b = feed[1]; feed[0] = (1 - m) * a + m * b; feed[1] = (1 - m) * b + m * a; }
        // Lineas: 0 LA, 1 LB, 2 RA, 3 RB y, en Plate, 4 LC, 5 RC
        const int lines = gate ? 0 : plate ? 6 : 4;
        static constexpr int side[6] { 0, 0, 1, 1, 0, 1 }, dest[6] { 0, 3, 2, 1, 4, 5 };
        for (int i = 0; i < lines; ++i)
        {
            // Con Infinite (hh) las vueltas dejan de perder: filtros planos y ganancia 1, con paso gradual
            lp[i] += (high + hh * (1 - high)) * (feed[side[i]] + back[i] - lp[i]);
            line[i].push (plate ? lp[i] : i == 1 ? lp[i] * (lbGain + hh * (1 - lbGain)) : (hh > 0 ? (1 - hh) * shelf[i].run (lp[i]) + hh * lp[i] : shelf[i].run (lp[i])));      // LB no lleva el realce de graves; Plate, en ninguna
            float y = 0;
            for (int k = 0; k < 6; ++k) y += weight[k] * x (line[i], g0.out[i][k], g1.out[i][k]);
            tank[side[i]] += i == 1 && ! plate ? y * 1.0268f : y;
        }
        const float k = std::min (1.0f, std::max (hh, move));       // difusores que se mueven dentro de cada vuelta: Movimiento, e Infinite para que no suene a bucle
        if (k <= 0) for (int i = 0; i < lines; ++i) back[dest[i]] = -fb[i] * x (line[i], g0.len[i], g1.len[i], 1);
        else
        {
            tankEnv = std::max (std::max (std::abs (tank[0]), std::abs (tank[1])), tankEnv * 0.99998f);
            const float trim = tankEnv > 0.35f ? 0.998f : 1.0f, depth = 6 + 18 * move;      // si sube mucho, se frena un poco
            for (int i = 0; i < lines; ++i)
            {
                const float y = x (line[i], g0.len[i], g1.len[i], 1); float a = y; for (auto& q : loopAp[i]) a = q.run (a, 0.5f, depth);
                back[dest[i]] = -(fb[i] + hh * (trim - fb[i])) * ((1 - k) * y + k * a);
            }
        }

        for (int k = 0; k < 3; ++k) spreadG[k] += 0.004f * (spreadTo[k] - spreadG[k]);      // muestra a muestra, para que no se oigan escalones
        float out[2];
        for (int s = 0; s < 2; ++s)
        {
            // La cola y el 2nd Early Ref. pasan por cajas Spread iguales pero separadas, para poder silenciar una sin restos de la otra
            float part[2] { early2[s], tank[s] };
            for (int e = gate ? 1 : 0; e < 2; ++e)
            {
                float total = 0;
                for (int c = 0; c < 2; ++c)
                {
                    if (plate && c != s) continue;            // Plate usa una sola cadena por lado
                    float y = part[e];
                    for (int k = 0; k < 3; ++k) y = diffuse (ap[e][s][c][k], y, g0.ap[s][c][k], g1.ap[s][c][k], spreadG[k]);
                    total += y;
                }
                part[e] = total;
            }
            out[s] = (direct[s] + part[0]) * mute[0] * vol[0] + part[1] * mute[1] * vol[1];
        }
        outL = out[0]; outR = out[1]; space (outL, outR); after (outL, outR, heard); finish (outL, outR);
    }

    static void tapWeights (int algorithm, float seconds, float* w) { Tables::tapWeights (meanLength (algorithm), seconds, w); }
    static double meanLength (int algorithm) { return algorithm == algRoom ? 2887.0 : 7219.0; }

    // Los ecos de una reverb corta del Gate: i = 0 izquierda, 1 derecha, 2 centro
    struct GateEcho { int words; float gain; };
    static std::vector<GateEcho> gateEchoes (const HallParams& p, int i)
    {
        Geometry g; geometry (g, p); std::vector<GateEcho> v;
        for (int k = 0; k < g.gateCount[i]; ++k) v.push_back ({ g.gateTap[i][k], g.gateGain[i][k] });
        return v;
    }

    // primeros ecos de la cola por lado (para el dibujo): seis de una linea y seis de la otra
    static std::array<std::vector<int>, 2> firstEchoes (int algorithm, float size)
    {
        HallParams p; p.algorithm = algorithm; p.size = size; Geometry g; geometry (g, p); std::array<std::vector<int>, 2> o;
        for (int i : { 0, 1, 2, 3, 4, 5 }) if (i < 4 || algorithm == algPlate) for (int k = 0; k < 6; ++k) o[i < 4 ? (size_t) i >> 1 : (size_t) i - 4].push_back (g.out[i][k]);
        return o;
    }

    static constexpr int kMaxWords = 32767;
    const Fx& effect (int slot) const { return fx[slot]; }

private:
    struct Geometry { int tap[numTaps][2], out[6][6], len[6], ap[2][2][3], in[2][2], gateCount[3], gateTap[3][kGateTaps]; float gateGain[3][kGateTaps]; int earlyCount[2], earlyTap[2][kEarly]; float earlyGain[2][kEarly]; };

    static int position (int algorithm, float knob) { return Tables::position (knob, algorithm == algHall || algorithm == algPlate ? 10 : 0); }

    static void geometry (Geometry& g, const HallParams& p)
    {
        using T = Tables;
        std::memset (&g, 0, sizeof g);
        if (p.algorithm == algDual) return;
        auto r = [] (double v, int hi) { return std::clamp ((int) std::floor (v + 0.5), 1, hi); };
        for (int t = 0; t < numTaps; ++t) for (int s = 0; s < 2; ++s) g.tap[t][s] = r (p.tap[t][s].words * (double) p.timeScale, 2 * kMaxWords);
        if (p.algorithm == algEarly)
        {
            for (int s = 0; s < 2; ++s) for (const auto& e : p.early)
                if (e[s].level != 0) { const int n = g.earlyCount[s]++; g.earlyTap[s][n] = std::min (2 * kMaxWords, g.tap[pre1][s] + r (e[s].words * (double) p.timeScale, kMaxWords)); g.earlyGain[s][n] = e[s].level; }
            return;
        }
        const int size = position (p.algorithm, std::min (p.size, maxSize (p.algorithm))), spread = position (p.algorithm, std::min (p.spread, maxSpread (p.algorithm)));
        for (int s = 0; s < 2; ++s) for (int c = 0; c < 2; ++c) for (int k = 0; k < 3; ++k) g.ap[s][c][k] = T::between (T::kAp[s][c][k], spread);
        if (p.algorithm == algGate)
        {
            for (int i = 0; i < 3; ++i) g.gateCount[i] = T::gateList (p.gate.voice[i], i, size, false, g.gateTap[i], g.gateGain[i]);
            return;
        }
        const int lines = p.algorithm == algPlate ? 6 : 4;
        for (int i = 0; i < lines; ++i) { for (int k = 0; k < 6; ++k) g.out[i][k] = T::between (T::kOut[i][k], size); g.len[i] = T::between (T::kLen[i], size); }
        if (p.algorithm == algPlate) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) g.in[s][k] = T::between (T::kIn[s][k], spread);
    }

    // Muelle: el primer golpe cuenta como reflexion y el resto como cola (mutes y volumenes)
    void springs (float& outL, float& outR)
    {
        float c[2], t[2]; spring.hold (hh); spring.process (sx, c, t);
        const float k = spring.makeup() * kSpringOut;
        outL = k * (c[0] * mute[0] * vol[0] + t[0] * mute[1] * vol[1]); outR = k * (c[1] * mute[0] * vol[0] + t[1] * mute[1] * vol[1]);
    }

    // Early Reflection y dobles
    void simple (float& outL, float& outR)
    {
        float early[2], tail[2] { 0, 0 };
        for (int s = 0; s < 2; ++s) early[s] = directLev[s] * pres[s];
        if (now.algorithm == algEarly)
            for (int s = 0; s < 2; ++s)
            {
                float a = 0, b = 0;
                for (int k = 0; k < g1.earlyCount[s]; ++k) a += g1.earlyGain[s][k] * pline[s].at (g1.earlyTap[s][k]);
                if (fade < 1) { for (int k = 0; k < g0.earlyCount[s]; ++k) b += g0.earlyGain[s][k] * pline[s].at (g0.earlyTap[s][k]); a = a * fade + b * (1 - fade); }
                early[s] += lev[pre1][s] * a;
            }
        else
        {
            float e1[2], t1[2], e2[2], t2[2];
            slot[0].process (pres[0], e1, t1);
            slot[1].process (pres[1] + send[0] * (e1[0] + t1[0]) + send[1] * (e1[1] + t1[1]), e2, t2);
            for (int s = 0; s < 2; ++s) { early[s] += out1[s] * e1[s] + e2[s]; tail[s] = out1[s] * t1[s] + t2[s]; }
        }
        float out[2];
        for (int s = 0; s < 2; ++s) out[s] = early[s] * mute[0] * vol[0] + tail[s] * mute[1] * vol[1];
        outL = out[0]; outR = out[1];
    }

public:
    // Energia que devuelve la reverb a un golpe en un lado (suma de los dos lados de salida), calculada sobre 96 frecuencias.
    // Sirve para que el mismo Feedback suene parecido en todos los presets. Es una estimacion: no cuenta el Spread ni los cruces
    double returned() const
    {
        const auto lev2 = [this] (int t) { double e = 0; for (int s = 0; s < 2; ++s) e += (double) target.tap[t][s].level * target.tap[t][s].level; return 0.5 * e; };
        double direct = 0; for (int t : { er1, er2, crossEr, er3, er2nd }) direct += lev2 (t);
        const double r2 = 0.5 * ((double) target.reverbLevel[0] * target.reverbLevel[0] + (double) target.reverbLevel[1] * target.reverbLevel[1]);
        const int a = now.algorithm;
        if (a == algDual || a == algSpring) return 1.0;
        if (a == algEarly) { double e = 0; for (int k = 0; k < g1.earlyCount[0]; ++k) e += (double) g1.earlyGain[0][k] * g1.earlyGain[0][k]; return r2 * (direct + e * lev2 (pre1)) + 0.5 * ((double) target.direct[0] * target.direct[0] + (double) target.direct[1] * target.direct[1]); }
        if (a == algGate) { double e = 0; for (int i = 0; i < 3; ++i) for (int k = 0; k < g1.gateCount[i]; ++k) e += (double) g1.gateGain[i][k] * g1.gateGain[i][k]; return r2 * (direct + 0.5 * kGateGain * kGateGain * e * (lev2 (pre1) + lev2 (pre2))); }      // 0,5: ajustado con 4 presets
        const bool plate = a == algPlate; const double feed = lev2 (pre1) + lev2 (pre2) + lev2 (crossPre) + (plate ? lev2 (pre2nd) + lev2 (crossPre2) : 0.0);
        double w2 = 0; for (float w : weight) w2 += (double) w * w;
        double sum = 0; constexpr int N = 96;
        for (int b = 0; b < N; ++b)
        {
            const double om = 3.14159265358979 * (b + 0.5) / N; const std::complex<double> z1 = std::polar (1.0, -om);
            auto pole = [&] (double h) { return h / (1.0 - (1 - h) * z1); };
            const double pres = std::norm (pole (now.presence)), lp = std::norm (pole (high));
            double tail = 0;
            for (int i : { 0, 1, 4 })
            {
                if (i == 4 && ! plate) continue;
                const double f = plate ? 1.0 : i == 1 ? (double) lbGain * lbGain : std::norm (((double) shelf[i].b0 + (double) shelf[i].b1 * z1) / (1.0 + (double) shelf[i].a1 * z1));
                const double h = lp * f, loopG = std::min (0.9995, (double) fb[i] * fb[i] * h);
                tail += w2 * h / (1 - loopG) * (i == 1 && ! plate ? 1.0268 * 1.0268 : 1.0);
            }
            sum += pres * r2 * (direct + feed * tail * (plate ? 0.85 : 1.7));      // ajustado con 40 presets: lo que cruzan LB y RB
        }
        return sum / N;
    }

private:
    // COLOR y Feedback: el pegamento sobre todo lo que sale, y de ahi lo que vuelve a entrar
    void space (float& l, float& r)
    {
        glue.run (l, r, color, move);
        const float y[2] { l, r }; loop.capture (y, fbAmt, fbNorm, now.algorithm == algSpring ? shAmt * kSpringSh : shAmt, shSemis);
    }

    // Efecto y ecualizador de despues
    void after (float& l, float& r, const float* in)
    {
        float y[2] { l * outLev[0], r * outLev[1] }; fx[1].process (y, in);
        if (msNow != target.eqMs) { msNow = target.eqMs; post[0].clear(); post[1].clear(); }
        if (msNow)
        {
            float m = 0.5f * (y[0] + y[1]), d = 0.5f * (y[0] - y[1]);
            if (now.eq[0].on) m = post[0].run (m);
            if (now.eq[1].on) d = post[1].run (d);
            y[0] = m + d; y[1] = m - d;
        }
        else for (int s = 0; s < 2; ++s) if (now.eq[s].on) y[s] = post[s].run (y[s]);
        // Ancho: los lados (lo que es distinto entre L y R) mas o menos fuertes
        { const float w = std::clamp (target.width, 0.0f, 2.0f); widthNow += 0.001f * (w - widthNow); if (std::abs (w - widthNow) < 1e-5f) widthNow = w; }
        if (widthNow != 1.0f) { const float m = 0.5f * (y[0] + y[1]), d = 0.5f * (y[0] - y[1]) * widthNow; y[0] = m + d; y[1] = m - d; }
        l = y[0]; r = y[1];
    }

    void finish (float& l, float& r)
    {
        l *= duck; r *= duck;
        if (fade < 1) fade = std::min (1.0f, fade + 1.0f / 1200);   // 30 ms
        auto ramp = [] (float& m, bool off, float step) { m = off ? std::max (0.0f, m - step) : std::min (1.0f, m + step); };
        for (int i = 0; i < 2; ++i) vol[i] += 0.0015f * (target.volume[i] - vol[i]);                    // muestra a muestra, sin escalones
        ramp (mute[0], target.muteEarly, 1.0f / 400); ramp (mute[1], target.muteTail, 1.0f / 400);      // mutes: 10 ms
        ramp (enter, false, 1.0f / 400); ramp (inGate, hold && now.freeze, 1.0f / 400);
        // Infinite entra en 50 ms; al quitarlo, la cola vuelve a su duracion en 1,5 s (antes caia de golpe con tiempos cortos). Al entrar de cero, difusores limpios
        if (hold) { if (hh <= 0 && move <= 0) for (auto& l : loopAp) for (auto& q : l) q.clear(); hh = std::min (1.0f, hh + 1.0f / 2000); } else hh = std::max (0.0f, hh - 1.0f / 60000);
        ramp (duck, ducking, 1.0f / 200);                           // al cambiar de tipo, un fundido de 5 ms
    }

    // Lectura con fundido entre la geometria vieja y la nueva. adj: 1 si la muestra actual aun no esta en la linea
    float x (const Line& l, int d0, int d1, int adj = 0) const
    {
        const float a = l.at (d1 - adj);
        return fade >= 1 ? a : a * fade + l.at (d0 - adj) * (1 - fade);
    }
    float diffuse (Line& d, float y, int d0, int d1, float gc) const
    {
        const float z = x (d, d0, d1, 1), w = y - gc * z;
        d.push (w);
        return gc * w + z;
    }
    float t (int tap, int from, int to) const { return lev[tap][to] == 0 ? 0.0f : lev[tap][to] * x (pline[from], g0.tap[tap][to], g1.tap[tap][to]); }

    void levels (float k)
    {
        for (int i = 0; i < numTaps; ++i) for (int s = 0; s < 2; ++s) { lev[i][s] += k * (target.tap[i][s].level - lev[i][s]); if (std::abs (target.tap[i][s].level - lev[i][s]) < 1e-5f) lev[i][s] = target.tap[i][s].level; }
        for (int s = 0; s < 2; ++s) { rev[s] += k * (target.reverbLevel[s] - rev[s]); centerLev[s] += k * (target.gate.center[s] - centerLev[s]); directLev[s] += k * (target.direct[s] - directLev[s]); pan[s] += k * (target.pan[s] - pan[s]); send[s] += k * (target.dual.send[s] - send[s]); out1[s] += k * (target.dual.out1[s] - out1[s]); outLev[s] += k * (target.output[s] - outLev[s]); }
        earlySend += k * (target.earlySend - earlySend);
    }

    void control()
    {
        if (pending && now.algorithm != target.algorithm && duck > 0) ducking = true;      // primero se calla; luego se cambia
        else if (pending && fade >= 1)
        {
            ducking = false;
            Geometry g; geometry (g, target); g0 = g1;
            if (std::memcmp (&g, &g1, sizeof g) != 0) { g1 = g; fade = 0; }
            if (now.algorithm != target.algorithm)
            {   // en silencio: se vacia todo menos la linea de entrada, y el tipo nuevo empieza limpio
                for (auto& q : slot) q.restart();
                for (auto& l : line) l.clear();
                for (auto& l : gline) l.clear();
                for (auto& e : ap) for (auto& q : e) for (auto& c : q) for (auto& a : c) a.clear();
                for (auto& q : in2) for (auto& a : q) a.clear();
                for (int i = 0; i < 6; ++i) { lp[i] = back[i] = 0; shelf[i].z = 0; }
                now.algorithm = target.algorithm; coefs(); enter = 0; clearSpace();      // lo que entra en lo recien vaciado, poco a poco
            }
            pending = false;
        }
        constexpr float k = 0.04f;                       // unos 20 ms
        levels (k);
        auto go = [] (float& a, float b) { const float d = b - a; if (std::abs (d) < 1e-6f * (1 + std::abs (b))) { const bool c = a != b; a = b; return c; } a += 0.04f * d; return true; };
        bool c = go (now.time, target.time);
        c |= go (now.gate.release, target.gate.release); c |= go (now.presence, target.presence); c |= go (now.rotateHigh, target.rotateHigh);
        c |= go (now.rotateBassHz, target.rotateBassHz); c |= go (now.rotateBassDb, target.rotateBassDb);
        go (now.spring.drive, target.spring.drive); go (now.spring.time, target.spring.time); go (now.spring.tone, target.spring.tone); spring.set (now.spring);
        c |= go (now.color, target.color); c |= go (now.move, target.move); move = now.move / kRef; go (now.fbLowHz, target.fbLowHz); go (now.fbHighHz, target.fbHighHz);
        if (now.infinite != target.infinite || now.freeze != target.freeze) { now.infinite = target.infinite; now.freeze = target.freeze; c = true; }
        go (fbAmt, now.freeze && hasHold (now) ? 0.0f : target.feedback); go (shAmt, now.freeze && hasHold (now) ? 0.0f : target.shimmer * target.shimmer); color = now.color / kRef; shSemis = target.shimmerSemis; loop.set (now.fbLowHz, now.fbHighHz);
        for (auto [n, t] : { std::pair<EqParams*, const EqParams*> { &now.eq[0], &target.eq[0] }, { &now.eq[1], &target.eq[1] }, { &now.preEq[0], &target.preEq[0] }, { &now.preEq[1], &target.preEq[1] } })
        {
            c |= go (n->bassHz, t->bassHz); c |= go (n->bassDb, t->bassDb); c |= go (n->midHz, t->midHz); c |= go (n->midDb, t->midDb);
            c |= go (n->midQ, t->midQ); c |= go (n->trebleHz, t->trebleHz); c |= go (n->trebleDb, t->trebleDb); n->on = t->on;
        }
        if (c) coefs();
    }

    static void spreadGains (const HallParams& p, float* g)
    {
        if (p.algorithm == algGate) Tables::gateSpread (p.gate.release, g); else Tables::timeSpread (p.time * (p.algorithm == algRoom ? 25.0f : 10.0f), g);
    }

    void coefs()
    {
        hold = hasHold (now);
        spreadGains (now, spreadTo);
        if (now.algorithm >= algGate) { for (int s = 0; s < 2; ++s) { pre[s].set (now.preEq[s]); post[s].set (now.eq[s]); } fbNorm = now.algorithm == algGate ? (float) (0.78 / std::sqrt (std::max (0.05, returned()))) : now.algorithm == algEarly ? 0.88f : now.algorithm == algSpring ? kSpringFb : 0.6f; return; }
        tapWeights (now.algorithm, now.time, weight);
        // Lo que se pierde por vuelta no depende de Size: con Size menor las vueltas son mas cortas y la cola dura menos (medido)
        static constexpr double LL[numAlgorithms][6] { { 7129, 7219, 7393, 7283, 0, 0 }, { 2851, 2887, 2953, 2909, 0, 0 }, { 7129, 7219, 7393, 7283, 7369, 7151 }, {}, {}, {} };
        const double* L = LL[now.algorithm];
        // Del valor del panel a lo medido en los halls 1, 11 y 12 (sus valores exactos se conocen)
        const double n = now.algorithm == algPlate ? 0.0 : now.rotateBassDb, D = std::abs (n) < 0.05 ? 0.0 : 0.973 * n - (n > 0 ? std::min (0.131, 0.25 * n) : 0.0);
        const double lbDb = n > 0 ? std::max (0.0, 0.56 * n - 0.245) : 0.45 * n;   // LB no lleva el filtro: lleva un nivel fijo
        // Duracion real frente a la del panel: 0,985 en Hall; en Room, de 1,02 (1,24 s) a 1,08 (0,52 s)
        const double real = now.algorithm == algRoom ? std::clamp (1.02 + 0.0536 * (1.0 / now.time - 0.806), 1.0, 1.08) : 0.985;
        for (int i = 0; i < 6; ++i)
        {
            double db = -60.0 * L[i] / 40000 / (real * now.time);
            const double lift = i == 1 ? lbDb : std::max (0.0, D);                 // lo maximo que sube en una vuelta
            if (db + lift > -0.02) db = -0.02 - lift;                              // nunca deja de apagarse
            fb[i] = (float) std::pow (10.0, db / 20);
            const float z = shelf[i].z; shelf[i].lowShelf (0.725 * now.rotateBassHz, D); shelf[i].z = z;
        }
        lbGain = (float) std::pow (10.0, lbDb / 20);
        high = now.rotateHigh * (1 - 0.07f * (1 - now.rotateHigh)) * (1 - KDARK * now.move / kRef);    // Movimiento: cada vuelta, algo mas oscura
        // Al 100 %, la cola justo empieza a sostenerse (medido con 45 presets: el punto en que se sostiene cae hacia el 85 % del mando en todos los tipos)
        fbNorm = (float) ((now.algorithm <= algPlate ? 0.56 : now.algorithm == algEarly ? 0.2 : 0.11) / std::sqrt (std::max (0.05, returned())));
        for (int s = 0; s < 2; ++s) { pre[s].set (now.preEq[s]); post[s].set (now.eq[s]); }
    }

    static constexpr float kPlateIn[2] { 0.5625f, 0.65f }, kGateGain = 0.5f;
#ifndef KSPRINGOUT
#define KSPRINGOUT 0.92f
#endif
#ifndef KSPRINGFB
#define KSPRINGFB 0.81f
#endif
    #ifndef KSPRINGSH
#define KSPRINGSH 1.4f
#endif
    static constexpr float kSpringOut = KSPRINGOUT, kSpringFb = KSPRINGFB, kSpringSh = KSPRINGSH;      // el Muelle pierde mucho en agudos: el Shimmer necesita mas      // volumen del Muelle con el Empuje en 4 y su reparto del Feedback
    Spring spring; Turbo turbo; float sx[2] {};
    Line pline[2], line[6], ap[2][2][2][3], in2[2][2], gline[3];
    Geometry g0 {}, g1 {};
    HallParams target, now;
    float lev[numTaps][2] {}, rev[2] { 1, 1 }, weight[6] {}, fb[6] {}, lp[6] {}, back[6] {}, pres[2] {}, fade = 1, lbGain = 1, high = 1, mute[2] { 1, 1 }, vol[2] { 1, 1 }, centerLev[2] {}, directLev[2] {}, pan[2] {}, send[2] {}, out1[2] {}, outLev[2] { 1, 1 }, earlySend = 0, duck = 1, enter = 1, spreadG[3] {}, spreadTo[3] {};
    First shelf[6];
    Eq pre[2], post[2]; bool msNow = false; float widthNow = 1;
    Fx fx[2];
    bool pending = false, ducking = false, hold = false;
    Glue glue; Feedback loop; ModAp loopAp[6][2];
    static constexpr float kRef = 0.7f;      // COLOR y Movimiento al 70 % suenan como el Blackhole del usuario (con su modulacion)
    float shAmt = 0, shSemis = 12;      // shAmt = Shimmer al cuadrado: fino abajo (se notaba cargado al 40-50 % con colas largas); al 100 %, igual
    float color = 0, move = 0, fbAmt = 0, fbNorm = 1, inGate = 1, tankEnv = 0, hh = 0;
    MonoSlot slot[2];
    unsigned count = 0;
};
}
