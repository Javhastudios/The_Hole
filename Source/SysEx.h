#pragma once
// Lee un volcado completo de la Sony DPS-R7 (comando 19h) o volcados sueltos (1Ch-1Eh). Formato: suplemento 1 del manual de servicio.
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

// Un preset: ALG 4, LCL.MIDI 12, INPUT 16, PRE-EF 0-22, OUTPUT 16, POST-EF 0-22, reverb, fecha 2, nombre 47, suma 1
inline bool parsePatch (const uint8_t* d, size_t n, Patch& out)
{
    constexpr size_t tail = 50, eqSize = 16;
    if (n < 98 || d[1] > 13 || d[2] > 6 || d[3] > 7) return false;
    out.algorithm = d[1]; out.name = cleanName (d + n - tail + 2, 46);
    const bool room = d[1] == 2, plate = d[1] == 3, gate = d[1] == 4;
    static constexpr size_t monoSize[5] { 0x20, 0x28, 0xC4, 0x30, 0x2E };     // Plate, Gate, Early Reflection, Delay 1 y Delay 2
    const int second = d[0] & 0x7f; const bool early = d[1] == 5, dual = d[1] >= 9 && second >= 9 && second <= 13;
    const size_t size = dual ? monoSize[d[1] - 9] + monoSize[second - 9] : early ? 0x192 : plate ? 0x60 : gate ? 0x44 : 0x4A;
    out.ready = (dual || (d[1] >= 1 && d[1] <= 5)) && n >= 48 + size + tail;
    if (! out.ready) return true;
    const uint8_t* r = d + n - tail - size;
    auto word = [] (const uint8_t* q) { return (q[0] << 8) | q[1]; };
    auto level = [&] (int at) { const int v = word (r + at); return (float) (std::min (v & 0x7fff, 1024) / 1024.0 * (v & 0x8000 ? -1 : 1)); };
    hole::HallParams p; p.algorithm = gate ? hole::algGate : plate ? hole::algPlate : room ? hole::algRoom : hole::algHall;
    // orden en la maquina. Cada uno: tiempo ch1, ch2, nivel ch1, ch2
    for (int s = 0; s < 2; ++s) p.pan[s] = std::min (1.0f, word (d + 20 + 2 * s) / 1024.0f);
    const float inLevel[2] { std::min (1.0f, word (d + 16) / 1024.0f), std::min (1.0f, word (d + 18) / 1024.0f) };
    if (early || dual)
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
    static constexpr float q[8] { 0.267f, 0.667f, 1.414f, 2.145f, 4.319f, 8.651f, 17.31f, 34.62f };
    auto lev = [] (int v) { return (v - 120) / 10.0f; };
    auto stereoEq = [&] (const uint8_t* e) { return hole::EqParams { e[0] != 0, hz (e[2]), lev (e[4]), hz (e[10]), lev (e[12]), q[e[14] & 7], hz (e[6]), lev (e[8]) }; };
    if (d[3] == 1) p.eq = stereoEq (r - eqSize);
    bool preDone = d[2] == 0;
    if (d[2] == 1) { p.preEq = stereoEq (d + 32); preDone = true; }
    if (d[2] == 4)   // exciter + EQ: el EQ si; el exciter, solo si esta a cero
    {
        const uint8_t* e = d + 32;
        p.preEq = { e[0] != 0, hz (e[6]), lev (e[8]), 1000, 0, 1.414f, hz (e[10]), lev (e[12]) };
        preDone = e[0] == 0 || (word (e + 2) == 256 && word (e + 4) == 256);
    }
    out.otherEffects = ! preDone || d[3] > 1;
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
