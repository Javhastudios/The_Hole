#pragma once
// Inversa (propia; el hardware no la tiene): la reverb que haya puesta, dada la vuelta. La cola crece ANTES del golpe y acaba en el,
// como el truco de estudio de dar la vuelta a la voz, ponerle reverb y volver a darle la vuelta.
// Como se hace: se graba lo que contesta la reverb a un golpe en cada lado (una copia aparte, sin efectos de antes ni de despues),
// se le da la vuelta y se aplica por convolucion. Para que la cola pueda sonar antes que la voz, todo sale retrasado lo que dure la
// subida, y el plugin se lo dice al DAW, que lo compensa. Todo a 40 kHz.
#include "Hall.h"
#include <atomic>
#include <chrono>
#include <complex>
#include <memory>

namespace hole
{
using cpx = std::complex<float>;

// FFT compleja de potencia de dos, en su sitio
class Fft
{
public:
    void make (int size)
    {
        n = size; bits = 0; while ((1 << bits) < n) ++bits;
        rev.assign ((size_t) n, 0); for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
        tw.resize ((size_t) n / 2); for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0, -2 * 3.14159265358979323846 * i / n);
    }
    void run (cpx* x, bool inverse) const
    {
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, stride = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const cpx w = inverse ? std::conj (tw[(size_t) (k * stride)]) : tw[(size_t) (k * stride)];
                    const cpx a = x[i + k], b = x[i + k + half] * w;
                    x[i + k] = a + b; x[i + k + half] = a - b;
                }
        }
    }
    int size() const { return n; }
private:
    int n = 0, bits = 0; std::vector<int> rev; std::vector<cpx> tw;
};

constexpr int kRevBlock = 2048;                       // trozos de 51,2 ms
constexpr int kRevBins = kRevBlock + 1;
constexpr float kRevMin = 0.5f, kRevMax = 4.0f;       // subida, en segundos
constexpr int kRevMaxParts = (int) (kRevMax * 40000 / kRevBlock) + 2;
constexpr float kRevFade = 0.3f;                      // el principio de la subida entra suave: el 30 % del tiempo

// La reverb dada la vuelta, troceada y lista para la convolucion. Caminos: 0 L a L, 1 L a R, 2 R a L, 3 R a R
struct ReverseSet
{
    int swell = 0, parts = 0;                         // subida, en muestras a 40 kHz
    std::vector<cpx> h;                               // [camino][trozo][frecuencia]
    const cpx* at (int path, int part) const { return &h[((size_t) path * (size_t) parts + (size_t) part) * kRevBins]; }
    int latency() const { return swell - 1 + 2 * kRevBlock; }      // muestras a 40 kHz: la respuesta al reves acaba en la posicion swell - 1
};

// Lo que tarda la subida: se redondea a 40 kHz
inline int swellSamples (float seconds) { return (int) std::lround (std::clamp (seconds, kRevMin, kRevMax) * 40000.0f); }

// Graba la reverb con un golpe en cada lado, le da la vuelta y la trocea. Pesado: fuera del hilo del audio
// Difuminar: la respuesta pasa por una cadena de pasa-todos (cada lado la suya) antes de darle la vuelta. No cambia el color ni la energia,
// pero cada eco suelto se convierte en muchos pegados: la subida es una nube, sin copias del sonido que se distingan
struct Blur
{
    static constexpr int kN = 8;
    static constexpr int kD[2][kN] { { 151, 263, 457, 719, 1063, 1559, 2111, 2909 }, { 167, 281, 443, 743, 1097, 1601, 2153, 2861 } };
    static void run (std::vector<float>& x, int side)
    {
        constexpr float g = 0.62f;
        for (int k = 0; k < kN; ++k)
        {
            const int d = kD[side][k]; std::vector<float> y (x.size());
            for (size_t n = 0; n < x.size(); ++n) { const float xd = n >= (size_t) d ? x[n - (size_t) d] : 0.0f, yd = n >= (size_t) d ? y[n - (size_t) d] : 0.0f; y[n] = -g * x[n] + xd + g * yd; }
            x.swap (y);
        }
    }
};

