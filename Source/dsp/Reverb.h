#pragma once
// Hall a 40 kHz dentro de un proyecto a cualquier frecuencia. Devuelve solo reverb, con el mismo retraso fijo que el hardware (2,807 ms).
// Con la Inversa encendida, todo (original, reverb normal y reverb al reves) sale retrasado lo que dure la subida, y el DAW lo compensa.
#include "Reverse.h"
#include "Resampler.h"

namespace hole
{
class Reverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; step = fs / kRate; swStep = (float) (1.0 / (0.01 * fs));
        down.prepare (fs); up.prepare (kRate);
        make (in, (size_t) std::ceil (fs * 0.02)); make (out, (size_t) (kRevMax * kRate + 3 * kRevBlock + 4096)); make (inv, 8192);
        make (dry, (size_t) std::ceil (fs * (kRevMax + 0.2)) + 8192);
        // lo minimo posible: lo que tardan las dos conversiones a 40 kHz y vuelta (unos 2,34 ms)
        minDelay = down.half / fs + (up.half + 1) / kRate + 0.00003;
        reset();
    }

    void reset()
    {
        for (auto* r : { &in, &out, &inv, &dry }) for (auto& b : r->b) std::fill (b.begin(), b.end(), 0.0f);
        n = 0; m = 0; hall.reset(); delayNow = std::max (minDelay, delayTo); rev.clear(); lag(); fwd = rev.active() ? normalTo : 1.0f;
    }

    // dryL y dryR (opcionales): el original, que sale retrasado igual que la reverb cuando la Inversa esta encendida
    void process (const float* l, const float* r, float* outL, float* outR, int num, float* dryL = nullptr, float* dryR = nullptr)
    {
        for (int i = 0; i < num; ++i, ++n)
        {
            in.b[0][(size_t) (n & in.mask)] = l[i]; in.b[1][(size_t) (n & in.mask)] = r[i];
            if (dryL) { dry.b[0][(size_t) (n & dry.mask)] = dryL[i]; dry.b[1][(size_t) (n & dry.mask)] = dryR[i]; }
            // muestras de 40 kHz que ya tienen todo su contexto
            for (double p = (double) m * step; std::floor (p) + down.half <= (double) n; ++m, p = (double) m * step)
            {
                const float a = down.read (in.b[0], in.mask, p), b = down.read (in.b[1], in.mask, p);
                hall.process (a, b, out.b[0][(size_t) (m & out.mask)], out.b[1][(size_t) (m & out.mask)]);
                if (rev.active()) rev.process (a, b, inv.b[0][(size_t) (m & inv.mask)], inv.b[1][(size_t) (m & inv.mask)]);
                else inv.b[0][(size_t) (m & inv.mask)] = inv.b[1][(size_t) (m & inv.mask)] = 0;
            }
            // Encender, apagar o cambiar la subida mueve el retraso: se calla 10 ms, se cambia y vuelve en otros 10
            const bool hard = inverse ? rev.needsHardSwitch() : rev.active();
            if (hard || closing) { closing = true; sw -= swStep; if (sw <= 0) { sw = 0; if (inverse ? rev.adopt() : (rev.release(), ! rev.active())) { closing = false; lag(); fwd = rev.active() ? normalTo : 1.0f; } } }
            else if (sw < 1) sw = std::min (1.0f, sw + swStep);
            if (rev.active()) fwd += 0.0005f * (normalTo - fwd);
            delayNow += 0.0005 * (std::max (minDelay, delayTo) - delayNow);       // al moverlo, se desliza en unos 40 ms
            const double q = ((double) n / fs - delayNow) * kRate;
            if (dryL && (lagFs > 0 || sw < 1)) { const int64_t d = n - lagFs; dryL[i] = sw * dry.b[0][(size_t) (d & dry.mask)]; dryR[i] = sw * dry.b[1][(size_t) (d & dry.mask)]; }
            const double qf = q - lagW;
            float a = 0, b = 0;
            if (qf >= 0) { a = up.read (out.b[0], out.mask, qf); b = up.read (out.b[1], out.mask, qf); }
            if (rev.active()) { const double qi = qf + rev.latency(); a *= fwd; if (qi >= 0) { a += up.read (inv.b[0], inv.mask, qi); b = fwd * b + up.read (inv.b[1], inv.mask, qi); } else b *= fwd; }
            else if (qf < 0) { outL[i] = outR[i] = 0; continue; }
            // Ancho: lo ultimo de la reverb, con la Inversa incluida. Los lados (lo que es distinto entre L y R), mas o menos fuertes
            widthNow += 0.001f * (widthTo - widthNow); if (std::abs (widthTo - widthNow) < 1e-5f) widthNow = widthTo;
            if (widthNow != 1.0f) { const float mid = 0.5f * (a + b), side = 0.5f * (a - b) * widthNow; a = mid + side; b = mid - side; }
            outL[i] = sw * a; outR[i] = sw * b;
        }
    }

    Hall hall;
    Reverser rev;
    // Retraso de toda la reverb, en segundos (el original no se retrasa)
    void setDelay (double seconds) { delayTo = std::clamp (seconds, 0.0, 0.011); }
    void setDelayNow (double seconds) { setDelay (seconds); delayNow = std::max (minDelay, delayTo); }
    // Inversa: encendida o no, y volumen de la reverb normal mientras lo esta
    void setInverse (bool on, float normalGain) { inverse = on; normalTo = normalGain; }
    // Ancho: 0 mono, 1 tal cual, 2 el doble de lados (propio)
    void setWidth (float w) { widthTo = std::clamp (w, 0.0f, 2.0f); }
    // Al preparar: la Inversa y el Ancho entran ya, sin fundido
    void startNow() { widthNow = widthTo; if (inverse) { if (rev.needsHardSwitch()) rev.adopt(); } else rev.release(); closing = false; sw = 1; lag(); fwd = rev.active() ? normalTo : 1.0f; }
    // Lo que el plugin debe decir al DAW, en muestras del proyecto
    int latencySamples() const { return latencyOut.load(); }
    static int latencyFor (float seconds, double fs) { return (int) std::ceil ((double) (swellSamples (seconds) - 1 + 2 * kRevBlock) / kRate * fs - 1e-9); }

private:
    struct Ring { std::vector<float> b[2]; int64_t mask = 0; };
    static void make (Ring& r, size_t min) { size_t s = 1; while (s < min) s <<= 1; for (auto& b : r.b) b.assign (s, 0.0f); r.mask = (int64_t) s - 1; }
    void lag()
    {
        if (! rev.active()) { lagFs = 0; lagW = 0; latencyOut = 0; return; }
        lagFs = (int64_t) std::ceil ((double) rev.latency() / kRate * fs - 1e-9); lagW = (double) lagFs / fs * kRate; latencyOut = (int) lagFs;
    }
    double fs = 48000, step = 1.2, minDelay = 0.00235, delayTo = kMachineDelay, delayNow = kMachineDelay, lagW = 0;
    Kernel down, up;
    Ring in, out, inv, dry;
    int64_t n = 0, m = 0, lagFs = 0;
    std::atomic<int> latencyOut { 0 };
    bool inverse = false, closing = false;
    float widthNow = 1, widthTo = 1;
    float sw = 1, fwd = 1, normalTo = 1, swStep = 1.0f / 480;      // swStep: 10 ms
};
}
