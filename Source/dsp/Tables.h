#pragma once
// Tiempos medidos en grabaciones del hardware del usuario. Todo en palabras de 0,025 ms (40 kHz).
#include <algorithm>
#include <cmath>

namespace hole
{
// Gate: cada reverb corta
enum EnvelopeForm { envLinear1, envLinear2, envExp1, envExp2 };      // las 1, todos los ecos con la misma fase; las 2, alternando
struct GateVoice { int words = 4800, form = envLinear2; bool reverse = false; float seconds = 99.99f; };
static constexpr int kGateTaps = 19;      // 18 de la tabla y el final, que cae en el Gate Time

struct Tables
{
    static bool isPrime (int n) { if (n < 4) return n > 1; if (n % 2 == 0) return false; for (int k = 3; k * k <= n; k += 2) if (n % k == 0) return false; return true; }
    static int near (int m) { for (int d = 0; d < 60; ++d) { if (isPrime (m - d)) return m - d; if (isPrime (m + d)) return m + d; } return m; }

    // El hardware tiene una unica tabla de tiempos para Size y otra para Spread, con 21 posiciones, de 5 a 25. Room usa de la 5 a la 15, Hall y Plate
    // de la 15 a la 25, y Gate, todas. Aqui estan las medidas; un 0 es una sin medir. Las que faltan se calculan y se busca el primo mas cercano.
    // shift: 10 en Hall y Plate; 0 en Room y Gate
    static int position (float knob, int shift) { return (int) std::floor (knob * 10.0f + 0.5f) + shift; }
    static constexpr int kPos = 13, kAt[kPos] { 5, 6, 7, 8, 10, 15, 16, 18, 20, 21, 22, 24, 25 };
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
    static constexpr int kOut[6][6][kPos] { { { 127, 0, 211, 0, 313, 509, 547, 709, 787, 863, 947, 1103, 1201 }, { 307, 0, 509, 0, 739, 1201, 1297, 1667, 1847, 2039, 2221, 2591, 2819 }, { 443, 0, 751, 0, 1093, 1777, 1913, 2459, 2731, 3011, 3271, 3823, 4159 }, { 631, 0, 1069, 0, 1553, 2521, 2719, 3491, 3881, 4283, 4657, 5437, 5923 }, { 839, 0, 1423, 0, 2063, 3359, 3613, 4643, 5167, 5689, 6197, 7229, 7867 }, { 997, 0, 1693, 0, 2467, 4007, 0, 5557, 6163, 6793, 7393, 8627, 9397 } },
          { { 179, 0, 307, 0, 443, 719, 773, 997, 1109, 1223, 1327, 1549, 1693 }, { 373, 0, 631, 0, 911, 1483, 1597, 2053, 2281, 2521, 2741, 3191, 2955 }, { 509, 0, 863, 0, 1259, 2053, 2213, 2843, 3163, 3491, 3797, 4423, 4817 }, { 741, 0, 1249, 0, 1811, 2953, 3169, 4079, 4523, 4999, 5441, 6353, 6917 }, { 947, 0, 1601, 0, 2333, 3793, 0, 5237, 5827, 6427, 6991, 8161, 8887 }, { 1103, 0, 1861, 0, 2711, 4409, 0, 6101, 6779, 7477, 8123, 9479, 10331 } },
          { { 113, 0, 191, 0, 277, 449, 0, 631, 691, 0, 839, 971, 1061 }, { 263, 0, 449, 0, 653, 1063, 0, 1471, 1637, 0, 1951, 2287, 2503 }, { 521, 0, 877, 0, 1277, 2063, 0, 2857, 3169, 0, 3803, 4441, 4831 }, { 709, 0, 1213, 0, 1759, 2857, 0, 3947, 4391, 0, 5273, 6151, 6701 }, { 883, 0, 1493, 0, 2179, 3533, 0, 4889, 5437, 0, 6521, 7607, 8291 }, { 1087, 0, 1847, 0, 2677, 4349, 0, 6029, 6691, 0, 8039, 9371, 10211 } },
          { { 197, 0, 337, 0, 487, 787, 0, 1093, 1213, 1327, 1459, 1699, 1847 }, { 409, 0, 691, 0, 1009, 1637, 0, 2273, 2521, 2777, 3023, 3533, 3851 }, { 661, 0, 1117, 0, 1627, 2647, 0, 3659, 4075, 4493, 4889, 5701, 6211 }, { 829, 0, 1409, 0, 2053, 3331, 0, 4621, 5119, 5653, 6151, 7177, 7817 }, { 1033, 0, 1753, 0, 2549, 4139, 0, 5737, 6367, 7019, 7639, 8923, 9719 }, { 1193, 0, 2017, 0, 2939, 4783, 0, 6607, 7349, 0, 8819, 10289, 11197 } },
          { { 127, 0, 0, 0, 281, 0, 479, 619, 701, 0, 829, 977, 1051 }, { 269, 0, 0, 0, 659, 0, 1129, 1481, 1627, 0, 1973, 2293, 2477 }, { 503, 0, 0, 0, 1249, 0, 2203, 2851, 3181, 0, 3821, 4447, 4861 }, { 719, 0, 0, 0, 1753, 0, 3067, 3967, 4397, 0, 5261, 6143, 6691 }, { 887, 0, 0, 0, 2161, 0, 0, 4903, 5431, 0, 6529, 7621, 8293 }, { 1091, 0, 0, 0, 2683, 0, 0, 6011, 6701, 0, 8017, 9377, 10193 } },
          { { 131, 0, 0, 0, 317, 0, 557, 701, 773, 0, 941, 1097, 1193 }, { 293, 0, 0, 0, 743, 0, 1291, 1663, 1861, 0, 2213, 2593, 2833 }, { 449, 0, 0, 0, 1091, 0, 1907, 2447, 2729, 0, 3299, 3833, 4177 }, { 619, 0, 0, 0, 1559, 0, 2713, 3499, 3889, 0, 4663, 5431, 5903 }, { 829, 0, 0, 0, 2069, 0, 3607, 4649, 5153, 0, 6173, 7219, 7873 }, { 1009, 0, 0, 0, 2459, 0, 0, 5528, 6151, 0, 7411, 8629, 9403 } } };
    // Ecos 14 a 18 del Gate: izquierda, derecha, centro
    static constexpr int kGateLate[3][5][kPos] { { { 1290, 0, 0, 0, 3164, 0, 0, 7130, 0, 0, 0, 0, 12068 }, { 1350, 0, 0, 0, 3330, 0, 0, 7488, 0, 0, 0, 0, 12696 }, { 1470, 0, 0, 0, 3590, 0, 0, 8088, 0, 0, 0, 0, 13686 }, { 1544, 0, 0, 0, 3798, 0, 0, 8544, 0, 0, 0, 0, 13958 }, { 1606, 0, 0, 0, 3944, 0, 0, 8880, 0, 0, 0, 0, 15026 } },
          { { 1280, 0, 0, 0, 3138, 0, 0, 7016, 0, 0, 0, 0, 11934 }, { 1324, 0, 0, 0, 3256, 0, 0, 7354, 0, 0, 0, 0, 12454 }, { 1422, 0, 0, 0, 3516, 0, 0, 7878, 0, 0, 0, 0, 13360 }, { 1486, 0, 0, 0, 3682, 0, 0, 8316, 0, 0, 0, 0, 13838 }, { 1642, 0, 0, 0, 4030, 0, 0, 9100, 0, 0, 0, 0, 15438 } },
          { { 1314, 0, 0, 0, 3230, 0, 0, 7268, 0, 0, 0, 0, 12318 }, { 1378, 0, 0, 0, 3396, 0, 0, 7640, 0, 0, 0, 0, 12934 }, { 1464, 0, 0, 0, 3606, 0, 0, 8108, 0, 0, 0, 0, 13760 }, { 1590, 0, 0, 0, 3918, 0, 0, 8820, 0, 0, 0, 0, 14938 }, { 1722, 0, 0, 0, 4230, 0, 0, 9494, 0, 0, 0, 0, 16088 } } };
    // Largo de las lineas. La posicion 5, y LC y RC en la 15, la 18 y la 25, calculadas
    static constexpr int kLen[6][kPos] { { 1153, 0, 1951, 0, 2851, 4637, 0, 6421, 7129, 7853, 8563, 9973, 10867 }, { 1171, 0, 1987, 0, 2887, 4691, 0, 6491, 7219, 7951, 8663, 10103, 11003 }, { 1193, 0, 2029, 0, 2953, 4799, 0, 6637, 7393, 0, 8861, 10337, 11257 }, { 1181, 0, 1999, 0, 2909, 4723, 0, 6547, 7283, 8017, 8719, 10177, 11087 }, { 0, 0, 0, 0, 0, 4789, 0, 6637, 7369, 0, 8849, 10333, 11239 }, { 0, 0, 0, 0, 0, 4649, 0, 6427, 7151, 0, 8543, 10007, 10903 } };
    // Difusores de Spread: lado, cadena, orden. Los dos de entrada del Plate, medidos en la 15, la 20, la 21 y la 22
    static constexpr int kAp[2][2][3][kPos] { { { { 89, 127, 0, 179, 223, 359, 0, 499, 547, 607, 661, 0, 839 }, { 157, 211, 0, 307, 379, 617, 0, 853, 947, 1049, 1129, 0, 1447 }, { 251, 347, 0, 509, 619, 1013, 0, 1399, 1559, 1721, 1871, 0, 2377 } },
          { { 113, 0, 0, 0, 271, 433, 0, 601, 677, 0, 797, 0, 1017 }, { 163, 0, 0, 0, 419, 673, 0, 929, 1031, 0, 1223, 0, 1567 }, { 239, 0, 0, 0, 587, 953, 0, 1361, 1471, 0, 1759, 0, 2267 } } },
          { { { 97, 0, 0, 0, 211, 353, 0, 491, 557, 0, 659, 0, 853 }, { 151, 0, 0, 0, 383, 613, 0, 857, 953, 0, 1151, 0, 1439 }, { 257, 0, 0, 0, 631, 1009, 0, 1409, 1553, 0, 1867, 0, 2371 } },
          { { 109, 149, 0, 223, 269, 439, 0, 607, 673, 743, 809, 0, 1031 }, { 167, 227, 0, 331, 409, 661, 0, 919, 1021, 1129, 1229, 0, 1559 }, { 241, 331, 0, 479, 593, 967, 0, 1327, 1481, 1627, 1777, 0, 2251 } } } };
    static constexpr int kIn[2][2][kPos] { { { 0, 0, 0, 0, 0, 409, 0, 0, 631, 691, 757, 0, 0 }, { 0, 0, 0, 0, 0, 727, 0, 0, 1117, 1231, 1327, 0, 0 } },
          { { 0, 0, 0, 0, 0, 401, 0, 0, 617, 683, 739, 0, 0 }, { 0, 0, 0, 0, 0, 761, 0, 0, 1181, 1297, 1409, 0, 0 } } };

