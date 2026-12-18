#pragma once
// Algoritmos Hall, Room y Plate (estereo-estereo) reconstruidos a partir de medidas de la Sony DPS-R7. Todo a 40 kHz.
// Tiempos en "palabras": 1 palabra = 0,025 ms.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace hole
{
enum Tap { pre1, pre2, crossPre, er1, er2, er2nd, crossEr, er3, pre2nd, crossPre2, numTaps };   // los tres ultimos, solo en Plate

struct TapValue { int words = 1; float level = 0; };   // nivel con signo: negativo = fase invertida

struct EqParams { bool on = false; float bassHz = 500, bassDb = 0, midHz = 1000, midDb = 0, midQ = 1.04f, trebleHz = 4000, trebleDb = 0; };

enum Algorithm { algHall, algRoom, algPlate, numAlgorithms };
inline bool tapExists (int algorithm, int tap) { return tap < er3 || algorithm == algPlate; }

struct HallParams
{
    int algorithm = algHall;
    TapValue tap[numTaps][2];
    float reverbLevel[2] { 1, 1 };
    float time = 2.0f;        // segundos
    float timeScale = 1.0f;   // escala de todos los retrasos de la linea de entrada
    float presence = 1.0f, rotateHigh = 0.625f, rotateBassHz = 630, rotateBassDb = 0;
    float spread = 1, size = 1;
    EqParams eq, preEq;       // despues y antes de la reverb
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

struct Eq
{
    First bass, treble; Biquad mid;
    float run (float x) { return treble.run (mid.run (bass.run (x))); }
    void clear() { bass.z = treble.z = 0; mid.z1 = mid.z2 = 0; }
    void set (const EqParams& p) { bass.lowShelf (p.bassHz, p.bassDb); treble.highShelf (p.trebleHz, p.trebleDb); mid.peak (p.midHz, p.midDb, p.midQ); }
};

class Hall
{
public:
    Hall()
    {
        for (auto& l : pline) l.make (17);
        for (auto& l : line) l.make (15);
        for (auto& s : ap) for (auto& c : s) for (auto& a : c) a.make (13);
        for (auto& s : in2) for (auto& a : s) a.make (13);
        setNow (HallParams());
    }

    void reset()
    {
        for (auto& l : pline) l.clear();
        for (auto& l : line) l.clear();
        for (auto& s : ap) for (auto& c : s) for (auto& a : c) a.clear();
        for (auto& s : in2) for (auto& a : s) a.clear();
        for (int i = 0; i < 6; ++i) { lp[i] = 0; shelf[i].z = 0; back[i] = 0; }
        for (int s = 0; s < 2; ++s) { pres[s] = 0; pre[s].clear(); post[s].clear(); }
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
            float x0 = in[s] * rev[s];
            if (now.preEq.on) x0 = pre[s].run (x0);
            pres[s] += now.presence * (x0 - pres[s]);
            pline[s].push (pres[s]);
        }
        const bool plate = now.algorithm == algPlate;
        for (int s = 0; s < 2; ++s)
        {
            // Medido: en Hall el Cross Predelay no cruza (en Plate se supone igual); el Cross Early Ref. cruza en Room y no en Plate
            direct[s] = t (er1, s, s) + t (er2, s, s) + t (crossEr, plate ? s : 1 - s, s);
            early2[s] = t (er2nd, s, s);
            feed[s]   = t (pre1, s, s) + t (pre2, s, s) + t (crossPre, s, s);
            if (plate)      // un Spread antes de la cola, con dos difusores; el 2nd Predelay se lo salta
            {
                direct[s] += t (er3, s, s);
                for (int k = 0; k < 2; ++k) feed[s] = diffuse (in2[s][k], feed[s], g0.in[s][k], g1.in[s][k], k);
                feed[s] += t (pre2nd, s, s) + t (crossPre2, s, s);
            }
        }

        // Lineas: 0 LA, 1 LB, 2 RA, 3 RB y, en Plate, 4 LC, 5 RC
        const int lines = plate ? 6 : 4;
        static constexpr int side[6] { 0, 0, 1, 1, 0, 1 }, dest[6] { 0, 3, 2, 1, 4, 5 };
        float tank[2] { 0, 0 };
        for (int i = 0; i < lines; ++i)
        {
            lp[i] += high * (feed[side[i]] + back[i] - lp[i]);
            line[i].push (plate ? lp[i] : i == 1 ? lp[i] * lbGain : shelf[i].run (lp[i]));      // LB no lleva el realce de graves; Plate, en ninguna
            float y = 0;
            for (int k = 0; k < 6; ++k) y += weight[k] * x (line[i], g0.out[i][k], g1.out[i][k]);
            tank[side[i]] += i == 1 && ! plate ? y * 1.0268f : y;
        }
        for (int i = 0; i < lines; ++i) back[dest[i]] = -fb[i] * x (line[i], g0.len[i], g1.len[i], 1);

        float out[2];
        for (int s = 0; s < 2; ++s)
        {
            const float e = tank[s] + early2[s];
            float sum = direct[s];
            for (int c = 0; c < 2; ++c)
            {
                if (plate && c != s) continue;            // Plate usa una sola cadena por lado
                float y = e;
                for (int k = 0; k < 3; ++k) y = diffuse (ap[s][c][k], y, g0.ap[s][c][k], g1.ap[s][c][k], k);
                sum += y;
            }
            if (now.eq.on) sum = post[s].run (sum);
            out[s] = sum;
        }
        if (fade < 1) fade = std::min (1.0f, fade + 1.0f / 1200);   // 30 ms
        outL = out[0]; outR = out[1];
    }

    // Pesos de las seis salidas de cada linea. Siguen a lo que vuelve en cada vuelta (g), igual en Hall y en Room.
    // Medidos en cinco presets, entre g = 0,38 y 0,67; fuera se mantienen.
    static void tapWeights (int algorithm, float seconds, float* w)
    {
        static constexpr float at[5] { 0.383f, 0.500f, 0.536f, 0.595f, 0.668f };
        static constexpr float v[5][6] { { 0.261f, 0.2525f, 0.2455f, 0.2455f, 0.187f, 0.2165f }, { 0.3300f, 0.3085f, 0.2996f, 0.2927f, 0.2435f, 0.2363f },
                                         { 0.3510f, 0.3205f, 0.3127f, 0.2899f, 0.2443f, 0.2290f }, { 0.3870f, 0.3406f, 0.3266f, 0.2883f, 0.2574f, 0.2279f },
                                         { 0.4265f, 0.3800f, 0.3500f, 0.3124f, 0.2810f, 0.2440f } };
        const float g = std::clamp ((float) std::pow (10.0, -3.0 * meanLength (algorithm) / (40000.0 * seconds)), at[0], at[4]);
        int i = 0; while (i < 3 && g > at[i + 1]) ++i;
        const float m = (g - at[i]) / (at[i + 1] - at[i]);
        for (int k = 0; k < 6; ++k) w[k] = (v[i][k] + m * (v[i + 1][k] - v[i][k])) * (k & 1 ? -1.0f : 1.0f);
    }
    static double meanLength (int algorithm) { return algorithm == algRoom ? 2887.0 : 7219.0; }

    // primeros ecos de la cola por lado (para el dibujo): seis de una linea y seis de la otra
    static std::array<std::vector<int>, 2> firstEchoes (int algorithm, float size)
    {
        HallParams p; p.algorithm = algorithm; p.size = size; Geometry g; geometry (g, p); std::array<std::vector<int>, 2> o;
        for (int i : { 0, 1, 2, 3, 4, 5 }) if (i < 4 || algorithm == algPlate) for (int k = 0; k < 6; ++k) o[i < 4 ? (size_t) i >> 1 : (size_t) i - 4].push_back (g.out[i][k]);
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
    struct Geometry { int tap[numTaps][2], out[6][6], len[6], ap[2][2][3], in[2][2]; };

    static bool isPrime (int n) { if (n < 4) return n > 1; if (n % 2 == 0) return false; for (int k = 3; k * k <= n; k += 2) if (n % k == 0) return false; return true; }
    // La R7 tiene una tabla de tiempos por cada valor de Size y Spread. Aqui estan las medidas (at: valor del mando x 10);
    // las de en medio se calculan y se busca el numero primo mas cercano.
    template <int N> static int between (const int (&at)[N], const int* v, float knob)
    {
        const int k = (int) std::floor (knob * 10.0f + 0.5f);
        int i = 0; while (i < N - 2 && k > at[i + 1]) ++i;
        for (int j = 0; j < N; ++j) if (k == at[j]) return v[j];
        double n;
        if (k < at[0]) n = v[0] * (double) k / at[0];
        else if (k > at[N - 1]) n = v[N - 1] * (double) k / at[N - 1];
        else n = std::exp (std::log (v[i]) + (double) (k - at[i]) / (at[i + 1] - at[i]) * (std::log (v[i + 1]) - std::log (v[i])));
        return near (std::max (3, (int) std::floor (n + 0.5)));
    }
    static int near (int m) { for (int d = 0; d < 60; ++d) { if (isPrime (m - d)) return m - d; if (isPrime (m + d)) return m + d; } return m; }
    template <int NS, int NP>
    static void fill (Geometry& g, const HallParams& p, const int (&as)[NS], const int (&O)[4][6][NS], const int (&L)[4][NS], const int (&ap)[NP], const int (&A)[2][2][3][NP])
    {
        for (int i = 0; i < 4; ++i) { for (int k = 0; k < 6; ++k) g.out[i][k] = between (as, O[i][k], p.size); g.len[i] = between (as, L[i], p.size); }
        for (int s = 0; s < 2; ++s) for (int c = 0; c < 2; ++c) for (int k = 0; k < 3; ++k) g.ap[s][c][k] = between (ap, A[s][c][k], p.spread);
    }
    static void geometry (Geometry& g, const HallParams& p)
    {
        g = {};
        auto r = [] (double v, int hi) { return std::clamp ((int) std::floor (v + 0.5), 1, hi); };
        for (int t = 0; t < numTaps; ++t) for (int s = 0; s < 2; ++s) g.tap[t][s] = r (p.tap[t][s].words * (double) p.timeScale, 2 * kMaxWords);
        // Lineas LA, LB, RA, RB; seis salidas de cada una. Difusores: lado, cadena, orden.
        if (p.algorithm == algRoom)
        {
            static constexpr int size[2] { 7, 10 }, spread[2] { 5, 10 };
            static constexpr int O[4][6][2] {
                { { 211, 313 }, { 509, 739 }, { 751, 1093 }, { 1069, 1553 }, { 1423, 2063 }, { 1693, 2467 } },
                { { 307, 443 }, { 631, 911 }, { 863, 1259 }, { 1249, 1811 }, { 1601, 2333 }, { 1861, 2711 } },
                { { 191, 277 }, { 449, 653 }, { 877, 1277 }, { 1213, 1759 }, { 1493, 2179 }, { 1847, 2677 } },
                { { 337, 487 }, { 691, 1009 }, { 1117, 1627 }, { 1409, 2053 }, { 1753, 2549 }, { 2017, 2939 } } };
            static constexpr int L[4][2] { { 1951, 2851 }, { 1987, 2887 }, { 2029, 2953 }, { 1999, 2909 } };
            static constexpr int A[2][2][3][2] {
                { { { 89, 223 }, { 157, 379 }, { 251, 619 } }, { { 113, 271 }, { 163, 419 }, { 239, 587 } } },
                { { { 97, 211 }, { 151, 383 }, { 257, 631 } }, { { 109, 269 }, { 167, 409 }, { 241, 593 } } } };
            fill (g, p, size, O, L, spread, A);
        }
        else
        {
            static constexpr int at[4] { 5, 8, 10, 15 };
            static constexpr int O[4][6][4] {
                { { 509, 709, 787, 1201 }, { 1201, 1667, 1847, 2819 }, { 1777, 2459, 2731, 4159 }, { 2521, 3491, 3881, 5923 }, { 3359, 4643, 5167, 7867 }, { 4007, 5557, 6163, 9397 } },
                { { 719, 997, 1109, 1693 }, { 1483, 2053, 2281, 2955 }, { 2053, 2843, 3163, 4817 }, { 2953, 4079, 4523, 6917 }, { 3793, 5237, 5827, 8887 }, { 4409, 6101, 6779, 10331 } },
                { { 449, 631, 691, 1061 }, { 1063, 1471, 1637, 2503 }, { 2063, 2857, 3169, 4831 }, { 2857, 3947, 4391, 6701 }, { 3533, 4889, 5437, 8291 }, { 4349, 6029, 6691, 10211 } },
                { { 787, 1093, 1213, 1847 }, { 1637, 2273, 2521, 3851 }, { 2647, 3659, 4075, 6211 }, { 3331, 4621, 5119, 7817 }, { 4139, 5737, 6367, 9719 }, { 4783, 6607, 7349, 11197 } } };
            static constexpr int L[4][4] { { 4637, 6421, 7129, 10867 }, { 4691, 6491, 7219, 11003 }, { 4799, 6637, 7393, 11257 }, { 4723, 6547, 7283, 11087 } };
            static constexpr int A[2][2][3][4] {
                { { { 359, 499, 547, 839 }, { 617, 853, 947, 1447 }, { 1013, 1399, 1559, 2377 } }, { { 433, 601, 677, 1017 }, { 673, 929, 1031, 1567 }, { 953, 1361, 1471, 2267 } } },
                { { { 353, 491, 557, 853 }, { 613, 857, 953, 1439 }, { 1009, 1409, 1553, 2371 } }, { { 439, 607, 673, 1031 }, { 661, 919, 1021, 1559 }, { 967, 1327, 1481, 2251 } } } };
            fill (g, p, at, O, L, at, A);
            if (p.algorithm == algPlate)
            {   // LC y RC, y los difusores de entrada. Medidos a 1,0; el resto, con la proporcion de las demas tablas
                static constexpr int C[2][6] { { 701, 1627, 3181, 4397, 5431, 6701 }, { 773, 1861, 2729, 3889, 5153, 6151 } }, CL[2] { 7369, 7151 }, I[2][2] { { 631, 1117 }, { 617, 1181 } };
                auto sc = [] (int v, float knob) { const int t[4] { (int) std::lround (v * 0.65), (int) std::lround (v * 0.9), v, (int) std::lround (v * 1.525) }; return near (between (at, t, knob)); };
                for (int s = 0; s < 2; ++s)
                {
                    for (int k = 0; k < 6; ++k) g.out[4 + s][k] = sc (C[s][k], p.size);
                    g.len[4 + s] = sc (CL[s], p.size);
                    for (int k = 0; k < 2; ++k) g.in[s][k] = sc (I[s][k], p.spread);
                }
            }
        }
    }

    // Lectura con fundido entre la geometria vieja y la nueva. adj: 1 si la muestra actual aun no esta en la linea
    float x (const Line& l, int d0, int d1, int adj = 0) const
    {
        const float a = l.at (d1 - adj);
        return fade >= 1 ? a : a * fade + l.at (d0 - adj) * (1 - fade);
    }
    float diffuse (Line& d, float y, int d0, int d1, int k) const
    {
        static constexpr float gc[3] { 0.5625f, 0.65f, 0.72f };
        const float z = x (d, d0, d1, 1), w = y - gc[k] * z;
        d.push (w);
        return gc[k] * w + z;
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
            if (now.algorithm != target.algorithm)
            {   // lo que el tipo nuevo usa y el anterior no, empieza vacio
                if (target.algorithm == algPlate)
                {
                    for (int i : { 4, 5 }) { line[i].clear(); lp[i] = 0; back[i] = 0; }
                    for (auto& s : in2) for (auto& a : s) a.clear();
                }
                else if (now.algorithm == algPlate) for (int s = 0; s < 2; ++s) for (auto& a : ap[s][1 - s]) a.clear();
                now.algorithm = target.algorithm; coefs();
            }
            pending = false;
        }
        constexpr float k = 0.04f;                       // unos 20 ms
        levels (k);
        auto go = [] (float& a, float b) { const float d = b - a; if (std::abs (d) < 1e-6f * (1 + std::abs (b))) { const bool c = a != b; a = b; return c; } a += 0.04f * d; return true; };
        bool c = go (now.time, target.time);
        c |= go (now.presence, target.presence); c |= go (now.rotateHigh, target.rotateHigh);
        c |= go (now.rotateBassHz, target.rotateBassHz); c |= go (now.rotateBassDb, target.rotateBassDb);
        for (auto [n, t] : { std::pair<EqParams*, const EqParams*> { &now.eq, &target.eq }, { &now.preEq, &target.preEq } })
        {
            c |= go (n->bassHz, t->bassHz); c |= go (n->bassDb, t->bassDb); c |= go (n->midHz, t->midHz); c |= go (n->midDb, t->midDb);
            c |= go (n->midQ, t->midQ); c |= go (n->trebleHz, t->trebleHz); c |= go (n->trebleDb, t->trebleDb); n->on = t->on;
        }
        if (c) coefs();
    }

    void coefs()
    {
        tapWeights (now.algorithm, now.time, weight);
        // Lo que se pierde por vuelta no depende de Size: con Size menor las vueltas son mas cortas y la cola dura menos (medido)
        static constexpr double LL[numAlgorithms][6] { { 7129, 7219, 7393, 7283, 0, 0 }, { 2851, 2887, 2953, 2909, 0, 0 }, { 7129, 7219, 7393, 7283, 7369, 7151 } };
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
        high = now.rotateHigh * (1 - 0.07f * (1 - now.rotateHigh));
        for (int s = 0; s < 2; ++s) { pre[s].set (now.preEq); post[s].set (now.eq); }
    }

    Line pline[2], line[6], ap[2][2][3], in2[2][2];
    Geometry g0 {}, g1 {};
    HallParams target, now;
    float lev[numTaps][2] {}, rev[2] { 1, 1 }, weight[6] {}, fb[6] {}, lp[6] {}, back[6] {}, pres[2] {}, fade = 1, lbGain = 1, high = 1;
    First shelf[6];
    Eq pre[2], post[2];
    bool pending = false;
    unsigned count = 0;
};
}
