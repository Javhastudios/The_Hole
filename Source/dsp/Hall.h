#pragma once
// Algoritmo Hall (estereo-estereo) reconstruido a partir de medidas de la Sony DPS-R7. Todo a 40 kHz.
// Tiempos en "palabras": 1 palabra = 0,025 ms.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace hole
{
enum Tap { pre1, pre2, crossPre, er1, er2, er2nd, crossEr, numTaps };

struct TapValue { int words = 1; float level = 0; };   // nivel con signo: negativo = fase invertida

struct EqParams { bool on = false; float bassHz = 500, bassDb = 0, midHz = 1000, midDb = 0, midQ = 1.04f, trebleHz = 4000, trebleDb = 0; };

struct HallParams
{
    TapValue tap[numTaps][2];
    float reverbLevel[2] { 1, 1 };
    float time = 2.0f;        // segundos
    float timeScale = 1.0f;   // escala de todos los retrasos de la linea de entrada
    float presence = 1.0f, rotateHigh = 0.625f, rotateBassHz = 630, rotateBassDb = 0;
    float spread = 1, size = 1;
    EqParams eq;
};

// Filtro de primer orden
struct First
{
    float b0 = 1, b1 = 0, a1 = 0, z = 0;
    float run (float x) { const float y = b0 * x + z; z = b1 * x - a1 * y; return y; }
    void lowShelf (double hz, double db, double gain = 1)
    {
        const double g = std::pow (10.0, db / 20), k = std::tan (3.14159265358979 * std::min (hz, 19000.0) / 40000);
        b0 = (float) (gain * (1 + g * k) / (1 + k)); b1 = (float) (gain * (g * k - 1) / (1 + k)); a1 = (float) ((k - 1) / (1 + k));
    }
    void highShelf (double hz, double db)
    {
        const double g = std::pow (10.0, db / 20), k = std::tan (3.14159265358979 * std::min (hz, 19000.0) / 40000);
        b0 = (float) ((g + k) / (1 + k)); b1 = (float) ((k - g) / (1 + k)); a1 = (float) ((k - 1) / (1 + k));
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void peak (double hz, double db, double q)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * 3.14159265358979 * std::min (hz, 19000.0) / 40000, al = std::sin (w) / (2 * q), c = std::cos (w), n = 1 + al / A;
        b0 = (float) ((1 + al * A) / n); b1 = (float) (-2 * c / n); b2 = (float) ((1 - al * A) / n); a1 = b1; a2 = (float) ((1 - al / A) / n);
    }
};

class Hall
{
public:
    Hall()
    {
        for (auto& l : pline) l.make (17);
        for (auto& l : line) l.make (15);
        for (auto& s : ap) for (auto& c : s) for (auto& a : c) a.make (13);
        setNow (HallParams());
    }

    void reset()
    {
        for (auto& l : pline) l.clear();
        for (auto& l : line) l.clear();
        for (auto& s : ap) for (auto& c : s) for (auto& a : c) a.clear();
        for (int i = 0; i < 4; ++i) { lp[i] = 0; shelf[i].z = 0; back[i] = 0; }
        for (int s = 0; s < 2; ++s) { pres[s] = 0; eqB[s].z = eqT[s].z = 0; eqM[s].z1 = eqM[s].z2 = 0; }
    }

    // Aplica los ajustes de golpe (al empezar)
    void setNow (const HallParams& p) { target = p; now = p; geometry (g1, p); g0 = g1; fade = 1; pending = false; levels (1); coefs(); }
    // Aplica los ajustes sin chasquidos: tiempos con un fundido, lo demas suavizado
    void set (const HallParams& p) { target = p; pending = true; }

    void process (float inL, float inR, float& outL, float& outR)
    {
        if ((count++ & 31) == 0) control();
        const float in[2] { inL, inR };
        float direct[2], early2[2], feed[2];

        for (int s = 0; s < 2; ++s)
        {
            pres[s] += now.presence * (in[s] * rev[s] - pres[s]);
            pline[s].push (pres[s]);
        }
        for (int s = 0; s < 2; ++s)
        {
            const int o = 1 - s;
            direct[s] = t (er1, s, s) + t (er2, s, s) + t (crossEr, o, s);
            early2[s] = t (er2nd, s, s);
            feed[s]   = t (pre1, s, s) + t (pre2, s, s) + t (crossPre, s, s);   // en el Hall de la R7 el Cross Predelay no cruza (medido)
        }

        // Cuatro lineas: 0 LA, 1 LB, 2 RA, 3 RB
        float v[4];
        for (int i = 0; i < 4; ++i)
        {
            lp[i] += high * (feed[i >> 1] + back[i] - lp[i]);
            v[i] = i == 1 ? lp[i] * lbGain : shelf[i].run (lp[i]);      // LB no lleva el realce de graves
            line[i].push (v[i]);
        }
        float tank[2] { 0, 0 };
        for (int i = 0; i < 4; ++i)
        {
            float y = 0;
            for (int k = 0; k < 6; ++k) y += weight[k] * x (line[i], g0.out[i][k], g1.out[i][k]);
            tank[i >> 1] += i == 1 ? y * 1.0268f : y;
        }
        static constexpr int dest[4] { 0, 3, 2, 1 };
        for (int i = 0; i < 4; ++i) back[dest[i]] = -fb[i] * x (line[i], g0.len[i], g1.len[i], 1);

        float out[2];
        static constexpr float gc[3] { 0.5625f, 0.65f, 0.72f };
        for (int s = 0; s < 2; ++s)
        {
            const float e = tank[s] + early2[s];
            float sum = direct[s];
            for (int c = 0; c < 2; ++c)
            {
                float y = e;
                for (int k = 0; k < 3; ++k)
                {
                    auto& d = ap[s][c][k];
                    const float z = x (d, g0.ap[s][c][k], g1.ap[s][c][k], 1);
                    const float w = y - gc[k] * z;
                    y = gc[k] * w + z;
                    d.push (w);
                }
                sum += y;
            }
            if (now.eq.on) sum = eqT[s].run (eqM[s].run (eqB[s].run (sum)));
            out[s] = sum;
        }
        if (fade < 1) fade = std::min (1.0f, fade + 1.0f / 1200);   // 30 ms
        outL = out[0]; outR = out[1];
    }

    // Pesos de las seis salidas. Medidos con Reverb Time a 2,0 y a 2,4 s; en medio se interpola y fuera se mantienen.
    static void tapWeights (float seconds, float* w)
    {
        static constexpr float a[6] { 1, .913f, .891f, .826f, .696f, .6525f }, b[6] { 1, .880f, .844f, .745f, .665f, .589f };
        const float m = std::clamp ((seconds - 2.0f) / 0.4f, 0.0f, 1.0f);
        for (int k = 0; k < 6; ++k) w[k] = 0.3687f * (a[k] + m * (b[k] - a[k])) * (k & 1 ? -1.0f : 1.0f);
    }

    // primeros ecos de la cola por lado (para el dibujo): seis de una linea y seis de la otra
    static std::array<std::array<int, 12>, 2> firstEchoes (float size)
    {
        HallParams p; p.size = size; Geometry g; geometry (g, p); std::array<std::array<int, 12>, 2> o {};
        for (size_t i = 0; i < 4; ++i) for (size_t k = 0; k < 6; ++k) o[i >> 1][(i & 1) * 6 + k] = g.out[i][k];
        return o;
    }

    static constexpr int kMaxWords = 32767;

private:
    struct Line
    {
        std::vector<float> b; int mask = 0, w = 0;
        void make (int bits) { b.assign ((size_t) 1 << bits, 0.0f); mask = (1 << bits) - 1; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        void push (float v) { w = (w + 1) & mask; b[(size_t) w] = v; }
        float at (int d) const { return b[(size_t) ((w - d) & mask)]; }
    };
    struct Geometry { int tap[numTaps][2], out[4][6], len[4], ap[2][2][3]; };

    static bool isPrime (int n) { if (n < 4) return n > 1; if (n % 2 == 0) return false; for (int k = 3; k * k <= n; k += 2) if (n % k == 0) return false; return true; }
    // La R7 tiene una tabla de tiempos por cada valor de Size y Spread. Medidas las de 0,5, 0,8, 1,0 y 1,5;
    // en medio se calcula y se busca el numero primo mas cercano.
    static int between (const int* v, float knob)
    {
        static constexpr int at[4] { 5, 8, 10, 15 };
        const int k = std::clamp ((int) std::floor (knob * 10.0f + 0.5f), 5, 15);
        int i = 0; while (i < 2 && k > at[i + 1]) ++i;
        if (k == at[i]) return v[i];
        if (k == at[i + 1]) return v[i + 1];
        const double u = (double) (k - at[i]) / (at[i + 1] - at[i]);
        const int n = (int) std::floor (std::exp (std::log (v[i]) + u * (std::log (v[i + 1]) - std::log (v[i]))) + 0.5);
        for (int d = 0; d < 60; ++d) { if (isPrime (n - d)) return n - d; if (isPrime (n + d)) return n + d; }
        return n;
    }
    static void geometry (Geometry& g, const HallParams& p)
    {
        // lineas LA, LB, RA, RB; seis salidas de cada una, a Size 0,5 / 0,8 / 1,0 / 1,5
        static constexpr int O[4][6][4] {
            { { 509, 709, 787, 1201 }, { 1201, 1667, 1847, 2819 }, { 1777, 2459, 2731, 4159 }, { 2521, 3491, 3881, 5923 }, { 3359, 4643, 5167, 7867 }, { 4007, 5557, 6163, 9397 } },
            { { 719, 997, 1109, 1693 }, { 1483, 2053, 2281, 2955 }, { 2053, 2843, 3163, 4817 }, { 2953, 4079, 4523, 6917 }, { 3793, 5237, 5827, 8887 }, { 4409, 6101, 6779, 10331 } },
            { { 449, 631, 691, 1061 }, { 1063, 1471, 1637, 2503 }, { 2063, 2857, 3169, 4831 }, { 2857, 3947, 4391, 6701 }, { 3533, 4889, 5437, 8291 }, { 4349, 6029, 6691, 10211 } },
            { { 787, 1093, 1213, 1847 }, { 1637, 2273, 2521, 3851 }, { 2647, 3659, 4075, 6211 }, { 3331, 4621, 5119, 7817 }, { 4139, 5737, 6367, 9719 }, { 4783, 6607, 7349, 11197 } } };
        static constexpr int L[4][4] { { 4637, 6421, 7129, 10867 }, { 4691, 6491, 7219, 11003 }, { 4799, 6637, 7393, 11257 }, { 4723, 6547, 7283, 11087 } };
        static constexpr int A[2][2][3][4] {
            { { { 359, 499, 547, 839 }, { 617, 853, 947, 1447 }, { 1013, 1399, 1559, 2377 } }, { { 433, 601, 677, 1017 }, { 673, 929, 1031, 1567 }, { 953, 1361, 1471, 2267 } } },
            { { { 353, 491, 557, 853 }, { 613, 857, 953, 1439 }, { 1009, 1409, 1553, 2371 } }, { { 439, 607, 673, 1031 }, { 661, 919, 1021, 1559 }, { 967, 1327, 1481, 2251 } } } };
        auto r = [] (double v, int hi) { return std::clamp ((int) std::floor (v + 0.5), 1, hi); };
        for (int t = 0; t < numTaps; ++t) for (int s = 0; s < 2; ++s) g.tap[t][s] = r (p.tap[t][s].words * (double) p.timeScale, 2 * kMaxWords);
        for (int i = 0; i < 4; ++i) { for (int k = 0; k < 6; ++k) g.out[i][k] = between (O[i][k], p.size); g.len[i] = between (L[i], p.size); }
        for (int s = 0; s < 2; ++s) for (int c = 0; c < 2; ++c) for (int k = 0; k < 3; ++k) g.ap[s][c][k] = between (A[s][c][k], p.spread);
    }

    // Lectura con fundido entre la geometria vieja y la nueva. adj: 1 si la muestra actual aun no esta en la linea
    float x (const Line& l, int d0, int d1, int adj = 0) const
    {
        const float a = l.at (d1 - adj);
        return fade >= 1 ? a : a * fade + l.at (d0 - adj) * (1 - fade);
    }
    float t (int tap, int from, int to) const { return lev[tap][to] == 0 ? 0.0f : lev[tap][to] * x (pline[from], g0.tap[tap][to], g1.tap[tap][to]); }

    void levels (float k)
    {
        for (int i = 0; i < numTaps; ++i) for (int s = 0; s < 2; ++s) { lev[i][s] += k * (target.tap[i][s].level - lev[i][s]); if (std::abs (target.tap[i][s].level - lev[i][s]) < 1e-5f) lev[i][s] = target.tap[i][s].level; }
        for (int s = 0; s < 2; ++s) rev[s] += k * (target.reverbLevel[s] - rev[s]);
    }

    void control()
    {
        if (pending && fade >= 1)
        {
            Geometry g; geometry (g, target); g0 = g1;
            if (std::memcmp (&g, &g1, sizeof g) != 0) { g1 = g; fade = 0; }
            pending = false;
        }
        constexpr float k = 0.04f;                       // unos 20 ms
        levels (k);
        auto go = [] (float& a, float b) { const float d = b - a; if (std::abs (d) < 1e-6f * (1 + std::abs (b))) { const bool c = a != b; a = b; return c; } a += 0.04f * d; return true; };
        bool c = go (now.time, target.time);
        c |= go (now.presence, target.presence); c |= go (now.rotateHigh, target.rotateHigh);
        c |= go (now.rotateBassHz, target.rotateBassHz); c |= go (now.rotateBassDb, target.rotateBassDb);
        c |= go (now.eq.bassHz, target.eq.bassHz); c |= go (now.eq.bassDb, target.eq.bassDb); c |= go (now.eq.midHz, target.eq.midHz);
        c |= go (now.eq.midDb, target.eq.midDb); c |= go (now.eq.midQ, target.eq.midQ); c |= go (now.eq.trebleHz, target.eq.trebleHz); c |= go (now.eq.trebleDb, target.eq.trebleDb);
        now.eq.on = target.eq.on;
        if (c) coefs();
    }

    void coefs()
    {
        tapWeights (now.time, weight);
        // Lo que se pierde por vuelta no depende de Size: con Size menor las vueltas son mas cortas y la cola dura menos (medido)
        static constexpr double L[4] { 7129, 7219, 7393, 7283 };
        // Del valor del panel a lo medido en los halls 1, 11 y 12 (sus valores exactos se conocen)
        const double n = now.rotateBassDb, D = std::abs (n) < 0.05 ? 0.0 : 0.973 * n - (n > 0 ? std::min (0.131, 0.25 * n) : 0.0);
        const double lbDb = n > 0 ? std::max (0.0, 0.56 * n - 0.245) : 0.45 * n;   // LB no lleva el filtro: lleva un nivel fijo
        for (int i = 0; i < 4; ++i)
        {
            double db = -60.0 * L[i] / 40000 / (0.985 * now.time);
            const double lift = i == 1 ? lbDb : std::max (0.0, D);                 // lo maximo que sube en una vuelta
            if (db + lift > -0.02) db = -0.02 - lift;                              // nunca deja de apagarse
            fb[i] = (float) std::pow (10.0, db / 20);
            const float z = shelf[i].z; shelf[i].lowShelf (0.725 * now.rotateBassHz, D); shelf[i].z = z;
        }
        lbGain = (float) std::pow (10.0, lbDb / 20);
        high = now.rotateHigh * (1 - 0.07f * (1 - now.rotateHigh));
        for (int s = 0; s < 2; ++s)
        {
            eqB[s].lowShelf (now.eq.bassHz, now.eq.bassDb); eqT[s].highShelf (now.eq.trebleHz, now.eq.trebleDb);
            eqM[s].peak (now.eq.midHz, now.eq.midDb, now.eq.midQ);
        }
    }

    Line pline[2], line[4], ap[2][2][3];
    Geometry g0 {}, g1 {};
    HallParams target, now;
    float lev[numTaps][2] {}, rev[2] { 1, 1 }, weight[6] {}, fb[4] {}, lp[4] {}, back[4] {}, pres[2] {}, fade = 1, lbGain = 1, high = 1;
    First shelf[4], eqB[2], eqT[2];
    Biquad eqM[2];
    bool pending = false;
    unsigned count = 0;
};
}