    static float envelope (const GateVoice& v, int words)
    {
        const double x = (words - 1) / (v.seconds * 40960.0);        // medido: el Envelope Time del hardware cuenta 1024 palabras cada 25 ms
        return (float) (v.form >= envExp1 ? std::pow (10.0, -3.0 * x) : std::max (0.0, 1.0 - x));
    }

    // Ecos de una reverb corta. which: 0 izquierda, 1 derecha, 2 centro. La version mono del hardware solo usa los 14 primeros
    static int gateList (const GateVoice& v, int which, int size, bool mono, int* tap, float* gain)
    {
        static constexpr int from[3][2] { { 0, 1 }, { 4, 5 }, { 2, 3 } };
        const int end = std::clamp (v.words, 1, 20480), total = mono ? 14 : 18;
        int d[18] { mono ? 0 : 1 };                           // medido: en la version mono el primero sale una palabra antes
        for (int k = 0; k < 12; ++k) d[1 + k] = between (kOut[from[which][k & 1]][k >> 1], size);
        for (int k = 0; k < 5; ++k) d[13 + k] = between (kGateLate[which][k], size);
        std::sort (d, d + 18);
        int n = 0;                                            // suenan los que caben antes del final; el que cae muy cerca, no
        for (int k = 0; k < total; ++k) if (d[k] < end - 256) tap[n++] = d[k];
        tap[n++] = end;
        for (int k = 0; k < n; ++k)
            gain[k] = envelope (v, tap[v.reverse ? n - 1 - k : k]) * ((v.form & 1) && (k & 1) && k < n - 1 ? -1.0f : 1.0f);   // al reves: los mismos volumenes, en orden contrario
        return n;
    }

