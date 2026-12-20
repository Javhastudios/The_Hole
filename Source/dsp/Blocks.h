#pragma once
// Piezas sueltas: filtros y linea de retraso. Todo a 40 kHz.
#include <algorithm>
#include <cmath>
#include <vector>

namespace hole
{
// Filtro de primer orden
struct First
{
    float b0 = 1, b1 = 0, a1 = 0, z = 0;
    float run (float x) { const float y = b0 * x + z; z = b1 * x - a1 * y; return y; }
    // Para los graves de cada vuelta de la cola: los calibra Hall
    void lowShelf (double hz, double db, double gain = 1)
    {
        const double g = std::pow (10.0, db / 20), k = std::tan (3.14159265358979 * std::min (hz, 19000.0) / 40000);
        b0 = (float) (gain * (1 + g * k) / (1 + k)); b1 = (float) (gain * (g * k - 1) / (1 + k)); a1 = (float) ((k - 1) / (1 + k));
    }
    // Shelving del ecualizador: subir y bajar son curvas inversas (medido a +10, -8,8, -6 y +6 dB)
    void bass (double hz, double db)
    {
        const double g = std::pow (10.0, db / 20), k = std::tan (3.14159265358979 * std::min (hz, 19000.0) / 40000), p = g > 1 ? k / g : k, n = 1 + p, q = g > 1 ? k : k * g;
        b0 = (float) ((1 + q) / n); b1 = (float) ((q - 1) / n); a1 = (float) ((p - 1) / n);
    }
    void treble (double hz, double db)
    {
        const double g = std::pow (10.0, db / 20), k = std::tan (3.14159265358979 * std::min (hz, 19000.0) / 40000), p = g > 1 ? k * g : k, n = 1 + p, q = g > 1 ? k : k / g;
        b0 = (float) (g * (1 + q) / n); b1 = (float) (g * (q - 1) / n); a1 = (float) ((p - 1) / n);
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void peak (double hz, double db, double q)
    {
        // Subir y bajar son inversos; Q es el ancho al subir (medido a -12 dB con dos Q distintas)
        const double G = std::pow (10.0, db / 20), w = 2 * 3.14159265358979 * std::min (hz, 19000.0) / 40000, al = std::sin (w) / (2 * q), c = std::cos (w);
        const double u = G > 1 ? al * G : al, d = G > 1 ? al : al / G, n = 1 + d;
        b0 = (float) ((1 + u) / n); b1 = (float) (-2 * c / n); b2 = (float) ((1 - u) / n); a1 = b1; a2 = (float) ((1 - d) / n);
    }
};

struct Line
{
    std::vector<float> b; int mask = 0, w = 0;
    void make (int bits) { b.assign ((size_t) 1 << bits, 0.0f); mask = (1 << bits) - 1; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void push (float v) { w = (w + 1) & mask; b[(size_t) w] = v; }
    float at (int d) const { return b[(size_t) ((w - d) & mask)]; }
};
}
