#pragma once
// Algoritmos Hall, Room, Plate y Gate (estereo-estereo) reconstruidos a partir de medidas de la Sony DPS-R7. Todo a 40 kHz.
// Tiempos en "palabras": 1 palabra = 0,025 ms.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace hole
{
enum Tap { pre1, pre2, crossPre, er1, er2, er2nd, crossEr, er3, pre2nd, crossPre2, numTaps };   // los tres ultimos, solo en Plate. En Gate, crossPre es Center Predelay

struct TapValue { int words = 1; float level = 0; };   // nivel con signo: negativo = fase invertida

struct EqParams { bool on = false; float bassHz = 500, bassDb = 0, midHz = 1000, midDb = 0, midQ = 1.04f, trebleHz = 4000, trebleDb = 0; };

enum Algorithm { algHall, algRoom, algPlate, algGate, numAlgorithms };
inline bool tapExists (int algorithm, int tap) { return algorithm == algGate ? tap <= er1 : tap < er3 || algorithm == algPlate; }
// Size y Spread llegan mas lejos en unos tipos que en otros
inline float maxSpread (int algorithm) { return algorithm == algRoom || algorithm == algGate ? 2.5f : 1.5f; }
inline float maxSize (int algorithm) { return algorithm == algGate ? 2.5f : 1.5f; }

// Gate: tres reverbs cortas (izquierda, derecha y centro)
enum EnvelopeForm { envLinear1, envLinear2, envExp1, envExp2 };      // las 1, todos los ecos con la misma fase; las 2, alternando
struct GateVoice { int words = 4800, form = envLinear2; bool reverse = false; float seconds = 99.99f; };
struct GateParams { GateVoice voice[3]; float center[2] { 0.2f, 0.2f }; float release = 50; };
static constexpr int kGateTaps = 19;      // 18 de la tabla y el final, que cae en el Gate Time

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
    GateParams gate;
    bool muteEarly = false, muteTail = false;     // no tocan los niveles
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
        for (auto& e : ap) for (auto& s : e) for (auto& c : s) for (auto& a : c) a.make (13);
        for (auto& l : gline) l.make (15);
        for (auto& s : in2) for (auto& a : s) a.make (13);
        setNow (HallParams());
    }

    void reset()
    {
        for (auto& l : pline) l.clear();
        for (auto& l : line) l.clear();
        for (auto& e : ap) for (auto& s : e) for (auto& c : s) for (auto& a : c) a.clear();
        for (auto& l : gline) l.clear();
        for (auto& s : in2) for (auto& a : s) a.clear();
        for (int i = 0; i < 6; ++i) { lp[i] = 0; shelf[i].z = 0; back[i] = 0; }
        for (int s = 0; s < 2; ++s) { pres[s] = 0; pre[s].clear(); post[s].clear(); }
    }

    // Aplica los ajustes de golpe (al empezar)
    void setNow (const HallParams& p) { target = p; now = p; geometry (g1, p); g0 = g1; fade = 1; pending = false; levels (1); coefs(); for (int k = 0; k < 3; ++k) spreadG[k] = spreadTo[k]; mute[0] = p.muteEarly ? 0.0f : 1.0f; mute[1] = p.muteTail ? 0.0f : 1.0f; }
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
        const bool plate = now.algorithm == algPlate, gate = now.algorithm == algGate;
        float tank[2] { 0, 0 };
        if (gate)
        {
            // Cada reverb corta es una lista fija de ecos, sin nada que vuelva. La central sale por los dos lados
            float c = 0, v[3];
            for (int s = 0; s < 2; ++s)
            {
                direct[s] = t (er1, s, s); early2[s] = 0; feed[s] = 0;
                gline[s].push (t (pre1, s, s) + t (pre2, s, s));
                c += t (crossPre, s, s);
            }
            gline[2].push (c);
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
        }

        // Lineas: 0 LA, 1 LB, 2 RA, 3 RB y, en Plate, 4 LC, 5 RC
        const int lines = gate ? 0 : plate ? 6 : 4;
        static constexpr int side[6] { 0, 0, 1, 1, 0, 1 }, dest[6] { 0, 3, 2, 1, 4, 5 };
        for (int i = 0; i < lines; ++i)
        {
            lp[i] += high * (feed[side[i]] + back[i] - lp[i]);
            line[i].push (plate ? lp[i] : i == 1 ? lp[i] * lbGain : shelf[i].run (lp[i]));      // LB no lleva el realce de graves; Plate, en ninguna
            float y = 0;
            for (int k = 0; k < 6; ++k) y += weight[k] * x (line[i], g0.out[i][k], g1.out[i][k]);
            tank[side[i]] += i == 1 && ! plate ? y * 1.0268f : y;
        }
        for (int i = 0; i < lines; ++i) back[dest[i]] = -fb[i] * x (line[i], g0.len[i], g1.len[i], 1);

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
            float sum = (direct[s] + part[0]) * mute[0] + part[1] * mute[1];
            if (now.eq.on) sum = post[s].run (sum);
            out[s] = sum;
        }
        if (fade < 1) fade = std::min (1.0f, fade + 1.0f / 1200);   // 30 ms
        auto ramp = [] (float& m, bool off) { m = off ? std::max (0.0f, m - 1.0f / 400) : std::min (1.0f, m + 1.0f / 400); };   // mutes: 10 ms
        ramp (mute[0], target.muteEarly); ramp (mute[1], target.muteTail);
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