inline std::unique_ptr<ReverseSet> buildReverse (HallParams p, float seconds, bool blur = false)
{
    p.freeze = false;                                  // Freeze cierra la entrada: no contestaria nada
    p.fx[0].type = p.fx[1].type = fxNone;              // los efectos de antes y de despues no son lineales (gate, autopan): se quedan fuera
    auto s = std::make_unique<ReverseSet>();
    s->swell = swellSamples (seconds); s->parts = (s->swell + kRevBlock - 1) / kRevBlock;
    s->h.assign ((size_t) 4 * (size_t) s->parts * kRevBins, cpx());
    const int N = s->parts * kRevBlock; constexpr float A = 0.01f;      // golpe flojo, para que el Muelle no sature
    std::vector<float> y[2]; for (auto& v : y) v.assign ((size_t) N, 0.0f);
    Fft fft; fft.make (2 * kRevBlock); std::vector<cpx> z ((size_t) (2 * kRevBlock));
    auto hall = std::make_unique<Hall>();
    for (int from = 0; from < 2; ++from)
    {
        hall->reset(); hall->setNow (p);
        for (auto& v : y) std::fill (v.begin(), v.end(), 0.0f);
        std::vector<float> h[2]; for (auto& v : h) v.assign ((size_t) s->swell, 0.0f);
        for (int t = 0; t < s->swell; ++t) { float o[2]; hall->process (t == 0 && from == 0 ? A : 0.0f, t == 0 && from == 1 ? A : 0.0f, o[0], o[1]); h[0][(size_t) t] = o[0] / A; h[1][(size_t) t] = o[1] / A; }
        if (blur) for (int c = 0; c < 2; ++c) Blur::run (h[c], c);
        // al reves: la muestra t de la respuesta va a la posicion swell - 1 - t
        for (int t = 0; t < s->swell; ++t)
        {
            const float u = (float) t / (float) s->swell, w = u < 1 - kRevFade ? 1.0f : std::pow (std::cos (1.5707963f * (u - (1 - kRevFade)) / kRevFade), 2.0f);
            for (int c = 0; c < 2; ++c) y[c][(size_t) (s->swell - 1 - t)] = h[c][(size_t) t] * w;
        }
        // los dos lados de salida en una sola FFT: L en la parte real y R en la imaginaria
        for (int j = 0; j < s->parts; ++j)
        {
            std::fill (z.begin(), z.end(), cpx());
            for (int k = 0; k < kRevBlock; ++k) z[(size_t) k] = cpx (y[0][(size_t) (j * kRevBlock + k)], y[1][(size_t) (j * kRevBlock + k)]);
            fft.run (z.data(), false);
            const int M = 2 * kRevBlock;
            cpx* hl = &s->h[(((size_t) (from * 2) * (size_t) s->parts) + (size_t) j) * kRevBins];
            cpx* hr = &s->h[(((size_t) (from * 2 + 1) * (size_t) s->parts) + (size_t) j) * kRevBins];
            for (int k = 0; k <= kRevBlock; ++k)
            {
                const cpx a = z[(size_t) k], b = std::conj (z[(size_t) ((M - k) % M)]);
                hl[k] = 0.5f * (a + b); hr[k] = cpx (0, -0.5f) * (a - b);
            }
        }
    }
    return s;
}

// Convolucion por trozos, con el trabajo repartido muestra a muestra para no dar tirones. Retraso propio: dos trozos (102,4 ms).
// Los juegos nuevos llegan de otro hilo (offer); los que se dejan de usar se guardan para que ese hilo los borre (collect)
class Reverser
{
public:
    Reverser()
    {
        fft.make (2 * kRevBlock);
        for (int c = 0; c < 2; ++c) { inNow[c].assign (kRevBlock, 0); inPrev[c].assign (kRevBlock, 0); ob[c].assign (kRevBlock, 0); for (auto& a : acc[c]) a.assign (kRevBins, cpx()); hist[c].assign ((size_t) kRevMaxParts * kRevBins, cpx()); }
        z.assign ((size_t) (2 * kRevBlock), cpx()); z2 = z;
    }
    ~Reverser() { delete cur; delete next; delete pending.load(); for (auto& r : retired) delete r.load(); for (auto& g : grave) delete g.first; }