    // Coeficientes de la caja Spread. En el Gate los decide Release Form: medidos a 10, 50 y 100
    static void gateSpread (float release, float* g)
    {
        static constexpr float at[3] { 10, 50, 100 }, v[3][3] { { 0.4366f, 0.4676f, 0.5141f }, { 0.56f, 0.627f, 0.678f }, { 0.5591f, 0.6703f, 0.7481f } };
        const float r = std::clamp (release, 5.0f, 100.0f); const int i = r > 50 ? 1 : 0;
        const float m = std::log (r / at[i]) / std::log (at[i + 1] / at[i]);
        for (int k = 0; k < 3; ++k) g[k] = v[i][k] + m * (v[i + 1][k] - v[i][k]);
    }
    // En los demas tipos siguen a la duracion, en pasos del panel (n): medidos entre el 12 y el 31. Por debajo, la curva del Gate (un paso = 4); por encima, se mantienen
    static void timeSpread (float n, float* g)
    {
        static constexpr float steps[6] { 12, 13, 18, 20, 24, 31 }, u[6][3] { { 0.5625f, 0.625f, 0.6805f }, { 0.5625f, 0.626f, 0.688f }, { 0.5625f, 0.6485f, 0.711f }, { 0.5625f, 0.6495f, 0.7195f }, { 0.5625f, 0.656f, 0.735f }, { 0.5615f, 0.6635f, 0.745f } };
        if (n < steps[0]) { gateSpread (4 * n, g); return; }
        int i = 0; while (i < 4 && n > steps[i + 1]) ++i;
        const float m = std::min (1.0f, (n - steps[i]) / (steps[i + 1] - steps[i]));
        for (int k = 0; k < 3; ++k) g[k] = u[i][k] + m * (u[i + 1][k] - u[i][k]);
    }

