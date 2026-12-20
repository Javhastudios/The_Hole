#pragma once
// Hall a 40 kHz dentro de un proyecto a cualquier frecuencia. Devuelve solo reverb, con el mismo retraso fijo que el hardware (2,807 ms).
#include "Hall.h"
#include "Resampler.h"

namespace hole
{
class Reverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; step = fs / kRate;
        down.prepare (fs); up.prepare (kRate);
        make (in, (size_t) std::ceil (fs * 0.02)); make (out, 2048);
        // lo minimo posible: lo que tardan las dos conversiones a 40 kHz y vuelta (unos 2,34 ms)
        minDelay = down.half / fs + (up.half + 1) / kRate + 0.00003;
        reset();
    }

    void reset()
    {
        for (auto& b : in.b) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : out.b) std::fill (b.begin(), b.end(), 0.0f);
        n = 0; m = 0; hall.reset(); delayNow = std::max (minDelay, delayTo);
    }

    void process (const float* l, const float* r, float* outL, float* outR, int num)
    {
        for (int i = 0; i < num; ++i, ++n)
        {
            in.b[0][(size_t) (n & in.mask)] = l[i]; in.b[1][(size_t) (n & in.mask)] = r[i];
            // muestras de 40 kHz que ya tienen todo su contexto
            for (double p = (double) m * step; std::floor (p) + down.half <= (double) n; ++m, p = (double) m * step)
                hall.process (down.read (in.b[0], in.mask, p), down.read (in.b[1], in.mask, p),
                              out.b[0][(size_t) (m & out.mask)], out.b[1][(size_t) (m & out.mask)]);
            delayNow += 0.0005 * (std::max (minDelay, delayTo) - delayNow);       // al moverlo, se desliza en unos 40 ms
            const double q = ((double) n / fs - delayNow) * kRate;
            if (q < 0) { outL[i] = outR[i] = 0; continue; }
            outL[i] = up.read (out.b[0], out.mask, q); outR[i] = up.read (out.b[1], out.mask, q);
        }
    }

    Hall hall;
    // Retraso de toda la reverb, en segundos (el original no se retrasa)
    void setDelay (double seconds) { delayTo = std::clamp (seconds, 0.0, 0.011); }
    void setDelayNow (double seconds) { setDelay (seconds); delayNow = std::max (minDelay, delayTo); }

private:
    struct Ring { std::vector<float> b[2]; int64_t mask = 0; };
    static void make (Ring& r, size_t min) { size_t s = 1; while (s < min) s <<= 1; for (auto& b : r.b) b.assign (s, 0.0f); r.mask = (int64_t) s - 1; }
    double fs = 48000, step = 1.2, minDelay = 0.00235, delayTo = kMachineDelay, delayNow = kMachineDelay;
    Kernel down, up;
    Ring in, out;
    int64_t n = 0, m = 0;
};
}