    // Desde el hilo que calcula (uno solo a la vez): deja un juego nuevo, quita el que esperaba o borra los viejos.
    // Lo que esperaba y no se llego a usar se borra medio segundo despues: el audio puede estar mirandolo justo en ese momento
    void offer (std::unique_ptr<ReverseSet> s) { bury (pending.exchange (s.release())); collect(); }
    void drop() { bury (pending.exchange (nullptr)); collect(); }
    void collect()
    {
        for (auto& r : retired) delete r.exchange (nullptr);
        const auto now = std::chrono::steady_clock::now();
        for (size_t i = 0; i < grave.size();) if (now - grave[i].second > std::chrono::milliseconds (500)) { delete grave[i].first; grave[i] = grave.back(); grave.pop_back(); } else ++i;
    }

    // Desde el audio
    bool active() const { return cur != nullptr; }
    int latency() const { return cur ? cur->latency() : 0; }
    // Hay un juego nuevo con otra subida (o no habia ninguno): hay que cambiar el retraso
    bool needsHardSwitch() const { const auto* p = pending.load(); return p != nullptr && (cur == nullptr || p->swell != cur->swell); }
    bool adopt()        // con el sonido ya en silencio
    {
        if (! freeSlot()) return false;
        auto* p = pending.exchange (nullptr); if (p == nullptr) return false;
        retire (cur); if (next) { retire (next); next = nullptr; } cur = p; clear(); return true;
    }
    void release() { if (cur && freeSlot()) { retire (cur); cur = nullptr; if (next) { retire (next); next = nullptr; } clear(); } }

    void clear()
    {
        for (int c = 0; c < 2; ++c) { std::fill (inNow[c].begin(), inNow[c].end(), 0.0f); std::fill (inPrev[c].begin(), inPrev[c].end(), 0.0f); std::fill (ob[c].begin(), ob[c].end(), 0.0f); for (auto& a : acc[c]) std::fill (a.begin(), a.end(), cpx()); std::fill (hist[c].begin(), hist[c].end(), cpx()); }
        pos = 0; newest = 0; rowsDone = 0;
    }

    void process (float l, float r, float& outL, float& outR)
    {
        inNow[0][(size_t) pos] = l; inNow[1][(size_t) pos] = r;
        outL = ob[0][(size_t) pos]; outR = ob[1][(size_t) pos];
        // un trozo de las multiplicaciones en cada muestra
        const int rows = cur ? 2 * cur->parts * (next ? 2 : 1) : 0, upto = (int) ((int64_t) (pos + 1) * rows / kRevBlock);
        for (; rowsDone < upto; ++rowsDone) row (rowsDone);
        if (++pos == kRevBlock) endBlock();
    }

private:
    // Una fila: un lado de entrada por un trozo, sumado a los dos lados de salida
    void row (int k)
    {
        const int per = 2 * cur->parts; const bool second = k >= per; const ReverseSet* s = second ? next : cur; if (second) k -= per;
        const int ch = k / cur->parts, j = k % cur->parts;
        if (j >= s->parts) return;
        const cpx* x = &hist[ch][(size_t) ((newest - j + kRevMaxParts) % kRevMaxParts) * kRevBins];
        const cpx* h0 = s->at (ch * 2, j); const cpx* h1 = s->at (ch * 2 + 1, j);
        cpx* a0 = acc[0][second ? 1 : 0].data(); cpx* a1 = acc[1][second ? 1 : 0].data();
        for (int b = 0; b < kRevBins; ++b) { a0[b] += x[b] * h0[b]; a1[b] += x[b] * h1[b]; }
    }

