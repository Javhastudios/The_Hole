// Pruebas del motor sin JUCE
#include "SysEx.h"
#include "dsp/FactoryHalls.h"
#include "dsp/Reverb.h"
#include <cstdio>
#if defined (__SSE__)
 #include <xmmintrin.h>
#endif
using namespace hole;
static int bad = 0;
static void check (bool ok, const char* t, double v = 0) { std::printf ("%s  %s (%.4f)\n", ok ? "bien" : "MAL ", t, v); if (! ok) ++bad; }
using V = std::vector<float>;

static void ir (Reverb& r, double fs, bool right, double sec, V& l, V& d, int block = 512)
{
    const int n = (int) (fs * sec); V a ((size_t) n), b ((size_t) n); (right ? b : a)[0] = 1; l.assign ((size_t) n, 0); d = l; r.reset();
    for (int i = 0; i < n; i += block) r.process (&a[(size_t) i], &b[(size_t) i], &l[(size_t) i], &d[(size_t) i], std::min (block, n - i));
}
static double energy (const V& v, double fs, double a, double b) { double s = 0; for (size_t i = (size_t) (a * fs); i < std::min (v.size(), (size_t) (b * fs)); ++i) s += (double) v[i] * v[i]; return s; }

int main()
{
   #if defined (__SSE__)
    _mm_setcsr (_mm_getcsr() | 0x8040);      // como en el plugin: los numeros infimos se toman por cero
   #endif
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Reverb r; r.prepare (fs); auto p = factoryHalls()[0].p; p.eq[0].on = p.eq[1].on = false; r.hall.setNow (p);
        V l, d; ir (r, fs, false, 1.0, l, d);
        // Early Ref. 2 de Brilliant Hall: 2583 palabras + 2,807 ms
        const double t = (2583 / 40.0 + 2.807) / 1000; size_t pk = (size_t) ((t - 0.0012) * fs);
        for (size_t i = pk; i < (size_t) ((t + 0.0012) * fs); ++i) if (std::abs (l[i]) > std::abs (l[pk])) pk = i;
        check (std::abs (pk / fs - t) * fs < 1.0, "eco fuerte en su sitio", (pk / fs) * 1000);
        check (energy (d, fs, 0, 0.28) < 1e-6 * energy (l, fs, 0, 0.28), "nada cruza de lado antes de 280 ms", energy (d, fs, 0, 0.28));
        check (energy (d, fs, 0.28, 1) > 1e-3 * energy (l, fs, 0.28, 1), "despues si cruza", energy (d, fs, 0.28, 1));
        V l2, d2; ir (r, fs, false, 1.0, l2, d2, 37); double e = 0; for (size_t i = 0; i < l.size(); ++i) e = std::max (e, (double) std::abs (l[i] - l2[i]));
        check (e < 1e-7, "igual con cualquier tamano de bloque", e);
    }
    // por debajo de 1 s manda la propia Spread, que se apaga en unos 0,8 s
    for (float T : { 1.0f, 3.0f, 10.0f })
    {
        Reverb r; r.prepare (48000); auto p = factoryHalls()[1].p; p.time = T; p.rotateBassDb = 0; p.rotateHigh = 1; p.presence = 1; r.hall.setNow (p);
        V l, d; const double a = 0.35, b = a + std::min (4.0, 0.4 * T + 0.3); ir (r, 48000, false, b + 0.5, l, d);
        const double m = -60 * (b - a) / (10 * std::log10 (energy (l, 48000, b, b + 0.4) / energy (l, 48000, a, a + 0.4)));
        check (std::abs (m / T - 1) < 0.15, "duracion como el mando", m);
    }
    for (auto [size, want] : { std::pair<float, double> { 0.5f, 1.54 }, { 1.5f, 3.60 } })
    {   // en el hardware, Size cambia tambien lo que dura: medido en Standard Large Hall, 2,4 s
        Reverb r; r.prepare (48000); auto p = factoryHalls()[1].p; p.size = size; p.rotateBassDb = 0; p.rotateHigh = 1; p.presence = 1; r.hall.setNow (p);
        V l, d; ir (r, 48000, false, 3.2, l, d); const double m = -60 * 1.6 / (10 * std::log10 (energy (l, 48000, 2.2, 3.1) / energy (l, 48000, 0.6, 1.5)));
        check (std::abs (m / want - 1) < 0.08, "duracion segun Size", m);
    }
    {   // Room: primer eco de la cola en su sitio (linea LA, 313 palabras) y cruce real de Cross Early Ref.
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algRoom; p.time = 0.8f; p.rotateHigh = 1; for (int s = 0; s < 2; ++s) { p.tap[pre1][s] = { 400, 1 }; p.tap[crossEr][s] = { 200 + 200 * s, 1 }; }
        r.hall.setNow (p); V l, d; ir (r, 48000, false, 1, l, d);
        auto first = [] (const V& v) { float m = 0; for (float x : v) m = std::max (m, std::abs (x)); for (size_t i = 0; i < v.size(); ++i) if (std::abs (v[i]) > 0.35f * m) return (double) i / 48; return -1.0; };
        check (std::abs (first (l) - (713 / 40.0 + 2.807)) < 0.06, "Room: cola en su sitio", first (l)); check (std::abs (first (d) - (400 / 40.0 + 2.807)) < 0.06, "Room: el cruce directo sale por el otro lado", first (d));
    }
    {   // Plate: primer eco (linea LC, 701 palabras), 2nd Predelay sin el Spread de entrada, Early Ref. 3 y Cross Early Ref. por su lado
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algPlate; p.time = 2; p.rotateHigh = 1; p.tap[pre2nd][0] = { 400, 1 };
        auto near = [] (const V& v, double ms) { float m = 0; for (int i = (int) (ms * 48) - 2; i < (int) (ms * 48) + 4; ++i) m = std::max (m, std::abs (v[(size_t) i])); return (double) m; };
        r.hall.setNow (p); V l, d; ir (r, 48000, false, 1, l, d); const double a = near (l, 1101 / 40.0 + 2.807);
        check (a > 0.02 && near (l, 1000 / 40.0 + 2.807) < 0.01 * a, "Plate: cola en su sitio", a);
        check (energy (d, 48000, 0, 0.18) < 1e-9 && energy (d, 48000, 0.2, 1) > 1e-4, "Plate: cruza mas tarde", energy (d, 48000, 0.2, 1));
        p = HallParams(); p.algorithm = algPlate; p.tap[er3][0] = { 1880, 0.5f }; p.tap[crossEr][0] = { 520, 0.5f }; r.hall.setNow (p); ir (r, 48000, false, 1, l, d);
        check (near (l, 1880 / 40.0 + 2.807) > 0.3 && near (l, 520 / 40.0 + 2.807) > 0.3 && energy (d, 48000, 0, 1) < 1e-9, "Plate: ecos sueltos por su lado", near (l, 520 / 40.0 + 2.807));
    }
    for (float T : { 2.0f, 5.0f })
    {
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algPlate; p.time = T; p.rotateHigh = 1; for (int s = 0; s < 2; ++s) p.tap[pre1][s] = { 1, 1 }; r.hall.setNow (p);
        V l, d; const double a = 0.45, b = a + 0.5 * T; ir (r, 48000, false, b + 0.6, l, d);
        const double m = -60 * (b - a) / (10 * std::log10 (energy (l, 48000, b, b + 0.5) / energy (l, 48000, a, a + 0.5)));
        check (std::abs (m / T - 1) < 0.15, "Plate: duracion como el mando", m);
    }
    {   // Gate: lista fija de ecos, corte en el Gate Time, centro por los dos lados y Early Ref. directa
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algGate; p.gate.release = 10; p.gate.center[0] = p.gate.center[1] = 0;
        for (int s = 0; s < 2; ++s) p.tap[pre1][s] = { 400, 1 };
        for (auto& v : p.gate.voice) v.words = 4800;
        auto near = [] (const V& v, double ms) { float m = 0; for (int i = (int) (ms * 48) - 2; i < (int) (ms * 48) + 4; ++i) m = std::max (m, std::abs (v[(size_t) i])); return (double) m; };
        r.hall.setNow (p); V l, d; ir (r, 48000, false, 1, l, d);
        check (near (l, 401 / 40.0 + 2.807) > 0.03 && energy (l, 48000, 0, 401 / 40000.0 + 0.0025) < 1e-4 * energy (l, 48000, 0, 1), "Gate: empieza en su sitio", near (l, 401 / 40.0 + 2.807));
        check (energy (l, 48000, 0.25, 1) < 1e-4 * energy (l, 48000, 0, 0.2) && energy (l, 48000, 0.11, 0.14) > 0.05 * energy (l, 48000, 0, 0.2), "Gate: se mantiene y corta", energy (l, 48000, 0.2, 1));
        check (energy (d, 48000, 0, 1) < 1e-12, "Gate: sin centro no cruza", energy (d, 48000, 0, 1));
        p.gate.center[0] = p.gate.center[1] = 1; p.tap[crossPre][0] = { 100, 1 }; r.hall.setNow (p); ir (r, 48000, false, 1, l, d);
        check (energy (d, 48000, 0, 1) > 1e-3, "Gate: el centro sale por el otro lado", energy (d, 48000, 0, 1));
        for (auto& v : p.gate.voice) { v.form = envExp2; v.seconds = 0.12f; v.reverse = true; } r.hall.setNow (p); ir (r, 48000, false, 1, l, d);
        check (energy (l, 48000, 0.08, 0.14) > 20 * energy (l, 48000, 0, 0.07), "Gate: al reves, crece", energy (l, 48000, 0.08, 0.14) / energy (l, 48000, 0, 0.07));
        HallParams a; a.algorithm = algGate; a.size = 1; a.gate.voice[0].words = 4800; const auto e = Hall::gateEchoes (a, 0);
        check (e.size() == 19 && e[1].words == 313 && e[17].words == 3944 && e[18].words == 4800 && e[1].gain < 0 && e[18].gain > 0, "Gate: los ecos de la tabla", (double) e.size());
    }
    for (int alg : { (int) algHall, (int) algRoom, (int) algPlate, (int) algGate })
    {   // mutes: Reflexiones + Cola = todo; los dos a la vez, silencio
        HallParams p; p.algorithm = alg; p.time = 1; p.gate.center[0] = p.gate.center[1] = 0.5f;
        for (int s = 0; s < 2; ++s) { p.tap[pre1][s] = { 900, 0.8f }; p.tap[er1][s] = { 300, 0.5f }; p.tap[crossPre][s] = { 500, 0.3f }; if (alg != algGate) p.tap[er2nd][s] = { 350, 0.6f }; }
        V x[4], y[4]; for (int k = 0; k < 4; ++k) { Reverb r; r.prepare (48000); p.muteEarly = (k & 1) != 0; p.muteTail = (k & 2) != 0; r.hall.setNow (p); ir (r, 48000, false, 1, x[k], y[k]); }
        double e = 0; for (size_t i = 0; i < x[0].size(); ++i) e = std::max (e, (double) std::abs (x[0][i] - x[1][i] - x[2][i]));
        check (e < 1e-6 && energy (x[3], 48000, 0, 1) == 0 && energy (x[1], 48000, 0, 1) > 1e-4 && energy (x[2], 48000, 0, 1) > 1e-4, "mutes: cada uno calla solo lo suyo", e);
    }
    {   // pulsar los mutes con un tono: sin chasquidos, y la cola vuelve donde iba
        Reverb r; r.prepare (48000); auto p = factoryHalls()[0].p; r.hall.setNow (p); V a (48), l (48), d (48); double ph = 0, worst = 0, base = 0; float z = 0, z2 = 0;
        for (int k = 0; k < 4000; ++k)
        {
            for (auto& v : a) { v = (float) (0.3 * std::sin (ph)); ph += 2 * 3.14159265 * 200 / 48000; }
            if (k > 2000 && k % 100 == 0) { p.muteEarly = k % 200 == 0; p.muteTail = k % 300 == 0; r.hall.set (p); }
            r.process (a.data(), a.data(), l.data(), d.data(), 48);
            for (float v : l) { const double c = std::abs (v - 2 * z + z2); (k > 2000 ? worst : base) = std::max (k > 2000 ? worst : base, c); z2 = z; z = v; }
        }
        check (worst < base * 6, "sin chasquidos al pulsar los mutes", worst / base);
    }
    auto at = [] (const V& v, double words) { float m = 0; const int c = (int) ((words / 40 + 2.807) * 48); for (int i = c - 2; i < c + 4; ++i) m = std::max (m, std::abs (v[(size_t) i])); return (double) m; };
    {   // Early Reflection: cada eco en su sitio, por su lado, y el paso de CH1 a CH2
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algEarly; p.tap[pre1][0] = p.tap[pre1][1] = { 800, 1 }; p.early[0][0] = { 1, 1 }; p.early[5][0] = { 1200, 0.5f }; p.early[0][1] = { 400, 1 };
        r.hall.setNow (p); V l, d; ir (r, 48000, false, 1, l, d);
        check (at (l, 801) > 0.6 && std::abs (at (l, 2000) / at (l, 801) - 0.5) < 0.05 && energy (d, 48000, 0, 1) < 1e-12, "Early: ecos en su sitio", at (l, 2000));
        p.earlySend = 1; r.hall.setNow (p); ir (r, 48000, false, 1, l, d); check (at (d, 1200) > 0.6, "Early: CH1 a CH2", at (d, 1200));
    }
    {   // Dobles: cada entrada a lo suyo, y la 1 hacia la 2
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algDual; auto& a = p.dual.slot[0]; auto& b = p.dual.slot[1];
        a.type = monoDelay1; a.v[sT1L] = 4000; a.v[sL1L] = 1; a.v[sL1R] = 0; a.v[sL2L] = a.v[sL2R] = 0; a.v[sFbT] = 8000; a.v[sFbL] = 0.5f;
        b.type = monoDelay2; b.v[sPre1T] = 2000; b.v[sFtL] = 6000; b.v[sFlL] = 0.5f; r.hall.setNow (p); V l, d; ir (r, 48000, false, 1.5, l, d);
        check (at (l, 4000) > 0.6 && std::abs (at (l, 12000) / at (l, 4000) - 0.5) < 0.05 && energy (d, 48000, 0, 1.5) < 1e-12, "Delay 1: repite y se apaga", at (l, 12000));
        ir (r, 48000, true, 1.5, l, d); check (at (l, 2000) > 0.6 && std::abs (at (l, 8000) / at (l, 2000) - 0.5) < 0.05, "Delay 2: lo alimenta la entrada derecha", at (l, 8000));
        p.dual.send[0] = 1; p.dual.out1[0] = 0; r.hall.setNow (p); ir (r, 48000, false, 1.5, l, d); check (at (l, 4000) < 0.02 && at (l, 6000) > 0.6, "Dobles: la 1 alimenta a la 2", at (l, 6000));
        p.pan[0] = 1; r.hall.setNow (p); ir (r, 48000, false, 1.5, l, d); check (at (l, 2000) > 0.6, "cruce de la entrada", at (l, 2000));
        a = SlotParams(); a.type = monoGate; a.v[sGateL] = a.v[sGateR] = 4000; a.v[sRelease] = 10; b = SlotParams(); b.type = monoPlate; b.v[sTime] = 1; b.v[sHigh] = 1; p.pan[0] = 0; p.dual.send[0] = 0; p.dual.out1[0] = 1;
        r.hall.setNow (p); ir (r, 48000, false, 1.5, l, d); check (energy (l, 48000, 0, 0.11) > 1e-2 && energy (l, 48000, 0.3, 1) < 1e-4 * energy (l, 48000, 0, 0.11), "Gate mono: corta", energy (l, 48000, 0, 0.11));
        ir (r, 48000, true, 1.5, l, d); const double m = -60 * 0.5 / (10 * std::log10 (energy (l, 48000, 0.8, 1.2) / energy (l, 48000, 0.3, 0.7))); check (m > 0.8 && m < 1.4, "Plate mono: duracion", m);
        p.muteEarly = p.muteTail = true; r.hall.setNow (p); ir (r, 48000, true, 1, l, d); check (energy (l, 48000, 0, 1) == 0, "Dobles: los dos mutes callan todo");
    }
    {   // Delay con todo al maximo: no crece. Y cambiar de tipo con sonido: sin chasquidos grandes ni NaN
        Reverb r; r.prepare (48000); HallParams p; p.algorithm = algDual; for (auto& q : p.dual.slot) { q.type = monoDelay1; q.v[sFbT] = 300; q.v[sFbL] = 1; q.v[sPeqG] = q.v[sRbG] = q.v[sRtG] = 6; } p.dual.send[0] = 1; p.dual.slot[1].type = monoDelay2; p.dual.slot[1].v[sPfb] = -1; p.dual.slot[1].v[sFlL] = 1; p.dual.slot[1].v[sXbGL] = 6;
        r.hall.setNow (p); V a (480), l (480), d (480); unsigned s = 3; double first = 0, last = 0;
        for (int k = 0; k < 6000; ++k)
        {
            for (auto& v : a) { s = s * 1664525u + 1013904223u; v = k < 20 ? (float) ((int) s / 2147483648.0 * 0.1) : 0; }
            r.process (a.data(), a.data(), l.data(), d.data(), 480); double m = 0; for (float v : l) { if (! std::isfinite (v)) m = 1e9; m = std::max (m, (double) std::abs (v)); }
            if (k > 1000 && k < 2000) first = std::max (first, m);
            if (k > 5000) last = std::max (last, m);
        }
        check (last <= first * 1.05 + 1e-9 && last < 100, "Delay al maximo: no crece", last / (first + 1e-12));
        double worst = 0, base = 0, ph = 0; float z = 0, z2 = 0; HallParams q = factoryHalls()[1].p; q.dual = DualParams(); r.hall.setNow (q); r.reset();
        for (int k = 0; k < 5000; ++k)
        {
            for (auto& v : a) { v = (float) (0.3 * std::sin (ph)); ph += 2 * 3.14159265 * 200 / 48000; }
            if (k > 500 && k % 50 == 0) { q.algorithm = (k / 50) % numAlgorithms; q.dual.slot[0].type = (k / 100) % numMonoTypes; q.dual.slot[1].type = (k / 150) % numMonoTypes; q.early[0][0] = { 900, 0.5f }; q.tap[pre1][0] = { 500, 0.8f }; r.hall.set (q); }
            r.process (a.data(), a.data(), l.data(), d.data(), 480);
            for (float v : l) { const double c = std::isfinite (v) ? std::abs (v - 2 * z + z2) : 1e9; (k > 500 ? worst : base) = std::max (k > 500 ? worst : base, c); z2 = z; z = v; }
        }
        check (worst < 0.05, "cambiar de tipo sonando: sin golpes", worst);
    }
    for (int alg : { (int) algHall, (int) algPlate, (int) algGate })
    {   // extremos: nunca se descontrola ni da NaN
        Reverb r; r.prepare (48000); auto p = factoryHalls()[1].p; p.algorithm = alg; p.time = 99; p.rotateBassDb = 6; p.size = 1.5f; p.spread = 1.5f;
        for (int t = 0; t < numTaps; ++t) for (int s = 0; s < 2; ++s) p.tap[t][s] = { 32767, 1 };
        r.hall.setNow (p); V a (480), l (480), d (480); unsigned s = 1; double first = 0, last = 0;
        for (int k = 0; k < 12000; ++k)
        {
            for (auto& v : a) { s = s * 1664525u + 1013904223u; v = k < 100 ? (float) ((int) s / 2147483648.0 * 0.1) : 0; }
            if (k % 40 == 0 && k < 2000) { p.algorithm = k % 200 == 0 ? (int) algRoom : k % 120 == 0 ? (int) algPlate : k % 280 == 40 ? (int) algGate : alg; p.gate.voice[1].words = 1 + k * 8; p.gate.release = k % 80 ? 5.f : 100.f; p.size = k % 80 ? 0.5f : 2.5f; p.spread = k % 120 ? 2.5f : 0.5f; p.tap[pre1][0].words = 1 + k * 10; p.rotateBassDb = k % 160 ? 6.f : -12.f; r.hall.set (p); }
            r.process (a.data(), a.data(), l.data(), d.data(), 480); double m = 0; for (float v : l) { if (! std::isfinite (v)) m = 1e9; m = std::max (m, (double) std::abs (v)); }
            if (k > 3000 && k < 3600) first = std::max (first, m);
            if (k > 11400) last = std::max (last, m);
        }
        check (last <= first * 1.01 && last < 20, "extremos estables durante 2 minutos", last / first);
    }
    {   // cambiar ajustes con un tono: sin chasquidos
        Reverb r; r.prepare (48000); auto p = factoryHalls()[1].p; r.hall.setNow (p); V a (48), l (48), d (48); double ph = 0, worst = 0, base = 0; float z = 0, z2 = 0;
        for (int k = 0; k < 6000; ++k)
        {
            for (auto& v : a) { v = (float) (0.3 * std::sin (ph)); ph += 2 * 3.14159265 * 200 / 48000; }
            if (k > 3000 && k % 100 == 0) { p.tap[pre1][0].words = 999 + (k % 700) * 5; p.size = 0.8f + 0.1f * (k / 100 % 5); p.time = 1 + (k / 100 % 4); r.hall.set (p); }
            r.process (a.data(), a.data(), l.data(), d.data(), 48);
            for (float v : l) { const double c = std::abs (v - 2 * z + z2); (k > 3000 ? worst : base) = std::max (k > 3000 ? worst : base, c); z2 = z; z = v; }
        }
        check (worst < base * 6, "sin chasquidos al mover tiempos y Size", worst / base);
    }
    {   // SysEx: volcado suelto de Brilliant Hall montado con los datos del manual de servicio
        std::vector<uint8_t> d { 0, 1, 0, 1 }; auto W = [&] (int v) { d.push_back ((uint8_t) (v >> 8)); d.push_back ((uint8_t) v); }; auto W2 = [&] (int v) { W (v); W (v); };
        for (int i = 0; i < 12; ++i) d.push_back (125);
        for (int k = 0; k < 2; ++k) { W2 (1024); W2 (0); W2 (0); W2 (1024); }
        for (int v : { 1, 0, 34, 34, 147, 147, 52, 52, 143, 143, 40, 40, 120, 120, 2, 2 }) d.push_back ((uint8_t) v);
        W2 (0); W2 (1024); W (20); for (int v : { 2994, 512, 1, 0, 1, 0, 1847, 256, 2583, 512, 1349, 768, 1, 0 }) W2 (v);
        W (256); W (160); for (int v : { 36, 126, 20, 20 }) d.push_back ((uint8_t) v); W (0);
        std::string n = "    Brilliant hall"; n.resize (46, ' '); for (char c : n) d.push_back ((uint8_t) c); d.push_back (0); d.push_back (0);
        std::vector<uint8_t> x { 0xF0, 0x4C, 0, 0x12, 0x1E, 0 }; uint32_t acc = 0; int bits = 0;
        for (auto c : d) { acc = (acc << 8) | c; bits += 8; while (bits >= 7) { bits -= 7; x.push_back ((acc >> bits) & 127); } acc &= (1u << bits) - 1; }
        if (bits) x.push_back ((acc << (7 - bits)) & 127);
        x.push_back (0xF7);
        const auto r = sysex::read (x.data(), x.size()); const auto f = factoryHalls()[0].p;
        check (r.size() == 1 && r[0].ready && r[0].name == "Brilliant hall", "SysEx: nombre y tipo", (double) r.size());
        if (! r.empty()) { const auto& q = r[0].p; bool ok = q.time == f.time && std::abs (q.rotateHigh - f.rotateHigh) < 1e-4 && std::abs (q.rotateBassDb - 0.6f) < 1e-4 && q.size == 1 && q.spread == 1 && q.eq[0].on && std::abs (q.eq[0].bassDb - 2.7f) < 1e-4 && std::abs (q.eq[1].trebleDb - 2.3f) < 1e-4;
            for (int t : { pre1, er1, er2, er2nd }) ok = ok && q.tap[t][0].words == f.tap[t][0].words && q.tap[t][1].level == f.tap[t][1].level;
            check (ok, "SysEx: valores del manual", q.tap[pre1][0].words); }
        std::vector<uint8_t> junk (5000); unsigned s = 7; for (int k = 0; k < 400; ++k) { for (auto& c : junk) { s = s * 1664525u + 1013904223u; c = (uint8_t) (s >> 24 & 127); } junk[0] = 0xF0; junk[1] = 0x4C; junk[3] = 0x12; junk[4] = k & 1 ? 0x19 : 0x1D; sysex::read (junk.data(), junk.size() - (size_t) k); }
        check (true, "SysEx: archivos rotos no lo tumban");
    }
    {   // Efectos solos, a 40 kHz
        auto tone = [] (Fx& f, double hz, double level, int n, double* out, bool onlyLeft = false) { double e[2] { 0, 0 }; for (int i = 0; i < n; ++i) { if (i % 32 == 0) f.control(); const float v = (float) (level * std::sin (2 * 3.14159265358979 * hz * i / 40000)); float x[2] { v, onlyLeft ? 0 : v }; const float in[2] { x[0], x[1] }; f.process (x, in); if (i >= n / 2) for (int s = 0; s < 2; ++s) e[s] += (double) x[s] * x[s]; } for (int s = 0; s < 2; ++s) out[s] = std::sqrt (e[s] / (n - n / 2) * 2) / level; };
        double g[2], h[2]; FxParams p; Fx f;
        p.type = fxExciter; p.v[fExcL] = 0; p.v[fExcR] = 1; f.setNow (p); tone (f, 5000, 0.5, 8000, g); check (std::abs (g[0] - 1) < 1e-3 && g[1] > 2.2 && g[1] < 3.0, "Exciter: a 0 no toca nada y a 100 sube los agudos", g[1]);
        p.v[fExcR] = -1; f.setNow (p); tone (f, 5000, 0.5, 8000, g); tone (f, 100, 0.5, 8000, h); check (g[1] < 0.65 && std::abs (h[1] - 1) < 0.01, "Exciter: a -100 quita agudos y respeta los graves", g[1]);
        p = FxParams(); p.type = fxMono; f.setNow (p); tone (f, 200, 0.5, 8000, g, true); check (std::abs (g[0] - g[1]) < 1e-6 && g[0] > 0.9, "Exciter mono: la entrada L sale por los dos lados", g[1]);
        p = FxParams(); p.type = fxFlanger; p.v[fDepth] = 0; p.v[fLimit] = 0.5f; p.v[fInR] = 0; p.v[fInL] = 1; f.setNow (p);
        { std::vector<float> o; for (int i = 0; i < 200; ++i) { float x[2] { i == 0 ? 1.0f : 0.0f, 0 }; const float in[2] { x[0], 0 }; f.process (x, in); o.push_back (x[0]); } check (std::abs (o[0] - 0.7f) < 1e-5 && std::abs (o[32] - 0.7f) < 1e-5 && std::abs (o[64] - 0.35f) < 1e-5 && std::abs (o[20]) < 1e-6, "Flanger: repeticiones en su sitio", o[32]); }
        p = FxParams(); p.type = fxPhaser; p.v[fDepth] = 0; p.v[fLimit] = 0.5f; p.v[fDirL] = 0; p.v[fFxL] = 1; f.setNow (p); double lo = 9, hi = 0; for (double q = 50; q < 8000; q *= 1.07) { f.reset(); tone (f, q, 0.5, 12000, g); lo = std::min (lo, g[0]); hi = std::max (hi, g[0]); } check (std::abs (hi - 2) < 0.08 && std::abs (lo - 0.667) < 0.03, "Phaser: con Resonance 50 va de -3,5 a +6 dB", hi);
        p = FxParams(); p.type = fxGate; p.v[fThresh] = 0.3f; p.v[fHyst] = 0.2f; p.v[fRelease] = 25; f.setNow (p); tone (f, 1000, 0.2, 8000, g); tone (f, 1000, 0.5, 8000, h); check (g[0] == 0 && std::abs (h[0] - 1) < 1e-3, "Gate: cerrado por debajo del umbral y abierto por encima", h[0]); tone (f, 1000, 0.01, 20000, g); check (g[0] < 1e-3, "Gate: se cierra", g[0]);
        p = FxParams(); p.type = fxPan; p.v[fRate] = 1; f.setNow (p); f.reset(); double sum = 0, far = 0; for (int i = 0; i < 40000; ++i) { float x[2] { 1, 0 }; const float in[2] { 1, 0 }; f.process (x, in); sum = std::max (sum, (double) std::abs (x[0] + x[1] - 1)); if (i == 20000) far = x[1]; } check (sum < 1e-4 && far > 0.99, "Autopan: lo que baja un lado lo sube el otro", far);
        {   // Gate: con Threshold 0,33 e Hysteresis 0,27 sigue abierto a 0,08 y se cierra a 0,05
            p = FxParams(); p.type = fxGate; p.v[fThresh] = 0.33f; p.v[fHyst] = 0.27f; p.v[fRelease] = 5; f.setNow (p); tone (f, 1000, 0.5, 8000, g); tone (f, 1000, 0.08, 40000, g); tone (f, 1000, 0.05, 40000, h); double z[2]; tone (f, 1000, 0.05, 8000, z);
            check (g[0] > 0.99 && z[0] < 0.01, "Gate: cierra en Threshold menos Hysteresis", g[0]);
        }
        {   // Autopan con disparo: espera cruzado; un golpe corto lo lleva 90 grados (al centro) y otro, al lado propio
            p = FxParams(); p.type = fxPan; p.v[fRate] = 5; p.v[fPanTrig] = 1; p.v[fPanThresh] = 0.3f; p.v[fStep] = 90; p.v[fStart] = 180; f.setNow (p); double at[4]; int n = 0;
            for (int i = 0; i < 40000; ++i) { const bool hit = i % 12000 == 4000 && i < 20000; float x[2] { 1, 0 }; const float in[2] { hit ? 0.9f : 0.1f, 0 }; f.process (x, in); if (i == 3999 || i == 9000 || i == 22000 || i == 39999) at[n++] = x[1]; }
            check (std::abs (at[0] - 1) < 0.001 && std::abs (at[1] - 0.5) < 0.001 && std::abs (at[2]) < 0.001 && std::abs (at[3]) < 0.001, "Autopan: el disparo avanza LFO Step y espera", at[1]);
        }
        {   // Cuadrada: quieta en cada lado y salto corto
            p = FxParams(); p.type = fxPan; p.v[fRate] = 1; p.v[fWave] = 4; f.setNow (p); f.reset(); double at[4]; int k = 0;
            for (int i = 0; i < 40000; ++i) { float x[2] { 1, 0 }; const float in[2] { 1, 0 }; f.process (x, in); if (i == 9000 || i == 9999 + 215 || i == 29999 || i == 30000 + 215) at[k++] = x[1]; }
            check (at[0] == 0 && std::abs (at[1] - 1) < 1e-4 && std::abs (at[2] - 1) < 1e-4 && std::abs (at[3]) < 1e-4, "Autopan: cuadrada", at[0] * 1000 + at[1] * 100 + at[2] * 10 + at[3]);
        }
        {   // Ondas especiales: a un cuarto de vuelta, la 1 ha cruzado un 25 % y la 2, un 75 %; las dos llegan enteras a media vuelta
            double at[2][3]; for (int w = 0; w < 2; ++w) { p = FxParams(); p.type = fxPan; p.v[fRate] = 1; p.v[fWave] = (float) (2 + w); f.setNow (p); f.reset(); for (int i = 0; i < 40000; ++i) { float x[2] { 1, 0 }; const float in[2] { 1, 0 }; f.process (x, in); if (i == 9999 || i == 19999 || i == 29999) at[w][i / 10000] = x[1]; } }
            check (std::abs (at[0][0] - 0.25) < 0.001 && std::abs (at[0][1] - 1) < 0.001 && std::abs (at[1][0] - 0.75) < 0.001 && std::abs (at[1][1] - 1) < 0.001 && std::abs (at[1][2] - 0.75) < 0.001, "Autopan: ondas especiales", at[0][0]);
        }
        double m = 0; for (int t = 1; t < numFxTypes; ++t) { p = FxParams(); for (int k = 0; k < numFxFields; ++k) p.v[k] = fxInfo (k).hi; p.type = t; f.set (p); unsigned s = 1; for (int i = 0; i < 80000; ++i) { if (i % 32 == 0) f.control(); if (i == 40000) { for (int k = 0; k < numFxFields; ++k) p.v[k] = fxInfo (k).lo; f.set (p); } s = s * 1664525u + 1013904223u; const float v = (float) ((int) s / 2147483648.0 * 0.1); float x[2] { v, -v }; const float in[2] { v, v }; f.process (x, in); m = std::max (m, (double) std::abs (x[0])); if (! std::isfinite (x[0] + x[1])) m = 1e9; } } check (m < 60, "efectos: extremos y cambios de tipo, estables", m);
    }
    {   // Retraso: mueve toda la reverb sin cambiarla, y nunca baja del minimo
        HallParams p = factoryHalls()[0].p; V a, b, d; Reverb r; r.prepare (48000); r.hall.setNow (p); ir (r, 48000, false, 1, a, d);
        Reverb r2; r2.prepare (48000); r2.setDelayNow (0.002807 + 300 / 48000.0); r2.hall.setNow (p); ir (r2, 48000, false, 1, b, d);
        const int sh = 300; double e = 0, t = 0; for (size_t i = 0; i + sh < a.size(); ++i) { const double q = b[i + (size_t) sh] - a[i]; e += q * q; t += (double) a[i] * a[i]; }
        check (e < 1e-3 * t, "Retraso: la misma reverb, mas tarde", e / t);
        for (double fs : { 44100.0, 48000.0, 96000.0 }) { Reverb r3; r3.prepare (fs); r3.setDelayNow (0.0024); r3.hall.setNow (p); V x, y; ir (r3, fs, false, 1, x, y); double s0 = 0; for (float v : x) s0 += (double) v * v; check (std::isfinite (s0) && s0 > 1e-3, fs < 45000 ? "Retraso de 2,4 ms a 44,1 kHz" : fs < 50000 ? "Retraso de 2,4 ms a 48 kHz" : "Retraso de 2,4 ms a 96 kHz", s0); }
    }
    {   // Extras propios: COLOR, Feedback, Infinite y Freeze
        auto run = [] (HallParams p, double sec, V& l, V& d, double second = -1)
        {
            Reverb r; r.prepare (48000); r.hall.setNow (p); const int n = (int) (48000 * sec); V a ((size_t) n), b ((size_t) n); a[0] = b[0] = 0.5f;
            if (second > 0) a[(size_t) (second * 48000)] = b[(size_t) (second * 48000)] = 0.5f;
            l.assign ((size_t) n, 0); d = l; for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &b[(size_t) i], &l[(size_t) i], &d[(size_t) i], std::min (512, n - i));
        };
        auto peak = [] (const V& v) { float m = 0; for (float x : v) m = std::max (m, std::abs (x)); return (double) m; };
        HallParams h = factoryHalls()[0].p; V l0, d0, l1, d1;
        run (h, 4, l0, d0); { auto q = h; q.color = 0; q.feedback = 0; q.fbLowHz = 500; run (q, 4, l1, d1); }
        check (l0 == l1 && d0 == d1, "Extras a 0: el hardware tal cual");
        // COLOR al maximo: los primeros ecos se juntan (menos picos sueltos) y se oscurece
        auto crest = [&] (const V& v) { double e = energy (v, 48000, 0.01, 0.12) / (0.11 * 48000); double m = 0; for (size_t i = 480; i < 5760; ++i) m = std::max (m, (double) v[i] * v[i]); return m / e; };
        { auto q = h; q.color = 1; V l, d; run (q, 4, l, d); check (crest (l) < 0.5 * crest (l0), "COLOR: los ecos sueltos se funden", crest (l) / crest (l0)); }
        // Feedback: la cola dura mas, y al maximo no se dispara
        { auto q = h; q.feedback = 0.7f; V l, d; run (q, 6, l, d); const double a = energy (l, 48000, 3, 4), b = energy (l0, 48000, 3, 4); check (a > 4 * b, "Feedback: la cola dura mas", 10 * std::log10 (a / b)); }
        { auto q = h; q.feedback = 1; q.time = 20; V l, d; run (q, 30, l, d); check (peak (l) < 1.5 && std::isfinite (energy (l, 48000, 0, 30)), "Feedback al maximo: no se dispara", peak (l)); }
        // Freeze: la cola se queda y no entra nada nuevo
        { Reverb r; r.prepare (48000); r.hall.setNow (h); auto q = h; q.freeze = true; const int n = 48000 * 12; V a ((size_t) n), x ((size_t) n), y ((size_t) n); a[0] = 0.5f;
          for (int i = 0; i < n; i += 480) { if (i == 24000) r.hall.set (q); r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], 480); }
          const double e1 = energy (x, 48000, 3, 4), e2 = energy (x, 48000, 10, 11); check (e1 > 1e-5 && e2 > 0.25 * e1 && e2 < 4 * e1, "Freeze: la cola no se apaga", 10 * std::log10 (e2 / e1)); }
        { auto q = h; q.freeze = true; V l, d, l2, d2; run (q, 6, l, d); q.freeze = true; Reverb r; r.prepare (48000);
          // empieza sin freeze, entra un golpe, se congela y entra otro golpe: el segundo no debe sonar
          auto p0 = h; r.hall.setNow (p0); const int n = 48000 * 8; V a ((size_t) n), b ((size_t) n), x ((size_t) n), y ((size_t) n); a[0] = b[0] = 0.5f; a[48000 * 4] = b[48000 * 4] = 0.5f;
          for (int i = 0; i < n; i += 480) { if (i == 48000 * 2) r.hall.set (q); r.process (&a[(size_t) i], &b[(size_t) i], &x[(size_t) i], &y[(size_t) i], 480); }
          const double before = energy (x, 48000, 3.5, 3.95), after = energy (x, 48000, 4.0, 4.45);
          check (after < 1.5 * before && after > 0.5 * before, "Freeze: lo nuevo no entra", 10 * std::log10 (after / before)); }
        // Infinite: entra todo y no se dispara
        { auto q = h; q.infinite = true; Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = 48000 * 20; V a ((size_t) n), x ((size_t) n), y ((size_t) n); unsigned z = 1;
          for (int i = 0; i < 48000 * 10; ++i) { z = z * 1664525u + 1013904223u; a[(size_t) i] = 0.3f * (float) ((int) z) / 2147483648.0f; }
          for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i));
          const double e = energy (x, 48000, 18, 19); check (peak (x) < 3 && e > 1e-3 * 48000 * 0.0, "Infinite: no se dispara", peak (x)); check (e > 1e-2 * energy (x, 48000, 9, 10), "Infinite: sigue sonando al acabar", 10 * std::log10 (e / energy (x, 48000, 9, 10))); }
        // Infinite con cola corta: al quitarlo no cae de golpe, y al volver no salta lo de antes
        { auto q = h; q.time = 0.4f; Reverb r; r.prepare (48000); r.hall.setNow (q); auto on = q; on.infinite = true; const int n = 48000 * 10; V a ((size_t) n), x ((size_t) n), y ((size_t) n); a[0] = 0.5f;
          for (int i = 0; i < n; i += 480) { if (i == 4800) r.hall.set (on); if (i == 48000 * 3) r.hall.set (q); if (i == 48000 * 8) r.hall.set (on); r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], 480); }
          const double e0 = energy (x, 48000, 2.8, 3.0), e1 = energy (x, 48000, 3.2, 3.4), e2 = energy (x, 48000, 8.0, 8.2);
          check (e1 > 0.05 * e0, "Infinite: al quitarlo se apaga poco a poco", 10 * std::log10 (e1 / e0)); check (e2 < 1e-4 * e0, "Infinite: al volver no salta lo de antes", 10 * std::log10 (e2 / e0 + 1e-30)); }
        { auto q = h; q.move = 0; V l, d; run (q, 2, l, d); V l2, d2; run (h, 2, l2, d2); check (l == l2, "Movimiento a 0: nada"); }
        // Shimmer: aparece una octava por encima, y al maximo no se dispara
        { auto q = h; q.shimmer = 0.8f; q.shimmerSemis = 12; Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = 48000 * 8; V a ((size_t) n), x ((size_t) n), y ((size_t) n);
          for (int i = 0; i < 19200; ++i) a[(size_t) i] = 0.3f * (float) std::sin (6.2831853 * 440 * i / 48000.0) * (float) std::min (1.0, std::min (i / 480.0, (19200 - i) / 480.0));
          for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i));
          auto band = [&] (double f) { double c = 0, s2 = 0; for (int i = 48000; i < 57600; ++i) { c += x[(size_t) i] * std::cos (6.2831853 * f * i / 48000); s2 += x[(size_t) i] * std::sin (6.2831853 * f * i / 48000); } return c * c + s2 * s2; };
          check (band (880) > 0.03 * band (440), "Shimmer: sube una octava", 10 * std::log10 (band (880) / band (440))); }
        { auto q = h; q.shimmer = 1; V l, d; run (q, 20, l, d); check (peak (l) < 2.5, "Shimmer al maximo: no se dispara", peak (l)); }
        { auto q = h; q.shimmerSemis = -12; V l, d; run (q, 4, l, d); check (l == l0, "Shimmer a 0: nada"); }
        // Muelle: primer golpe a 23,7 ms (mas el retraso de siempre), cola de unos 2,7 s a 1 kHz, satura y se sujeta, e Infinite
        { HallParams q; q.algorithm = algSpring; Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = 48000 * 5; V a ((size_t) n), x ((size_t) n), y ((size_t) n); a[0] = 0.01f;
          for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i));
          size_t pk = 0; for (size_t i = 0; i < 48000 / 20; ++i) if (std::abs (x[i]) > std::abs (x[pk])) pk = i;
          check (std::abs (pk / 48.0 - (23.7 + 2.807)) < 0.3, "Muelle: primer golpe en su sitio", pk / 48.0);
          check (energy (x, 48000, 0, 0.02) < 1e-6 * energy (x, 48000, 0, 0.03), "Muelle: nada antes del golpe", energy (x, 48000, 0, 0.02));
          const double e1 = energy (x, 48000, 0.5, 1.0), e2 = energy (x, 48000, 1.5, 2.0), t60 = 60 / (10 * std::log10 (e1 / e2));
          check (t60 > 2.0 && t60 < 3.4, "Muelle: cola de unos 2,7 s", t60);
          check (y != x && energy (y, 48000, 0.1, 1) > 0.3 * energy (x, 48000, 0.1, 1), "Muelle: los dos lados distintos", energy (y, 48000, 0.1, 1) / energy (x, 48000, 0.1, 1)); }
        { auto rms = [] (float drive, float amp) { HallParams q; q.algorithm = algSpring; q.spring.drive = drive; Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = 48000 * 3; V a ((size_t) n), x ((size_t) n), y ((size_t) n);
              for (int i = 0; i < n; ++i) a[(size_t) i] = amp * (float) std::sin (6.2831853 * 1000 * i / 48000.0);
              for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i));
              return 10 * std::log10 (energy (x, 48000, 2, 3)); };
          const double lo = rms (4, 0.01f) - rms (2, 0.01f); check (std::abs (lo - 7.8) < 0.5, "Muelle: el Empuje sube unos 3,9 dB por numero", lo);
          const double hi = rms (8, 0.5f) - rms (8, 0.05f); check (hi < 6, "Muelle: apretado, se sujeta", hi); }
        { HallParams q; q.algorithm = algSpring; q.infinite = true; Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = 48000 * 16; V a ((size_t) n), x ((size_t) n), y ((size_t) n); unsigned z = 7;
          for (int i = 0; i < 48000 * 6; ++i) { z = z * 1664525u + 1013904223u; a[(size_t) i] = 0.3f * (float) ((int) z) / 2147483648.0f; }
          for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i));
          const double e = energy (x, 48000, 14, 15); check (peak (x) < 3 && e > 0.1 * energy (x, 48000, 6, 7), "Muelle: Infinite se sostiene sin dispararse", peak (x)); }
        // Silbidos del Muelle: apagados de salida; encendidos, lo mas fuerte hacia 1-2 s, a unos -30 dB de la cola al empezar
        { auto go = [] (bool w) { HallParams q; q.algorithm = algSpring; q.spring.whistle = w; Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = 48000 * 4; V a ((size_t) n), x ((size_t) n), y ((size_t) n); a[0] = 0.01f;
              for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i));
              return x; };
          const V off = go (false), on = go (true); V d (off.size()); for (size_t i = 0; i < d.size(); ++i) d[i] = on[i] - off[i];
          const double ref = energy (off, 48000, 0.05, 0.3) / 0.25; double best = 0, at = 0; for (double t = 0; t < 3.75; t += 0.25) { const double e = energy (d, 48000, t, t + 0.25) / 0.25; if (e > best) { best = e; at = t; } }
          check (at >= 1.0 && at <= 2.0, "Silbidos: llegan tarde (segundo de lo mas fuerte)", at); check (std::abs (10 * std::log10 (best / ref) + 30) < 2, "Silbidos: a unos -30 dB", 10 * std::log10 (best / ref));
          check (energy (d, 48000, 0, 0.1) < 1e-4 * energy (d, 48000, 1, 2), "Silbidos: nada al principio", energy (d, 48000, 0, 0.1)); }
        // En Gate no hay cola que congelar: Freeze no hace nada
        { HallParams g = h; g.algorithm = algGate; V a, b; run (g, 2, a, b); g.freeze = true; V c, e; run (g, 2, c, e); check (a == c, "Freeze no afecta al Gate"); }
    }
    {   // Ancho: lo ultimo de la reverb
        auto go = [] (HallParams q, float w, V& l, V& r) { Reverb rv; rv.prepare (48000); rv.hall.setNow (q); rv.setWidth (w); rv.startNow(); const int n = 48000 * 2; V a ((size_t) n); a[0] = 1; l.assign ((size_t) n, 0); r = l;
            for (int i = 0; i < n; i += 512) rv.process (&a[(size_t) i], &a[(size_t) i], &l[(size_t) i], &r[(size_t) i], std::min (512, n - i)); };
        auto side = [] (const V& l, const V& r) { double e = 0; for (size_t i = 0; i < l.size(); ++i) e += 0.25 * (l[i] - r[i]) * (l[i] - r[i]); return e; };
        auto mid = [] (const V& l, const V& r) { double e = 0; for (size_t i = 0; i < l.size(); ++i) e += 0.25 * (l[i] + r[i]) * (l[i] + r[i]); return e; };
        auto p = factoryHalls()[1].p; p.eq[0].on = p.eq[1].on = false; V l0, r0; go (p, 1, l0, r0);
        V l1, r1; go (p, 0, l1, r1); check (side (l1, r1) < 1e-9 * side (l0, r0), "Ancho 0: mono", side (l1, r1));
        go (p, 2, l1, r1); check (std::abs (side (l1, r1) / side (l0, r0) - 4) < 0.05 && std::abs (mid (l1, r1) / mid (l0, r0) - 1) < 1e-4, "Ancho 200 %: los lados el doble, el centro igual", side (l1, r1) / side (l0, r0));
        // Tambien coge la reverb al reves
        { double sd[2]; for (int k = 0; k < 2; ++k) { Reverb rv; rv.prepare (48000); rv.hall.setNow (p); rv.setInverse (true, 0); rv.rev.offer (buildReverse (p, 1)); rv.setWidth (k ? 0.0f : 1.0f); rv.startNow();
            const int n = 48000 * 2; V a ((size_t) n), l ((size_t) n), r ((size_t) n); a[0] = 1; for (int i = 0; i < n; i += 512) rv.process (&a[(size_t) i], &a[(size_t) i], &l[(size_t) i], &r[(size_t) i], std::min (512, n - i)); sd[k] = side (l, r); }
          check (sd[0] > 1e-4 && sd[1] < 1e-9 * sd[0], "Ancho 0 con la Inversa: mono", sd[0]); }
    }
    {   // Difuminar: la subida de la Inversa, sin ecos sueltos y con la misma energia
        auto p = factoryHalls()[0].p; double e[2], k[2];
        for (int b = 0; b < 2; ++b) { Reverser r; r.offer (buildReverse (p, 2, b == 1)); r.adopt(); const int n = 120000; V L ((size_t) n);
            for (int t = 0; t < n; ++t) { float a, c; r.process (t == 0 ? 1.f : 0.f, 0, a, c); L[(size_t) t] = a; }
            const int end = r.latency(); double m2 = 0, m4 = 0, en = 0; for (int i = end - 12000; i < end - 4000; ++i) { const double v = L[(size_t) i]; m2 += v * v; m4 += v * v * v * v; } for (float v : L) en += v * v;
            m2 /= 8000; m4 /= 8000; k[b] = m4 / (m2 * m2); e[b] = en; }
        check (k[1] < 6 && k[0] > 20, "Difuminar: la subida es una nube (curtosis)", k[1]); check (std::abs (e[1] / e[0] - 1) < 0.02, "Difuminar: misma energia", e[1] / e[0]);
    }
    {   // Turbo: apagado no toca nada; encendido, la cola dura lo que duren las repeticiones
        auto go = [] (HallParams q, double sec, V& x, float amp = 1, bool noise = false) { Reverb r; r.prepare (48000); r.hall.setNow (q); const int n = (int) (48000 * sec); V a ((size_t) n), y ((size_t) n); x.assign ((size_t) n, 0); unsigned z = 3;
            if (noise) for (auto& v : a) { z = z * 1664525u + 1013904223u; v = amp * (float) ((int) z) / 2147483648.0f; } else a[0] = amp;
            for (int i = 0; i < n; i += 512) r.process (&a[(size_t) i], &a[(size_t) i], &x[(size_t) i], &y[(size_t) i], std::min (512, n - i)); };
        auto peak = [] (const V& v) { float m = 0; for (float x : v) m = std::max (m, std::abs (x)); return (double) m; };
        auto p = factoryHalls()[1].p; p.time = 0.5f; V a0, a1; go (p, 2, a0); auto q = p; q.turboMs = 333; q.turboFb = 0.5f; go (q, 2, a1); check (a0 == a1, "Turbo apagado: nada");
        q = p; q.turbo = true; q.turboMs = 100; q.turboFb = 0.8f; V t; go (q, 5, t);
        const double slope = 10 * std::log10 (energy (t, 48000, 1, 2) / energy (t, 48000, 2, 3)), t60 = 60 / slope, want = Turbo::seconds (100, 0.8f);
        check (std::abs (t60 / want - 1) < 0.15, "Turbo: dura lo que duran las repeticiones (s)", t60);
        check (energy (t, 48000, 3, 4) > 1e3 * energy (a0, 48000, 1.5, 2), "Turbo: la cola sigue mucho despues que sin el", energy (t, 48000, 3, 4));
        q.turboFb = 0.995f; q.turboMs = 30; V u; go (q, 20, u, 0.3f, true); check (peak (u) < 40 && std::isfinite (peak (u)), "Turbo al maximo, con ruido 20 s: no se dispara", peak (u));
    }
    {   // Inversa: la reverb dada la vuelta, que acaba justo donde suena el original (retrasado lo que dure la subida)
        const double fs = 48000; auto p = factoryHalls()[1].p; p.eq[0].on = p.eq[1].on = false;
        auto go = [&] (Reverb& r, V& a, V& l, V& rr, V* dl, V* dr, int block = 512) { const int n = (int) a.size(); V z ((size_t) n); l.assign ((size_t) n, 0); rr = l;
            for (int i = 0; i < n; i += block) r.process (&a[(size_t) i], &z[(size_t) i], &l[(size_t) i], &rr[(size_t) i], std::min (block, n - i), dl ? &(*dl)[(size_t) i] : nullptr, dr ? &(*dr)[(size_t) i] : nullptr); };
        const int n = (int) (fs * 5); V a ((size_t) n), fl, fr; a[0] = 1;
        Reverb f; f.prepare (fs); f.hall.setNow (p); f.setDelayNow (0.0025); go (f, a, fl, fr, nullptr, nullptr);
        Reverb r; r.prepare (fs); r.hall.setNow (p); r.setDelayNow (0.0025); r.rev.offer (buildReverse (p, 2)); r.setInverse (true, 0);
        { V w (4096), o1, o2, d1 (4096), d2 (4096); go (r, w, o1, o2, &d1, &d2); }
        const int L = r.latencySamples(); check (L == Reverb::latencyFor (2, fs), "Inversa: retraso que se dice al DAW", L);
        V gl, gr, dl ((size_t) n), dr ((size_t) n); dl[0] = 1; go (r, a, gl, gr, &dl, &dr);
        check (dl[(size_t) L] == 1.0f && std::abs (dl[0]) < 1e-9f, "Inversa: el original sale retrasado justo eso", L);
        const int end = (int) std::lround (0.0025 * fs) + L; double e = 0, s = 0;
        for (int i = end - (int) (0.69 * 2 * fs); i < end - 150; ++i) { const float ref = fl[(size_t) (end + (int) std::lround (0.0025 * fs) - i)]; e += (gl[(size_t) i] - ref) * (gl[(size_t) i] - ref); s += ref * ref; }
        check (10 * std::log10 (e / s) < -25, "Inversa: es la reverb dada la vuelta", 10 * std::log10 (e / s));
        check (energy (gl, fs, 0, (end - 2.02 * fs) / fs) < 1e-9 * energy (gl, fs, 0, 5), "Inversa: nada antes de la subida", energy (gl, fs, 0, (end - 2.02 * fs) / fs));
        check (energy (gl, fs, (end + 200) / fs, 5) < 1e-9 * energy (gl, fs, 0, 5), "Inversa: nada despues del original (con Normal a 0)", energy (gl, fs, (end + 200) / fs, 5));
        check (std::abs (energy (gl, fs, 0, 5) / energy (fl, fs, 0, 5) - 1) < 0.05, "Inversa: suena igual de fuerte que la normal", energy (gl, fs, 0, 5) / energy (fl, fs, 0, 5));
        // otro preset con la misma subida: entra con un fundido, sin saltos
        { auto q = p; q.time = 4; r.rev.offer (buildReverse (q, 2)); V w ((size_t) n), o1, o2; for (int i = 0; i < n; ++i) w[(size_t) i] = 0.2f * (float) std::sin (6.2831853 * 220 * i / fs); go (r, w, o1, o2, nullptr, nullptr);
          double jump = 0; for (int i = L + 1000; i < n; ++i) jump = std::max (jump, (double) std::abs (o1[(size_t) i] - o1[(size_t) i - 1])); check (jump < 0.05 && r.latencySamples() == L, "Inversa: cambiar de preset no da saltos", jump); }
        // apagada: sin retraso y el original intacto
        { r.setInverse (false, 0); V w (4096), o1, o2, d1 (4096), d2 (4096); go (r, w, o1, o2, &d1, &d2); check (r.latencySamples() == 0 && ! r.rev.active(), "Inversa: al apagarla, sin retraso");
          V b ((size_t) 512), c ((size_t) 512), o3, o4; b[100] = 0.5f; c[100] = 0.5f; V cr ((size_t) 512); go (r, b, o3, o4, &c, &cr); check (c[100] == 0.5f, "Inversa apagada: el original pasa intacto"); r.rev.collect(); }
        // con cualquier tamano de bloque
        { Reverb r2; r2.prepare (fs); r2.hall.setNow (p); r2.setDelayNow (0.0025); r2.rev.offer (buildReverse (p, 2)); r2.setInverse (true, 0); V w (4096), o1, o2; go (r2, w, o1, o2, nullptr, nullptr, 37);
          V g2, g3; go (r2, a, g2, g3, nullptr, nullptr, 37); double m = 0; for (size_t i = 0; i < g2.size(); ++i) m = std::max (m, (double) std::abs (g2[i] - gl[i])); check (m < 1e-6, "Inversa: igual con cualquier tamano de bloque", m); }
        // Muelle, Gate, Doble y Early tambien
        for (int alg : { (int) algSpring, (int) algGate, (int) algEarly }) { HallParams q = alg == algGate ? p : HallParams(); q.algorithm = alg; if (alg == algEarly) { q.tap[pre1][0] = q.tap[pre1][1] = { 400, 1 }; for (int k = 0; k < 8; ++k) for (int i = 0; i < 2; ++i) q.early[k][i] = { 1 + k * 500, 0.5f }; }
            auto s2 = buildReverse (q, 1); double en = 0; for (auto& c : s2->h) en += std::norm (c); check (std::isfinite (en) && en > 0, "Inversa: se puede dar la vuelta a cada tipo", alg); }
    }
    std::printf (bad ? "\n%d FALLOS\n" : "\nTodo bien\n", bad); return bad ? 1 : 0;
}
