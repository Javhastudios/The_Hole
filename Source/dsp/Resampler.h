#pragma once
// Paso de la frecuencia del proyecto a 40 kHz y vuelta. Sinc con ventana de Kaiser, corte en 20 kHz.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace hole
{
constexpr double kRate = 40000.0;        // el hardware trabaja a 40 kHz
constexpr double kHalf = 0.00115;        // media longitud del filtro, en segundos
constexpr double kMachineDelay = 0.002807; // retraso medido en el hardware (convertidores); se puede cambiar de 2,4 a 11 ms

class Kernel
{
public:
    // fs: frecuencia de las muestras que se leen. El filtro corta siempre en 20 kHz.
    void prepare (double fs)
    {
        half = (int) std::ceil (kHalf * fs);
        taps = 2 * half;
        table.assign ((size_t) ((phases + 1) * taps), 0.0f);
        const double fc = std::min (1.0, kRate / fs);   // relativo a Nyquist de fs
        for (int p = 0; p <= phases; ++p)
        {
            const double frac = (double) p / phases;
            double sum = 0;
            std::vector<double> h ((size_t) taps);
            for (int i = 0; i < taps; ++i)
            {
                const double t = (double) (i - half + 1) - frac;   // distancia a la muestra i
                const double r = t / half;
                const double w = std::abs (r) >= 1 ? 0.0 : bessel (8.0 * std::sqrt (1 - r * r)) / bessel (8.0);
                const double a = M_PI_ * fc * t;
                h[(size_t) i] = (std::abs (a) < 1e-9 ? 1.0 : std::sin (a) / a) * fc * w;
                sum += h[(size_t) i];
            }
            for (int i = 0; i < taps; ++i) table[(size_t) (p * taps + i)] = (float) (h[(size_t) i] / sum);
        }
    }

    // buf: anillo (mask). pos: posicion exacta (en muestras) que se quiere leer
    float read (const std::vector<float>& buf, int64_t mask, double pos) const
    {
        const int64_t base = (int64_t) std::floor (pos);
        const double f = (pos - (double) base) * phases;
        const int p = (int) f;
        const float u = (float) (f - p);
        const float* a = &table[(size_t) (p * taps)];
        const float* b = a + taps;
        float s = 0;
        int64_t j = base - half + 1;
        for (int i = 0; i < taps; ++i, ++j)
            s += buf[(size_t) (j & mask)] * (a[i] + u * (b[i] - a[i]));
        return s;
    }

    int half = 0, taps = 0;

private:
    static constexpr int phases = 256;
    static constexpr double M_PI_ = 3.14159265358979323846;
    static double bessel (double x)
    {
        double s = 1, t = 1;
        for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; }
        return s;
    }
    std::vector<float> table;
};
}