    void endBlock()
    {
        pos = 0;
        // 1. Lo sumado durante este trozo sale en el siguiente
        const int rows = cur ? 2 * cur->parts * (next ? 2 : 1) : 0;
        for (; rowsDone < rows; ++rowsDone) row (rowsDone);
        rowsDone = 0;
        if (cur)
        {
            spectrum (0, z); fft.run (z.data(), true);
            const float k = 1.0f / (2 * kRevBlock);
            if (next)
            {
                spectrum (1, z2); fft.run (z2.data(), true);
                for (int i = 0; i < kRevBlock; ++i)
                {
                    const float w = (float) i / kRevBlock; const cpx a = z[(size_t) (kRevBlock + i)], b = z2[(size_t) (kRevBlock + i)];
                    ob[0][(size_t) i] = k * ((1 - w) * a.real() + w * b.real()); ob[1][(size_t) i] = k * ((1 - w) * a.imag() + w * b.imag());
                }
                // el juego viejo, al cajon; el nuevo pasa a mandar
                retire (cur); cur = next; next = nullptr;
            }
            else for (int i = 0; i < kRevBlock; ++i) { ob[0][(size_t) i] = k * z[(size_t) (kRevBlock + i)].real(); ob[1][(size_t) i] = k * z[(size_t) (kRevBlock + i)].imag(); }
        }
        for (int c = 0; c < 2; ++c) for (auto& a : acc[c]) std::fill (a.begin(), a.end(), cpx());
        // 2. Espectro de los dos ultimos trozos de entrada (L real, R imaginaria), a la historia
        for (int i = 0; i < kRevBlock; ++i) { z[(size_t) i] = cpx (inPrev[0][(size_t) i], inPrev[1][(size_t) i]); z[(size_t) (kRevBlock + i)] = cpx (inNow[0][(size_t) i], inNow[1][(size_t) i]); }
        fft.run (z.data(), false);
        newest = (newest + 1) % kRevMaxParts;
        cpx* xl = &hist[0][(size_t) newest * kRevBins]; cpx* xr = &hist[1][(size_t) newest * kRevBins]; const int M = 2 * kRevBlock;
        for (int k = 0; k <= kRevBlock; ++k) { const cpx a = z[(size_t) k], b = std::conj (z[(size_t) ((M - k) % M)]); xl[k] = 0.5f * (a + b); xr[k] = cpx (0, -0.5f) * (a - b); }
        for (int c = 0; c < 2; ++c) std::swap (inPrev[c], inNow[c]);
        // 3. Un juego nuevo con la misma subida entra con un fundido de un trozo
        if (cur && ! next && freeSlot())
            if (auto* p = pending.load(); p != nullptr && p->swell == cur->swell) next = pending.exchange (nullptr);
    }

    // Suma de los dos lados (Hermitica) para una sola FFT inversa: L real, R imaginaria
    void spectrum (int which, std::vector<cpx>& out) const
    {
        const cpx* l = acc[0][(size_t) which].data(); const cpx* r = acc[1][(size_t) which].data(); const int M = 2 * kRevBlock; const cpx i1 (0, 1);
        for (int k = 0; k <= kRevBlock; ++k) out[(size_t) k] = l[k] + i1 * r[k];
        for (int k = kRevBlock + 1; k < M; ++k) out[(size_t) k] = std::conj (l[M - k]) + i1 * std::conj (r[M - k]);
    }

    bool freeSlot() const { int n = 0; for (auto& r : retired) if (r.load() == nullptr) ++n; return n >= 2; }
    void retire (ReverseSet* s) { if (s == nullptr) return; for (auto& r : retired) if (r.load() == nullptr) { r.store (s); return; } }

    void bury (ReverseSet* s) { if (s) grave.push_back ({ s, std::chrono::steady_clock::now() }); }
    std::vector<std::pair<ReverseSet*, std::chrono::steady_clock::time_point>> grave;
    Fft fft;
    ReverseSet* cur = nullptr; ReverseSet* next = nullptr;
    std::atomic<ReverseSet*> pending { nullptr };
    std::atomic<ReverseSet*> retired[6] {};
    std::vector<float> inNow[2], inPrev[2], ob[2];
    std::vector<cpx> acc[2][2], hist[2], z, z2;
    int pos = 0, newest = 0, rowsDone = 0;
};
}