private:
    struct Line
    {
        std::vector<float> b; int mask = 0, w = 0;
        void make (int bits) { b.assign ((size_t) 1 << bits, 0.0f); mask = (1 << bits) - 1; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        void push (float v) { w = (w + 1) & mask; b[(size_t) w] = v; }
        float at (int d) const { return b[(size_t) ((w - d) & mask)]; }
    };
    struct Geometry { int tap[numTaps][2], out[6][6], len[6], ap[2][2][3], in[2][2], gateCount[3], gateTap[3][kGateTaps]; float gateGain[3][kGateTaps]; };

    static bool isPrime (int n) { if (n < 4) return n > 1; if (n % 2 == 0) return false; for (int k = 3; k * k <= n; k += 2) if (n % k == 0) return false; return true; }
    static int near (int m) { for (int d = 0; d < 60; ++d) { if (isPrime (m - d)) return m - d; if (isPrime (m + d)) return m + d; } return m; }

    // La R7 tiene una unica tabla de tiempos para Size y otra para Spread, con 21 posiciones, de 5 a 25. Room usa de la 5 a la 15, Hall y Plate
    // de la 15 a la 25, y Gate, todas. Aqui estan las medidas; un 0 es una sin medir. Las que faltan se calculan y se busca el primo mas cercano.
    static int position (int algorithm, float knob) { return (int) std::floor (knob * 10.0f + 0.5f) + (algorithm == algHall || algorithm == algPlate ? 10 : 0); }
    static constexpr int kPos = 10, kAt[kPos] { 5, 7, 10, 15, 16, 18, 20, 22, 24, 25 };
    static int between (const int* v, int k)
    {
        for (int j = 0; j < kPos; ++j) if (k == kAt[j] && v[j] != 0) return v[j];
        int a = -1, b = -1;
        for (int j = 0; j < kPos; ++j) if (v[j] != 0) { if (kAt[j] < k) a = j; else if (b < 0) b = j; }
        double n;
        if (a < 0) n = v[b] * (double) k / kAt[b];
        else if (b < 0) n = v[a] * (double) k / kAt[a];
        else n = std::exp (std::log (v[a]) + (double) (k - kAt[a]) / (kAt[b] - kAt[a]) * (std::log (v[b]) - std::log (v[a])));
        return near (std::max (3, (int) std::floor (n + 0.5)));
    }
    // Salidas de las lineas LA, LB, RA, RB, LC y RC. El Gate usa las mismas como lista de ecos: LA y LB a la izquierda, LC y RC a la derecha, RA y RB en el centro
    static constexpr int kOut[6][6][kPos] { { { 127, 211, 313, 509, 547, 709, 787, 947, 1103, 1201 }, { 307, 509, 739, 1201, 1297, 1667, 1847, 2221, 2591, 2819 }, { 443, 751, 1093, 1777, 1913, 2459, 2731, 3271, 3823, 4159 }, { 631, 1069, 1553, 2521, 2719, 3491, 3881, 4657, 5437, 5923 }, { 839, 1423, 2063, 3359, 3613, 4643, 5167, 6197, 7229, 7867 }, { 997, 1693, 2467, 4007, 0, 5557, 6163, 7393, 8627, 9397 } },
          { { 179, 307, 443, 719, 773, 997, 1109, 1327, 1549, 1693 }, { 373, 631, 911, 1483, 1597, 2053, 2281, 2741, 3191, 2955 }, { 509, 863, 1259, 2053, 2213, 2843, 3163, 3797, 4423, 4817 }, { 741, 1249, 1811, 2953, 3169, 4079, 4523, 5441, 6353, 6917 }, { 947, 1601, 2333, 3793, 0, 5237, 5827, 6991, 8161, 8887 }, { 1103, 1861, 2711, 4409, 0, 6101, 6779, 8123, 9479, 10331 } },
          { { 113, 191, 277, 449, 0, 631, 691, 839, 971, 1061 }, { 263, 449, 653, 1063, 0, 1471, 1637, 1951, 2287, 2503 }, { 521, 877, 1277, 2063, 0, 2857, 3169, 3803, 4441, 4831 }, { 709, 1213, 1759, 2857, 0, 3947, 4391, 5273, 6151, 6701 }, { 883, 1493, 2179, 3533, 0, 4889, 5437, 6521, 7607, 8291 }, { 1087, 1847, 2677, 4349, 0, 6029, 6691, 8039, 9371, 10211 } },
          { { 197, 337, 487, 787, 0, 1093, 1213, 1459, 1699, 1847 }, { 409, 691, 1009, 1637, 0, 2273, 2521, 3023, 3533, 3851 }, { 661, 1117, 1627, 2647, 0, 3659, 4075, 4889, 5701, 6211 }, { 829, 1409, 2053, 3331, 0, 4621, 5119, 6151, 7177, 7817 }, { 1033, 1753, 2549, 4139, 0, 5737, 6367, 7639, 8923, 9719 }, { 1193, 2017, 2939, 4783, 0, 6607, 7349, 8819, 10289, 11197 } },
          { { 127, 0, 281, 0, 479, 619, 701, 829, 977, 1051 }, { 269, 0, 659, 0, 1129, 1481, 1627, 1973, 2293, 2477 }, { 503, 0, 1249, 0, 2203, 2851, 3181, 3821, 4447, 4861 }, { 719, 0, 1753, 0, 3067, 3967, 4397, 5261, 6143, 6691 }, { 887, 0, 2161, 0, 0, 4903, 5431, 6529, 7621, 8293 }, { 1091, 0, 2683, 0, 0, 6011, 6701, 8017, 9377, 10193 } },
          { { 131, 0, 317, 0, 557, 701, 773, 941, 1097, 1193 }, { 293, 0, 743, 0, 1291, 1663, 1861, 2213, 2593, 2833 }, { 449, 0, 1091, 0, 1907, 2447, 2729, 3299, 3833, 4177 }, { 619, 0, 1559, 0, 2713, 3499, 3889, 4663, 5431, 5903 }, { 829, 0, 2069, 0, 3607, 4649, 5153, 6173, 7219, 7873 }, { 1009, 0, 2459, 0, 0, 5528, 6151, 7411, 8629, 9403 } } };
    // Ecos 14 a 18 del Gate: izquierda, derecha, centro
    static constexpr int kGateLate[3][5][kPos] { { { 1290, 0, 3164, 0, 0, 7130, 0, 0, 0, 12068 }, { 1350, 0, 3330, 0, 0, 7488, 0, 0, 0, 12696 }, { 1470, 0, 3590, 0, 0, 8088, 0, 0, 0, 13686 }, { 1544, 0, 3798, 0, 0, 8544, 0, 0, 0, 13958 }, { 1606, 0, 3944, 0, 0, 8880, 0, 0, 0, 15026 } },
          { { 1280, 0, 3138, 0, 0, 7016, 0, 0, 0, 11934 }, { 1324, 0, 3256, 0, 0, 7354, 0, 0, 0, 12454 }, { 1422, 0, 3516, 0, 0, 7878, 0, 0, 0, 13360 }, { 1486, 0, 3682, 0, 0, 8316, 0, 0, 0, 13838 }, { 1642, 0, 4030, 0, 0, 9100, 0, 0, 0, 15438 } },
          { { 1314, 0, 3230, 0, 0, 7268, 0, 0, 0, 12318 }, { 1378, 0, 3396, 0, 0, 7640, 0, 0, 0, 12934 }, { 1464, 0, 3606, 0, 0, 8108, 0, 0, 0, 13760 }, { 1590, 0, 3918, 0, 0, 8820, 0, 0, 0, 14938 }, { 1722, 0, 4230, 0, 0, 9494, 0, 0, 0, 16088 } } };
    // Largo de las lineas. La posicion 5, y LC y RC en la 15, la 18 y la 25, calculadas
    static constexpr int kLen[6][kPos] { { 1153, 1951, 2851, 4637, 0, 6421, 7129, 8563, 9973, 10867 }, { 1171, 1987, 2887, 4691, 0, 6491, 7219, 8663, 10103, 11003 }, { 1193, 2029, 2953, 4799, 0, 6637, 7393, 8861, 10337, 11257 }, { 1181, 1999, 2909, 4723, 0, 6547, 7283, 8719, 10177, 11087 }, { 0, 0, 0, 4789, 0, 6637, 7369, 8849, 10333, 11239 }, { 0, 0, 0, 4649, 0, 6427, 7151, 8543, 10007, 10903 } };
    // Difusores de Spread: lado, cadena, orden. Los dos de entrada del Plate, medidos en la 15, la 20 y la 22
    static constexpr int kAp[2][2][3][kPos] { { { { 89, 0, 223, 359, 0, 499, 547, 661, 0, 839 }, { 157, 0, 379, 617, 0, 853, 947, 1129, 0, 1447 }, { 251, 0, 619, 1013, 0, 1399, 1559, 1871, 0, 2377 } },
          { { 113, 0, 271, 433, 0, 601, 677, 797, 0, 1017 }, { 163, 0, 419, 673, 0, 929, 1031, 1223, 0, 1567 }, { 239, 0, 587, 953, 0, 1361, 1471, 1759, 0, 2267 } } },
          { { { 97, 0, 211, 353, 0, 491, 557, 659, 0, 853 }, { 151, 0, 383, 613, 0, 857, 953, 1151, 0, 1439 }, { 257, 0, 631, 1009, 0, 1409, 1553, 1867, 0, 2371 } },
          { { 109, 0, 269, 439, 0, 607, 673, 809, 0, 1031 }, { 167, 0, 409, 661, 0, 919, 1021, 1229, 0, 1559 }, { 241, 0, 593, 967, 0, 1327, 1481, 1777, 0, 2251 } } } };
    static constexpr int kIn[2][2][kPos] { { { 0, 0, 0, 409, 0, 0, 631, 757, 0, 0 }, { 0, 0, 0, 727, 0, 0, 1117, 1327, 0, 0 } },
          { { 0, 0, 0, 401, 0, 0, 617, 739, 0, 0 }, { 0, 0, 0, 761, 0, 0, 1181, 1409, 0, 0 } } };

    static float envelope (const GateVoice& v, int words)
    {
        const double x = (words - 1) / (v.seconds * 40960.0);        // medido: el Envelope Time de la maquina cuenta 1024 palabras cada 25 ms
        return (float) (v.form >= envExp1 ? std::pow (10.0, -3.0 * x) : std::max (0.0, 1.0 - x));
    }

    static void geometry (Geometry& g, const HallParams& p)
    {
        std::memset (&g, 0, sizeof g);
        auto r = [] (double v, int hi) { return std::clamp ((int) std::floor (v + 0.5), 1, hi); };
        for (int t = 0; t < numTaps; ++t) for (int s = 0; s < 2; ++s) g.tap[t][s] = r (p.tap[t][s].words * (double) p.timeScale, 2 * kMaxWords);
        const int size = position (p.algorithm, std::min (p.size, maxSize (p.algorithm))), spread = position (p.algorithm, std::min (p.spread, maxSpread (p.algorithm)));
        for (int s = 0; s < 2; ++s) for (int c = 0; c < 2; ++c) for (int k = 0; k < 3; ++k) g.ap[s][c][k] = between (kAp[s][c][k], spread);
        if (p.algorithm == algGate)
        {
            static constexpr int from[3][2] { { 0, 1 }, { 4, 5 }, { 2, 3 } };
            for (int i = 0; i < 3; ++i)
            {
                const auto& v = p.gate.voice[i]; const int end = std::clamp (v.words, 1, 16383);
                int d[kGateTaps] { 1 };
                for (int k = 0; k < 12; ++k) d[1 + k] = between (kOut[from[i][k & 1]][k >> 1], size);
                for (int k = 0; k < 5; ++k) d[13 + k] = between (kGateLate[i][k], size);
                std::sort (d, d + 18);
                int n = 0;                                            // suenan los que caben antes del final; el que cae muy cerca, no
                for (int k = 0; k < 18; ++k) if (d[k] < end - 256) g.gateTap[i][n++] = d[k];
                g.gateTap[i][n++] = end; g.gateCount[i] = n;
                for (int k = 0; k < n; ++k)
                    g.gateGain[i][k] = envelope (v, g.gateTap[i][v.reverse ? n - 1 - k : k]) * ((v.form & 1) && (k & 1) && k < n - 1 ? -1.0f : 1.0f);   // al reves: los mismos volumenes, en orden contrario
            }
            return;
        }
        const int lines = p.algorithm == algPlate ? 6 : 4;
        for (int i = 0; i < lines; ++i) { for (int k = 0; k < 6; ++k) g.out[i][k] = between (kOut[i][k], size); g.len[i] = between (kLen[i], size); }
        if (p.algorithm == algPlate) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) g.in[s][k] = between (kIn[s][k], spread);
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
        for (int s = 0; s < 2; ++s) { rev[s] += k * (target.reverbLevel[s] - rev[s]); centerLev[s] += k * (target.gate.center[s] - centerLev[s]); }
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
                else if (now.algorithm == algPlate) for (auto& e : ap) for (int s = 0; s < 2; ++s) for (auto& a : e[s][1 - s]) a.clear();
                if (target.algorithm == algGate) { for (auto& l : gline) l.clear(); for (auto& s : ap[0]) for (auto& c : s) for (auto& a : c) a.clear(); }
                if (now.algorithm == algGate) { for (auto& l : line) l.clear(); for (int i = 0; i < 6; ++i) lp[i] = back[i] = 0; }
                now.algorithm = target.algorithm; coefs();
            }
            pending = false;
        }
        constexpr float k = 0.04f;                       // unos 20 ms
        levels (k);
        auto go = [] (float& a, float b) { const float d = b - a; if (std::abs (d) < 1e-6f * (1 + std::abs (b))) { const bool c = a != b; a = b; return c; } a += 0.04f * d; return true; };
        bool c = go (now.time, target.time);
        c |= go (now.gate.release, target.gate.release); c |= go (now.presence, target.presence); c |= go (now.rotateHigh, target.rotateHigh);
        c |= go (now.rotateBassHz, target.rotateBassHz); c |= go (now.rotateBassDb, target.rotateBassDb);
        for (auto [n, t] : { std::pair<EqParams*, const EqParams*> { &now.eq, &target.eq }, { &now.preEq, &target.preEq } })
        {
            c |= go (n->bassHz, t->bassHz); c |= go (n->bassDb, t->bassDb); c |= go (n->midHz, t->midHz); c |= go (n->midDb, t->midDb);
            c |= go (n->midQ, t->midQ); c |= go (n->trebleHz, t->trebleHz); c |= go (n->trebleDb, t->trebleDb); n->on = t->on;
        }
        if (c) coefs();
    }

    // Coeficientes de la caja Spread. En el Gate los decide Release Form: medidos a 10, 50 y 100
    static void spreadGains (const HallParams& p, float* g)
    {
        static constexpr float at[3] { 10, 50, 100 }, v[3][3] { { 0.4366f, 0.4676f, 0.5141f }, { 0.56f, 0.627f, 0.678f }, { 0.5591f, 0.6703f, 0.7481f } };
        // En los demas tipos siguen a la duracion, en pasos del panel: medidos entre el 13 y el 31. Por debajo, la curva del Gate (un paso = 4); por encima, se mantienen
        static constexpr float steps[5] { 13, 18, 20, 24, 31 }, u[5][3] { { 0.5625f, 0.626f, 0.688f }, { 0.5625f, 0.6485f, 0.711f }, { 0.5625f, 0.6495f, 0.7195f }, { 0.5625f, 0.656f, 0.735f }, { 0.5615f, 0.6635f, 0.745f } };
        const bool gate = p.algorithm == algGate; const float n = p.time * (p.algorithm == algRoom ? 25.0f : 10.0f);
        if (! gate && n >= steps[0])
        {
            int i = 0; while (i < 3 && n > steps[i + 1]) ++i;
            const float m = std::min (1.0f, (n - steps[i]) / (steps[i + 1] - steps[i]));
            for (int k = 0; k < 3; ++k) g[k] = u[i][k] + m * (u[i + 1][k] - u[i][k]);
            return;
        }
        const float r = std::clamp (gate ? p.gate.release : 4 * n, 5.0f, 100.0f); const int i = r > 50 ? 1 : 0;
        const float m = std::log (r / at[i]) / std::log (at[i + 1] / at[i]);
        for (int k = 0; k < 3; ++k) g[k] = v[i][k] + m * (v[i + 1][k] - v[i][k]);
    }

    void coefs()
    {
        spreadGains (now, spreadTo);
        if (now.algorithm == algGate) { for (int s = 0; s < 2; ++s) { pre[s].set (now.preEq); post[s].set (now.eq); } return; }
        tapWeights (now.algorithm, now.time, weight);
        // Lo que se pierde por vuelta no depende de Size: con Size menor las vueltas son mas cortas y la cola dura menos (medido)
        static constexpr double LL[numAlgorithms][6] { { 7129, 7219, 7393, 7283, 0, 0 }, { 2851, 2887, 2953, 2909, 0, 0 }, { 7129, 7219, 7393, 7283, 7369, 7151 }, {} };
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

    static constexpr float kPlateIn[2] { 0.5625f, 0.65f }, kGateGain = 0.5f;
    Line pline[2], line[6], ap[2][2][2][3], in2[2][2], gline[3];
    Geometry g0 {}, g1 {};
    HallParams target, now;
    float lev[numTaps][2] {}, rev[2] { 1, 1 }, weight[6] {}, fb[6] {}, lp[6] {}, back[6] {}, pres[2] {}, fade = 1, lbGain = 1, high = 1, mute[2] { 1, 1 }, centerLev[2] {}, spreadG[3] {}, spreadTo[3] {};
    First shelf[6];
    Eq pre[2], post[2];
    bool pending = false;
    unsigned count = 0;
};
}
