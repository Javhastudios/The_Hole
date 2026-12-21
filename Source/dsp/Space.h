#pragma once
// Extras propios de The Hole (el hardware no los tiene): COLOR, Feedback, Infinite y Freeze.
// A 0, o apagados, no tocan nada: los presets del hardware suenan igual. Todo a 40 kHz.
#include "Blocks.h"
#ifndef KSHIM
#define KSHIM 3.2f      // al 100 % el Shimmer justo se sostiene (medido con dos presets)
#endif
#ifndef KGLP
#define KGLP 0.1f
#endif

namespace hole
{
// Lectura entre dos muestras (d en muestras, d >= 1)
inline float readFrac (const Line& l, float d)
{
    const int i = (int) d; const float f = d - (float) i;
    return l.at (i) * (1 - f) + l.at (i + 1) * f;
}

// Difusor cuyo retraso se mueve un poco, para que nada suene a bucle ni a metal
struct ModAp
{
    Line l; float base = 2, rate = 0, ph = 0;
    void make (float d, float hz, float phase) { l.make (12); base = d; rate = hz / 40000; ph = phase; }
    void clear() { l.clear(); }
    float run (float x, float g, float move)
    {
        ph += rate; if (ph >= 1) ph -= 1;
        const float d = base + move * (0.5f + 0.5f * std::sin (6.2831853f * ph));
        const float z = readFrac (l, d - 1), w = x - g * z;
        l.push (w); return g * w + z;
    }
};

// COLOR: el pegamento. Calibrado al maximo con una toma del Blackhole del usuario (21/12/2026): mismo brillo a 4 y 8 kHz a 0,1-0,5 s y a 1,5-3 s, y los lados igual de fuertes desde los 0,1 s.
// Mezcla la salida con una version difuminada, mas oscura y con los lados mas juntos.
// Al subirlo, los ecos dejan de oirse uno a uno. A 0 no hace nada
struct Glue
{
    ModAp ap[2][4]; float lp[2] {};
    Glue()
    {
        static constexpr float D[2][4] { { 241, 383, 619, 937 }, { 263, 409, 659, 991 } };
        for (int s = 0; s < 2; ++s) for (int k = 0; k < 4; ++k) ap[s][k].make (D[s][k], 0.43f + 0.17f * (float) k + 0.06f * (float) s, 0.25f * (float) k + 0.5f * (float) s);
    }
    void clear() { for (auto& s : ap) for (auto& a : s) a.clear(); lp[0] = lp[1] = 0; }
    void run (float& L, float& R, float c, float mv)
    {
        if (c <= 0) return;
        // c y mv valen 1 en la posicion de Blackhole (70 % del mando) y hasta 1,43 por encima
        const float m = 0.5f * std::min (1.0f, c), in[2] { (1 - m) * L + m * R, (1 - m) * R + m * L }, a = std::max (0.5f, 1 - KGLP * mv), g = 0.5f + 0.45f * std::max (0.0f, c - 1);
        const float A = std::cos (std::min (1.5707963f, 1.335f * c)), B = std::sin (std::min (1.5707963f, 1.335f * c));      // en Blackhole queda algo de lo nitido; por encima, nada
        float o[2];
        for (int s = 0; s < 2; ++s)
        {
            float y = in[s];
            for (auto& q : ap[s]) y = q.run (y, g, 2 + 10 * mv);
            lp[s] += a * (y - lp[s]); o[s] = lp[s];
        }
        L = A * L + B * o[0]; R = A * R + B * o[1];
    }
};

// Desplazador de frecuencia: corre todo el espectro unos hercios (no es cambio de tono). Dos cadenas de pasa-todos en cuadratura
struct Shifter
{
    float xa[4][2] {}, ya[4][2] {}, xb[4][2] {}, yb[4][2] {}, last = 0, ph = 0;
    static float chain (float x, const float* c, float (*xs)[2], float (*ys)[2])
    {
        for (int i = 0; i < 4; ++i) { const float y = c[i] * (x + ys[i][1]) - xs[i][1]; xs[i][1] = xs[i][0]; xs[i][0] = x; ys[i][1] = ys[i][0]; ys[i][0] = y; x = y; }
        return x;
    }
    void clear() { *this = Shifter(); }
    float run (float x, float hz)
    {
        static constexpr float A[4] { 0.6923878f * 0.6923878f, 0.9360654322959f * 0.9360654322959f, 0.9882295226860f * 0.9882295226860f, 0.9987488452737f * 0.9987488452737f };
        static constexpr float B[4] { 0.4021921162426f * 0.4021921162426f, 0.8561710882420f * 0.8561710882420f, 0.9722909545651f * 0.9722909545651f, 0.9952884791278f * 0.9952884791278f };
        const float i = chain (x, A, xa, ya), q = last; last = chain (x, B, xb, yb);
        ph += hz / 40000; if (ph >= 1) ph -= 1; if (ph < 0) ph += 1;
        return i * std::cos (6.2831853f * ph) - q * std::sin (6.2831853f * ph);
    }
};

// Cambio de tono para el Shimmer: dos lecturas de una linea que avanzan mas deprisa (o mas despacio) que la escritura,
// cruzandose con un fundido suave. Ventana de unos 50 ms: suena granulado si se escucha solo, pero dentro de la cola no se nota
struct Pitch
{
    Line l; float win = 2048, ph = 0;
    void make (float w) { l.make (13); win = w; }
    void clear() { l.clear(); ph = 0; }
    float run (float x, float ratio)
    {
        l.push (x);
        ph += (1 - ratio) / win; ph -= std::floor (ph);
        float y = 0;
        for (float p : { ph, ph + 0.5f - (ph >= 0.5f ? 1.0f : 0.0f) })
        {
            const float w = std::sin (3.14159265f * p);
            y += w * w * readFrac (l, 3 + p * win);
        }
        return y;
    }
};

// Feedback: lo que sale de la reverb vuelve a entrar, filtrado por Graves (paso alto) y Brillo (paso bajo).
// Un limitador limpio, sin saturar, impide que se dispare
struct Feedback
{
    ModAp ap[2][3]; Shifter shift[2]; Pitch pitch[2];
    Feedback()
    {
        pitch[0].make (2048); pitch[1].make (1931);
        static constexpr float D[2][3] { { 149, 347, 773 }, { 167, 373, 811 } };
        for (int s = 0; s < 2; ++s) for (int k = 0; k < 3; ++k) ap[s][k].make (D[s][k], 0.37f + 0.29f * (float) k + 0.13f * (float) s, 0.3f * (float) k + 0.5f * (float) s);
    }
    float hpY[2] {}, hpX[2] {}, l1[2] {}, l2[2] {}, env = 0, sig[2] {}, hpA = 1, lpB = 1;
    void set (float lowHz, float highHz)
    {
        hpA = 1 / (1 + 6.2831853f * std::max (10.0f, lowHz) / 40000);
        lpB = 1 - std::exp (-6.2831853f * std::min (highHz, 18000.0f) / 40000);
    }
    void clear() { for (int s = 0; s < 2; ++s) hpY[s] = hpX[s] = l1[s] = l2[s] = sig[s] = 0; env = 0; for (auto& q : ap) for (auto& a : q) a.clear(); for (auto& q : shift) q.clear(); for (auto& q : pitch) q.clear(); }
    // amount de 0 a 1; norm: 1 / raiz de la energia que devuelve la reverb (la calcula Hall)
    // shim: cantidad del Shimmer (0 a 1), semis: su cambio de tono. Va aparte del Feedback: comparten Graves, Brillo y limitador
    void capture (const float* y, float amount, float norm, float shim = 0, float semis = 12)
    {
        if (amount <= 0 && shim <= 0) { sig[0] = sig[1] = 0; env *= 0.99985f; return; }      // apagados: no gastan
        float v[2];
        for (int s = 0; s < 2; ++s)
        {
            const float h = hpA * (hpY[s] + y[s] - hpX[s]); hpX[s] = y[s]; hpY[s] = h;
            l1[s] += lpB * (h - l1[s]); l2[s] += lpB * (l1[s] - l2[s]); v[s] = l2[s];
        }
        float sh[2] {};
        if (shim > 0) { const float r = std::exp2 (semis / 12); for (int s = 0; s < 2; ++s) sh[s] = pitch[s].run (v[s], r); }
        // Difusores que se mueven y un poco de cruce: asi ninguna frecuencia se queda resonando vuelta tras vuelta
        { const float a = v[0], b = v[1]; v[0] = 0.8f * a + 0.2f * b; v[1] = 0.8f * b + 0.2f * a; }
        for (int s = 0; s < 2; ++s) { for (auto& q : ap[s]) v[s] = q.run (v[s], 0.6f, 24); v[s] = shift[s].run (v[s], s ? -1.5f : 1.5f); }      // izquierda sube, derecha baja
        const float p = std::max (std::abs (y[0]), std::abs (y[1]));          // vigila lo que sale
        env = p > env ? p : env * 0.99985f;                               // vuelve en unos 0,2 s
        const float lim = env > 0.35f ? 0.35f / env : 1.0f, g = kMax * amount * norm * lim;
        const float gs = KSHIM * kMax * shim * norm * lim;
        for (int s = 0; s < 2; ++s) sig[s] = g * v[s] + gs * sh[s];
    }
    static constexpr float kMax = 0.97f;      // al 100 %, cada vuelta devuelve casi todo
};

// Turbo (truco del usuario): un delay limpio con mucho feedback delante de la reverb. Cada repeticion pasa una sola vez por la reverb,
// asi que el color no cambia y la cola dura lo que duren las repeticiones. Sin modulacion ni ruido.
// Sale el original mas las repeticiones (la primera a Cantidad, cada una siguiente multiplicada por Feedback)
struct Turbo
{
    static constexpr float kMaxMs = 2000;
    Line l[2]; float d = 2000, g = 0;      // d: retraso actual (se desliza al mover el Tiempo); g: fundido al encender y apagar
    Turbo() { for (auto& q : l) q.make (17); }
    void clear() { for (auto& q : l) q.clear(); }
    void setNow (bool on, float ms) { d = ms * 40; g = on ? 1.0f : 0.0f; clear(); }
    // x: los dos lados, se cambian en su sitio
    void run (float* x, bool on, float ms, float feedback, float amount)
    {
        if (! on && g <= 0) return;
        if (on && g <= 0) clear();                        // al encender desde apagado, sin restos de la vez anterior
        g = on ? std::min (1.0f, g + 1.0f / 400) : std::max (0.0f, g - 1.0f / 400);      // 10 ms
        d += 0.0005f * (std::clamp (ms, 0.1f, kMaxMs) * 40 - d);                         // al mover el Tiempo, se desliza en unos 50 ms (como una cinta)
        for (int s = 0; s < 2; ++s)
        {
            const float y = readFrac (l[s], std::max (1.0f, d) - 1);
            l[s].push (x[s] + feedback * y);
            x[s] += g * amount * y;
        }
    }
    // Lo que tardan las repeticiones en bajar 60 dB, en segundos
    static double seconds (float ms, float feedback) { return feedback <= 0.0001f ? ms * 0.001 : feedback >= 0.9999f ? 1e9 : ms * 0.001 * 3.0 / -std::log10 ((double) feedback); }
};
}