    // Pesos de las seis salidas de cada linea. Siguen a lo que vuelve en cada vuelta (g), igual en todos los tipos.
    // Medidos en siete presets, entre g = 0,35 y 0,67; fuera se mantienen.
    static void tapWeights (double meanLength, float seconds, float* w)
    {
        static constexpr float at[6] { 0.354f, 0.383f, 0.500f, 0.536f, 0.595f, 0.668f };
        static constexpr float v[6][6] { { 0.2560f, 0.2415f, 0.2404f, 0.2343f, 0.1726f, 0.2026f }, { 0.261f, 0.2525f, 0.2455f, 0.2455f, 0.187f, 0.2165f }, { 0.3300f, 0.3085f, 0.2996f, 0.2927f, 0.2435f, 0.2363f },
                                         { 0.3510f, 0.3205f, 0.3127f, 0.2899f, 0.2443f, 0.2290f }, { 0.3870f, 0.3406f, 0.3266f, 0.2883f, 0.2574f, 0.2279f }, { 0.4265f, 0.3800f, 0.3500f, 0.3124f, 0.2810f, 0.2440f } };
        const float g = std::clamp ((float) std::pow (10.0, -3.0 * meanLength / (40000.0 * seconds)), at[0], at[5]);
        int i = 0; while (i < 4 && g > at[i + 1]) ++i;
        const float m = (g - at[i]) / (at[i + 1] - at[i]);
        for (int k = 0; k < 6; ++k) w[k] = (v[i][k] + m * (v[i + 1][k] - v[i][k])) * (k & 1 ? -1.0f : 1.0f);
    }
};
}
