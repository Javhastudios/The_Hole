#pragma once
// Lee un volcado completo del hardware (comando 19h) o volcados sueltos (1Ch-1Eh). Formato: suplemento 1 del manual de servicio.
#include "dsp/Hall.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sysex
{
struct Patch { std::string name; int algorithm = 0; bool ready = false; bool otherEffects = false; hole::HallParams p; };

inline std::vector<uint8_t> unpack (const uint8_t* d, size_t n)
{
    std::vector<uint8_t> o; o.reserve (n); uint32_t acc = 0; int bits = 0;
    for (size_t i = 0; i < n; ++i) { acc = (acc << 7) | (d[i] & 127u); bits += 7; if (bits >= 8) { bits -= 8; o.push_back ((uint8_t) (acc >> bits)); acc &= (1u << bits) - 1; } }
    return o;
}

inline std::string cleanName (const uint8_t* d, int n)
{
    static const char* from = "\xb9\xba\xbc\xbe\xe4\xe6\xe7\xe8\xe9\xea\xeb\xec\xed\xee\xef";
    static const char* to = "DEGISacdnorsuyz";
    std::string s;
    for (int i = 0; i < n; ++i)
    {
        char c = (char) d[i];
        if (d[i] < 32 || d[i] > 126) { c = ' '; for (int k = 0; from[k]; ++k) if ((char) d[i] == from[k]) c = to[k]; }
        if (c == ' ' && (s.empty() || s.back() == ' ')) continue;
        s += c;
    }
    while (! s.empty() && s.back() == ' ') s.pop_back();
    return s.empty() ? "(sin nombre)" : s;
}

inline float hz (int i) { return (float) (1000.0 * std::pow (2.0, (i - 40) / 6.0)); }
inline float seconds (int i) { return i <= 100 ? i * 0.1f : (float) (i - 90); }

inline int word16 (const uint8_t* q) { return (q[0] << 8) | q[1]; }
inline float level16 (const uint8_t* q) { const int v = word16 (q); return (float) (std::min (v & 0x7fff, 1024) / 1024.0 * (v & 0x8000 ? -1 : 1)); }

inline void readEarly (const uint8_t* r, hole::HallParams& p)
{
    p.algorithm = hole::algEarly; p.earlySend = level16 (r + 0x10);
    for (int s = 0; s < 2; ++s)
    {
        p.direct[s] = level16 (r + 2 * s); p.reverbLevel[s] = 1; const float rev = level16 (r + 4 + 2 * s);
        p.tap[hole::pre1][s] = { std::clamp (word16 (r + 8 + 2 * s), 1, 32767), level16 (r + 12 + 2 * s) * rev };
        for (int k = 0; k < hole::kEarly; ++k) p.early[k][s] = { std::clamp (word16 (r + 0x12 + 8 * k + 2 * s), 1, 32767), level16 (r + 0x16 + 8 * k + 2 * s) };
    }
}

inline void readSlot (const uint8_t* b, int type, hole::SlotParams& q)
{
    using namespace hole; q = SlotParams(); q.type = type; float* v = q.v;
    auto t = [&] (int f, int at) { v[f] = std::clamp ((float) word16 (b + at), 1.0f, fieldInfo (f).hi); }; auto l = [&] (int f, int at) { v[f] = level16 (b + at); };
    auto f = [&] (int id, int at) { v[id] = std::clamp (hz (b[at]), fieldInfo (id).lo, fieldInfo (id).hi); }; auto g = [&] (int id, int at) { v[id] = std::clamp ((b[at] - 120) / 10.0f, -12.0f, 6.0f); };
    static constexpr float qs[8] { 0.267f, 0.667f, 1.414f, 2.145f, 4.319f, 8.651f, 17.31f, 17.31f };
    if (type == monoPlate)
    {
        v[sTime] = std::clamp (seconds (word16 (b + 8)), 0.3f, 99.0f); t (sPre1T, 10); l (sPre1L, 12); t (sPre2T, 14); l (sPre2L, 16);
        for (int s = 0; s < 2; ++s) { t (sErTL + s, 18 + 2 * s); l (sErLL + s, 22 + 2 * s); }
        v[sHigh] = std::clamp (word16 (b + 26) / 256.0f, 0.004f, 1.0f); v[sSpread] = std::clamp ((b[28] - 10) * 0.1f, 0.5f, 1.5f); v[sSize] = std::clamp ((b[29] - 10) * 0.1f, 0.5f, 1.5f); v[sPhase] = b[30] & 0x80 ? 1.0f : 0.0f;
    }
    else if (type == monoGate)
    {
        for (int s = 0; s < 2; ++s)
        {
            t (sGateL + s, 8 + 2 * s); const int e = word16 (b + 12 + 2 * s); v[sFormL + s] = (float) (e & 3); v[sRevL + s] = e & 0x8000 ? 1.0f : 0.0f;
            v[sEnvL + s] = std::clamp (word16 (b + 16 + 2 * s), 1, 9999) * 0.01f; t (sErTL + s, 30 + 2 * s); l (sErLL + s, 34 + 2 * s);
        }
        v[sRelease] = (float) std::clamp (word16 (b + 20), 1, 20) * 5.0f; t (sPre1T, 22); l (sPre1L, 24); t (sPre2T, 26); l (sPre2L, 28);
        v[sSpread] = std::clamp (b[38] * 0.1f, 0.5f, 2.5f); v[sSize] = std::clamp (b[39] * 0.1f, 0.5f, 2.5f);
    }
    else if (type == monoEarly)
    {
        t (sPre1T, 8); l (sPre1L, 10);
        for (int k = 0; k < kMonoEarly; ++k) for (int s = 0; s < 2; ++s) q.early[k][s] = { std::clamp (word16 (b + 12 + 8 * k + 2 * s), 1, 32767), level16 (b + 16 + 8 * k + 2 * s) };
    }
    else if (type == monoDelay1)
    {
        for (int s = 0; s < 2; ++s)
        {
            t (sT1L + s, 8 + 2 * s); l (sL1L + s, 12 + 2 * s); t (sT2L + s, 16 + 2 * s); l (sL2L + s, 20 + 2 * s);
            f (sBfL + s, 36 + s); g (sBgL + s, 38 + s); f (sTfL + s, 40 + s); g (sTgL + s, 42 + s); l (sDryL + s, 44 + 2 * s);
        }
        t (sFbT, 24); l (sFbL, 26); f (sPeqF, 28); g (sPeqG, 29); v[sPeqQ] = qs[b[30] & 7]; f (sRbF, 32); g (sRbG, 33); f (sRtF, 34); g (sRtG, 35);
    }
    else
    {
        t (sPre1T, 8); l (sPre1L, 10); l (sPfb, 12); f (sPbF, 14); g (sPbG, 15); f (sPtF, 16); g (sPtG, 17);
        for (int s = 0; s < 2; ++s)
        {
            l (sMpL + s, 18 + 2 * s); l (sMdL + s, 22 + 2 * s); t (sFtL + s, 26 + 2 * s); l (sFlL + s, 30 + 2 * s);
            f (sXbFL + s, 34 + s); g (sXbGL + s, 36 + s); f (sXtFL + s, 38 + s); g (sXtGL + s, 40 + s); l (sDryL + s, 42 + 2 * s);
        }
    }
}

// Reverb 1: nivel de entrada de cada lado y lo que manda a la 2. Reverb 2: sonido directo y salida de la 1
inline void readDual (const uint8_t* r, int type1, int type2, size_t size1, hole::HallParams& p)
{
    const uint8_t* b = r + size1;
    for (int s = 0; s < 2; ++s) { p.reverbLevel[s] = level16 (r + 2 * s); p.dual.send[s] = level16 (r + 4 + 2 * s); p.direct[s] = level16 (b + 2 * s); p.dual.out1[s] = level16 (b + 4 + 2 * s); }
    readSlot (r, type1, p.dual.slot[0]); readSlot (b, type2, p.dual.slot[1]);
}

// Ecualizador y efecto de PRE-EF o POST-EF. Tipos: 0 nada, 1 ecualizador, 2 phaser, 3 flanger, 4 exciter estereo, 5 exciter mono, 6 gate, 7 autopan
inline bool readEffect (int type, bool post, const uint8_t* e, hole::FxParams& f, hole::EqParams (&q)[2])
{
    using namespace hole;
    static constexpr float qs[8] { 0.267f, 0.667f, 1.414f, 2.145f, 4.319f, 8.651f, 17.31f, 34.62f };
    auto db = [] (int v) { return (v - 120) / 10.0f; }; auto slow = [] (int i) { return i <= 100 ? i * 0.01f : (i - 90) * 0.1f; }; auto ms = [] (int i) { return (float) (i <= 500 ? i : i <= 550 ? 500 + 10 * (i - 500) : 1000 + 100 * (i - 550)); };
    auto l = [&] (int field, int at) { f.v[field] = level16 (e + at); }; auto exc = [&] (int field, int at) { f.v[field] = std::clamp ((word16 (e + at) - 256) / 256.0f, -1.0f, 1.0f); };
    const bool on = type != 0 && e[0] != 0;
    if (type == 1) { for (int s = 0; s < 2; ++s) q[s] = { on, hz (e[2 + s]), db (e[4 + s]), hz (e[10 + s]), db (e[12 + s]), qs[e[14 + s] & 7], hz (e[6 + s]), db (e[8 + s]) }; return true; }
    static constexpr int kinds[8] { fxNone, fxNone, fxPhaser, fxFlanger, fxExciter, fxMono, fxGate, fxPan };
    f.type = on ? kinds[type] : (int) fxNone;
    if (type == 2) { f.v[fRate] = slow (word16 (e + 2)); l (fResL, 4); l (fResR, 6); l (fDepth, 8); l (fLimit, 10); l (fDirL, 12); l (fDirR, 14); l (fFxL, 16); l (fFxR, 18); }
    if (type == 3) { f.v[fRate] = slow (word16 (e + 2)); l (fFb, 4); l (fDepth, 6); l (fLimit, 8); l (fInL, 10); l (fInR, 12); l (fDirL, 14); l (fDirR, 16); l (fFxL, 18); l (fFxR, 20); }
    if (type == 4) { exc (fExcL, 2); exc (fExcR, 4); for (int s = 0; s < 2; ++s) q[s] = { on, hz (e[6 + s]), db (e[8 + s]), 1000, 0, 1.414f, hz (e[10 + s]), db (e[12 + s]) }; }
    if (type == 5)
    {
        exc (fExcM, 2); q[0] = q[1] = { on, hz (e[4]), db (e[5]), hz (e[8]), db (e[9]), qs[e[10] & 7], hz (e[6]), db (e[7]) };
        f.v[fPeqF] = hz (e[12]); f.v[fPeqG] = db (e[13]); f.v[fPeqQ] = qs[e[14] & 7]; f.v[fMonL] = 1; f.v[fMonR] = 0; if (post) { l (fMonL, 16); l (fMonR, 18); }
    }
    if (type == 6) { f.v[fTrig] = (float) std::min (5, word16 (e + 2)); f.v[fAttack] = ms (word16 (e + 4)); f.v[fRelease] = ms (word16 (e + 6)); l (fHyst, 8); l (fThresh, 10); f.v[fPreL] = std::min<float> (10, e[12]); f.v[fPreR] = std::min<float> (10, e[13]); }
    if (type == 7) { f.v[fRate] = slow (word16 (e + 2)); l (fMin, 4); l (fMax, 6); f.v[fWave] = (float) std::min<int> (3, e[8]); f.v[fInvL] = e[10] & 0x40 ? 1.0f : 0.0f; f.v[fInvR] = e[10] & 0x80 ? 1.0f : 0.0f; f.v[fPanTrig] = e[11] < 5 ? (float) e[11] : 0.0f; l (fPanThresh, 12); f.v[fStep] = (float) std::clamp (word16 (e + 14), 1, 360); f.v[fStart] = (float) std::clamp (word16 (e + 16), 0, 359); return e[8] < 4 && e[11] < 5; }
    return true;
}

// Un preset: ALG 4, LCL.MIDI 12, INPUT 16, PRE-EF 0-22, OUTPUT 16, POST-EF 0-22, reverb, fecha 2, nombre 47, suma 1
inline bool parsePatch (const uint8_t* d, size_t n, Patch& out)
{
    constexpr size_t tail = 50;
    if (n < 98 || d[1] > 13 || d[2] > 6 || d[3] > 7) return false;
    out.algorithm = d[1]; out.name = cleanName (d + n - tail + 2, 46);
    const bool room = d[1] == 2, plate = d[1] == 3, gate = d[1] == 4;
    static constexpr size_t monoSize[5] { 0x20, 0x28, 0xC4, 0x30, 0x2E };     // Plate, Gate, Early Reflection, Delay 1 y Delay 2
    static constexpr size_t fxSize[8] { 0, 16, 20, 22, 14, 16, 14, 18 };
    const bool through = d[1] == 0;                                             // sin reverb: solo los efectos
    const int second = d[0] & 0x7f; const bool early = d[1] == 5, dual = d[1] >= 9 && second >= 9 && second <= 13;
    const size_t size = through ? 0 : dual ? monoSize[d[1] - 9] + monoSize[second - 9] : early ? 0x192 : plate ? 0x60 : gate ? 0x44 : 0x4A;
    const size_t used = 48 + fxSize[d[2]] + (d[3] == 5 ? 20 : fxSize[d[3]]);
    out.ready = (through || dual || (d[1] >= 1 && d[1] <= 5)) && n >= used + size + tail;
    if (! out.ready) return true;
    const uint8_t* r = d + n - tail - size;
    auto word = [] (const uint8_t* q) { return (q[0] << 8) | q[1]; };
    auto level = [&] (int at) { const int v = word (r + at); return (float) (std::min (v & 0x7fff, 1024) / 1024.0 * (v & 0x8000 ? -1 : 1)); };
    hole::HallParams p; p.algorithm = gate ? hole::algGate : plate ? hole::algPlate : room ? hole::algRoom : hole::algHall;
    // orden en el hardware. Cada uno: tiempo ch1, ch2, nivel ch1, ch2
    for (int s = 0; s < 2; ++s) p.pan[s] = std::min (1.0f, word (d + 20 + 2 * s) / 1024.0f);
    const float inLevel[2] { std::min (1.0f, word (d + 16) / 1024.0f), std::min (1.0f, word (d + 18) / 1024.0f) };
    if (through)      // Early Reflection sin ecos y con el sonido directo entero: pasa tal cual
    {
        p.algorithm = hole::algEarly; for (int s = 0; s < 2; ++s) { p.direct[s] = 1; p.tap[hole::pre1][s] = { 1, 0 }; p.reverbLevel[s] = inLevel[s]; }
    }
    else if (early || dual)
    {
        if (early) readEarly (r, p); else { p.algorithm = hole::algDual; readDual (r, d[1] - 9, second - 9, monoSize[d[1] - 9], p); }
        for (int s = 0; s < 2; ++s) p.reverbLevel[s] *= inLevel[s];
    }
    else {
    const std::vector<int> order = gate ? std::vector<int> { hole::pre1, hole::pre2, hole::crossPre, hole::er1 } : plate ? std::vector<int> { hole::pre1, hole::pre2, hole::pre2nd, hole::crossPre, hole::crossPre2, hole::er1, hole::er2, hole::er3, hole::er2nd, hole::crossEr }
                                         : std::vector<int> { hole::pre1, hole::pre2, hole::crossPre, hole::er1, hole::er2, hole::er2nd, hole::crossEr };
    const int first = gate ? 0x20 : 0x0A;
    for (int s = 0; s < 2; ++s)
    {
        p.reverbLevel[s] = level (4 + 2 * s) * inLevel[s];
        for (int k = 0; k < (int) order.size(); ++k)
            p.tap[order[(size_t) k]][s] = { std::clamp (word (r + first + 8 * k + 2 * s), 1, 32767), level (first + 4 + 8 * k + 2 * s) };
    }
    const uint8_t* e2 = r + (size_t) first + 8 * order.size();     // Presence, Rotate High y lo que sigue
    if (gate)
    {
        for (int i = 0; i < 3; ++i)                                // izquierda, derecha, centro
        {
            const int f = word (r + 0x0E + 2 * i);
            p.gate.voice[i] = { std::clamp (word (r + 8 + 2 * i), 1, 16383), f & 3, (f & 0x8000) != 0, std::clamp (word (r + 0x14 + 2 * i), 1, 9999) * 0.01f };
        }
        for (int s = 0; s < 2; ++s) p.gate.center[s] = level (0x1A + 2 * s);
        p.gate.release = (float) std::clamp (word (r + 0x1E), 1, 20) * 5.0f;
    }
    else p.time = std::clamp (seconds (word (r + 8)) * (room ? 0.4f : 1.0f), 0.12f, 99.0f);
    p.presence = std::clamp (word (e2) / 256.0f, 0.004f, 1.0f);
    if (! gate) p.rotateHigh = std::clamp (word (e2 + 2) / 256.0f, 0.004f, 1.0f);
    if (! plate && ! gate) { p.rotateBassHz = std::clamp (hz (e2[4]), 25.0f, 6300.0f); p.rotateBassDb = std::clamp ((e2[5] - 120) / 10.0f, -12.0f, 6.0f); }
    const uint8_t spreadRaw = e2[gate ? 2 : plate ? 4 : 6], sizeRaw = e2[gate ? 3 : plate ? 5 : 7];
    const int zero = room || gate ? 0 : 10;   // Hall y Plate: 15-25 = 0,5-1,5. Room: Spread 5-25 = 0,5-2,5 y Size 5-15 = 0,5-1,5
    p.spread = std::clamp ((spreadRaw - zero) * 0.1f, 0.5f, hole::maxSpread (p.algorithm)); p.size = std::clamp ((sizeRaw - zero) * 0.1f, 0.5f, hole::maxSize (p.algorithm));
    }
    const uint8_t* e = d + 32;
    const bool ok = readEffect (d[2], false, e, p.fx[0], p.preEq);
    out.otherEffects = ! readEffect (d[3], true, e + fxSize[d[2]] + 16, p.fx[1], p.eq) || ! ok;      // algo que The Hole no tiene: el disparo por MIDI del Autopan
    for (int s = 0; s < 2; ++s) p.output[s] = level16 (e + fxSize[d[2]] + 2 * s);
    out.p = p;
    return true;
}

inline std::vector<Patch> read (const uint8_t* d, size_t n)
{
    std::vector<Patch> v;
    for (size_t i = 0; i + 6 < n;)
    {
        if (d[i] != 0xF0) { ++i; continue; }
        size_t e = i + 1; while (e < n && d[e] < 0x80) ++e;
        if (d[i + 1] == 0x4C && d[i + 3] == 0x12 && e - i > 8)
        {
            const int cmd = d[i + 4];
            if (cmd == 0x19)
            {
                const auto u = unpack (d + i + 5, e - i - 5);
                auto w = [&] (size_t a) { return a + 1 < u.size() ? (size_t) ((u[a] << 8) | u[a + 1]) : 0; };
                std::vector<size_t> st; for (int k = 1; k <= 256; ++k) if (w ((size_t) k * 2)) st.push_back (w ((size_t) k * 2) * 2 + 2);
                auto sorted = st; sorted.push_back (w (0) * 2 + 2); std::sort (sorted.begin(), sorted.end());
                for (auto a : st)
                {
                    const auto b = *std::upper_bound (sorted.begin(), sorted.end() - 1, a);
                    Patch p; if (b > a && b <= u.size() && parsePatch (&u[a], b - a, p)) v.push_back (p);
                }
            }
            else if (cmd >= 0x1C && cmd <= 0x1E)
            {
                const auto u = unpack (d + i + 6, e - i - 6);
                Patch p; if (parsePatch (u.data(), u.size(), p)) v.push_back (p);
            }
        }
        i = e;
    }
    return v;
}
}
