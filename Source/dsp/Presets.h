#pragma once
// Presets propios de The Hole. Valores inventados para el plugin; los volumenes (output) igualan lo que suena cada uno.
#include "FactoryHalls.h"

namespace hole
{
struct HolePreset { const char* family; const char* name; HallParams p; };

namespace make
{
inline int w (double ms) { return std::clamp ((int) std::lround (ms * 40), 1, 32767); }
// eco por los dos lados: tiempo y nivel de L, tiempo y nivel de R
inline void tap (HallParams& p, int t, double l, double lg, double r, double rg) { p.tap[t][0] = { w (l), (float) lg }; p.tap[t][1] = { w (r), (float) rg }; }
inline HallParams base (int alg, double time, double size, double spread, double high, double presence)
{
    HallParams p; p.algorithm = alg; p.time = (float) time; p.size = (float) size; p.spread = (float) spread; p.rotateHigh = (float) high; p.presence = (float) presence; return p;
}
inline void bass (HallParams& p, double hz, double db) { p.rotateBassHz = (float) hz; p.rotateBassDb = (float) db; }
inline EqParams eq (double bh, double bd, double mh, double md, double q, double th, double td) { return { true, (float) bh, (float) bd, (float) mh, (float) md, (float) q, (float) th, (float) td }; }
inline void post (HallParams& p, EqParams e) { p.eq[0] = p.eq[1] = e; }
inline void pre (HallParams& p, EqParams e) { p.preEq[0] = p.preEq[1] = e; }
inline void level (HallParams& p, double g) { p.output[0] = p.output[1] = (float) g; }
inline void exciter (HallParams& p, int slot, double amount) { p.fx[slot].type = fxExciter; p.fx[slot].v[fExcL] = p.fx[slot].v[fExcR] = (float) amount; }
// barrido: velocidad, recorrido, desde donde, vuelta, directo, efecto L y R (con signos contrarios se abre)
inline void flanger (HallParams& p, int slot, double rate, double depth, double limit, double fb, double dry, double l, double r)
{
    auto& f = p.fx[slot]; f.type = fxFlanger; f.v[fRate] = (float) rate; f.v[fDepth] = (float) depth; f.v[fLimit] = (float) limit; f.v[fFb] = (float) fb; f.v[fInL] = f.v[fInR] = 0.6f; f.v[fDirL] = f.v[fDirR] = (float) dry; f.v[fFxL] = (float) l; f.v[fFxR] = (float) r;
}
inline void phaser (HallParams& p, int slot, double rate, double depth, double limit, double res, double dry, double wet)
{
    auto& f = p.fx[slot]; f.type = fxPhaser; f.v[fRate] = (float) rate; f.v[fDepth] = (float) depth; f.v[fLimit] = (float) limit; f.v[fResL] = f.v[fResR] = (float) res; f.v[fDirL] = f.v[fDirR] = (float) dry; f.v[fFxL] = f.v[fFxR] = (float) wet;
}
inline void pan (HallParams& p, int slot, double rate, double lo, double hi) { auto& f = p.fx[slot]; f.type = fxPan; f.v[fRate] = (float) rate; f.v[fMin] = (float) lo; f.v[fMax] = (float) hi; f.v[fInvL] = f.v[fInvR] = 0; }
inline void gateFx (HallParams& p, int slot, double threshold, double hysteresis, double release) { auto& f = p.fx[slot]; f.type = fxGate; f.v[fTrig] = 2; f.v[fThresh] = (float) threshold; f.v[fHyst] = (float) hysteresis; f.v[fRelease] = (float) release; }
// Gate: duracion de cada lado y del centro, forma, al reves, envolvente en segundos, final
inline void gate (HallParams& p, double l, double r, double c, int form, bool reverse, double env, double center, double release)
{
    const double ms[3] { l, r, c }; for (int i = 0; i < 3; ++i) p.gate.voice[i] = { std::min (16383, w (ms[i])), form, reverse, (float) env };
    p.gate.center[0] = p.gate.center[1] = (float) center; p.gate.release = (float) release;
}
// Doble en serie: todo entra a la 1 en mono, y la 1 alimenta a la 2
inline HallParams serial (int type1, int type2, double send, double out1)
{
    HallParams p; p.algorithm = algDual; p.pan[0] = p.pan[1] = 0.5f; p.reverbLevel[0] = 1; p.reverbLevel[1] = 0;
    p.dual.slot[0].type = type1; p.dual.slot[1].type = type2; p.dual.send[0] = p.dual.send[1] = (float) send; p.dual.out1[0] = p.dual.out1[1] = (float) out1; return p;
}
inline void delay (SlotParams& s, double l, double r, double lg, double rg, double loop, double fb)
{
    s.v[sT1L] = (float) w (l); s.v[sT1R] = (float) w (r); s.v[sL1L] = (float) lg; s.v[sL1R] = (float) rg; s.v[sL2L] = s.v[sL2R] = 0; s.v[sFbT] = (float) std::min (65516, (int) std::lround (loop * 40)); s.v[sFbL] = (float) fb;
}
inline void loopTone (SlotParams& s, double bh, double bd, double th, double td) { s.v[sRbF] = (float) bh; s.v[sRbG] = (float) bd; s.v[sRtF] = (float) th; s.v[sRtG] = (float) td; }
// Muelle: Empuje (1 a 10), duracion en segundos, brillo (-1 a 1). El volumen se iguala para senales flojas (cada numero de Empuje sube unos 3,9 dB)
inline HallParams spring (double drive, double seconds, double tone)
{
    HallParams p; p.algorithm = algSpring; p.spring = { (float) drive, (float) (seconds / 2.7), (float) tone }; p.presence = 1; level (p, std::pow (10.0, -3.9 * (drive - 4) / 20)); return p;
}
inline void plate (SlotParams& s, double time, double size, double spread, double high, double predelay) { s.v[sTime] = (float) time; s.v[sSize] = (float) size; s.v[sSpread] = (float) spread; s.v[sHigh] = (float) high; s.v[sPre1T] = (float) w (predelay); s.v[sPre1L] = 1; s.v[sPre2L] = 0; }
}

inline const std::vector<HolePreset>& holePresets()
{
    using namespace make;
    static const std::vector<HolePreset> all = []
    {
        std::vector<HolePreset> v; HallParams p;
        auto add = [&v] (const char* family, const char* name, const HallParams& q) { v.push_back ({ family, name, q }); };

        // ───── Salas ─────
        const char* f = "Salas";
        p = base (algRoom, 0.65, 0.9, 1.0, 0.55, 0.75); bass (p, 400, 1.0); tap (p, pre1, 7, .62, 8.5, .62); tap (p, er1, 9.3, .38, 11.6, .38); tap (p, er2, 17.2, -.27, 20.4, -.27); tap (p, er2nd, 5.1, .35, 6.4, .35); tap (p, crossEr, 13.7, .24, 15.1, .24); add (f, "Sala de ensayo", p);
        p = base (algRoom, 0.30, 0.5, 0.5, 0.50, 0.70); tap (p, pre1, 2.2, .95, 2.9, .95); tap (p, er1, 4.1, .62, 5.3, .62); tap (p, er2, 8.2, -.40, 9.4, -.40); tap (p, crossEr, 6.6, .32, 7.5, .32); post (p, eq (180, -3, 1000, 0, 1, 6000, 1.5)); add (f, "Cabina de voz", p);
        p = base (algRoom, 0.95, 1.1, 1.4, 0.42, 0.62); bass (p, 320, 1.6); tap (p, pre1, 11, .66, 13, .66); tap (p, er1, 14.2, .30, 17.9, .30); tap (p, er2, 26.3, .22, 23.1, .22); tap (p, er2nd, 8.7, .42, 10.1, .42); post (p, eq (200, 1.0, 420, -2, 0.7, 5000, -1)); add (f, "Salón de madera", p);
        p = base (algRoom, 1.35, 1.3, 0.7, 0.72, 0.92); bass (p, 250, -0.6); tap (p, pre1, 9, .55, 12, .55); tap (p, er1, 13.4, .52, 16.1, -.52); tap (p, er2, 29.7, .36, 34.2, -.36); tap (p, crossEr, 21.5, .30, 24.8, .30); post (p, eq (160, -2, 2200, 1.5, 0.9, 7000, 0)); add (f, "Garaje", p);
        p = base (algRoom, 2.1, 1.5, 1.2, 0.78, 0.95); bass (p, 250, -0.8); tap (p, pre1, 16, .60, 21, .60); tap (p, er1, 11.2, .34, 18.7, .34); tap (p, er2, 37.4, .30, 45.9, .30); tap (p, er2nd, 24.1, .30, 28.8, .30); tap (p, crossEr, 52.3, .24, 60.2, .24); post (p, eq (220, -3, 1000, 0, 1, 8000, 1)); add (f, "Escalera", p);
        p = base (algRoom, 0.55, 1.4, 2.0, 0.60, 0.80); tap (p, pre1, 10, .58, 12, .58); tap (p, er1, 16.1, .30, 19.6, .30); tap (p, er2, 25.4, .24, 30.3, .24); tap (p, er2nd, 7.9, .40, 9.2, .40); add (f, "Estudio grande", p);
        p = base (algRoom, 1.15, 0.6, 0.6, 0.95, 1.0); bass (p, 500, -2.0); tap (p, pre1, 3.5, .60, 4.4, .60); tap (p, er1, 5.2, .42, 6.7, -.42); tap (p, er2, 10.9, .30, 12.8, -.30); post (p, eq (300, -4, 2500, 1.5, 1.4, 9000, 1.5)); add (f, "Baño alicatado", p);
        p = base (algRoom, 1.6, 1.5, 0.5, 0.60, 0.85); bass (p, 300, -0.5); tap (p, pre1, 20, .50, 27, .50); tap (p, er1, 22.3, .46, 33.6, .46); tap (p, er2, 44.9, .34, 56.1, .34); tap (p, crossEr, 67.2, .24, 78.8, .24); tap (p, er2nd, 89.7, .20, 101.3, .20); post (p, eq (200, -2, 900, 1, 0.8, 6000, -1)); add (f, "Pasillo largo", p);

        // ───── Halls ─────
        f = "Halls";
        p = base (algHall, 1.4, 0.7, 0.8, 0.58, 0.78); bass (p, 500, 0.8); tap (p, pre1, 18, .66, 21, .66); tap (p, er1, 22.4, .30, 26.7, .30); tap (p, er2nd, 13.1, .50, 15.8, .50); tap (p, er2, 39.5, .22, 43.2, .22); add (f, "Teatro pequeño", p);
        p = base (algHall, 2.2, 1.0, 1.1, 0.60, 0.82); bass (p, 500, 1.0); tap (p, pre1, 32, .72, 36, .72); tap (p, er1, 28.3, .22, 33.9, .22); tap (p, er2, 47.6, .26, 52.1, .26); tap (p, er2nd, 21.7, .48, 24.9, .48); add (f, "Auditorio", p);
        p = base (algHall, 5.5, 1.4, 1.3, 0.64, 0.82); bass (p, 400, 0.4); tap (p, pre1, 55, .66, 63, .66); tap (p, pre2, 118, .30, 131, .30); tap (p, er2nd, 41.6, .36, 47.3, .36); tap (p, er2, 83.8, .18, 92.4, .18); post (p, eq (160, -2.5, 1000, 0, 1, 6000, 0)); add (f, "Catedral", p);
        p = base (algHall, 3.6, 1.5, 0.7, 0.75, 0.95); bass (p, 250, -0.4); tap (p, pre1, 42, .58, 51, .58); tap (p, er1, 31.2, .42, 46.8, -.42); tap (p, er2, 73.5, .32, 88.1, -.32); tap (p, crossEr, 109.4, .24, 124.7, .24); post (p, eq (180, -3, 1800, 1, 0.8, 8000, 0.5)); add (f, "Nave industrial", p);
        p = base (algHall, 1.8, 0.8, 1.2, 0.48, 0.68); bass (p, 560, 1.4); tap (p, pre1, 24, .76, 27, .76); tap (p, er2nd, 16.9, .55, 19.2, .55); tap (p, er2, 35.7, .18, 40.4, .18); add (f, "Sala de cámara", p);
        p = base (algHall, 2.6, 1.1, 1.0, 0.54, 0.72); bass (p, 630, 1.6); tap (p, pre1, 38, .74, 43, .74); tap (p, crossPre, 64, .26, 71, .26); tap (p, er1, 25.4, .24, 30.8, .24); tap (p, er2nd, 33.6, .44, 37.9, .44); post (p, eq (250, 1, 1000, 0, 1, 4500, -0.5)); add (f, "Ópera", p);
        p = base (algHall, 3.4, 1.2, 1.4, 0.32, 0.45); bass (p, 500, 0.4); tap (p, pre1, 46, .86, 52, .86); tap (p, er2nd, 29.8, .40, 34.1, .40); post (p, eq (140, -1.5, 380, -2, 0.7, 3500, -3)); add (f, "Terciopelo", p);
        p = base (algHall, 2.9, 0.9, 0.9, 0.90, 1.0); bass (p, 315, -1.0); tap (p, pre1, 28, .62, 33, .62); tap (p, er1, 36.4, .28, 41.7, .28); tap (p, er2nd, 19.3, .40, 22.6, .40); post (p, eq (300, -3.5, 1000, 0, 1, 8000, 2.5)); add (f, "Hall de cristal", p);

        // ───── Plates ─────
        f = "Plates";
        p = base (algPlate, 1.8, 1.0, 1.0, 0.80, 1.0); tap (p, pre1, 6, .80, 8, .80); tap (p, er2nd, 3.2, .20, 4.1, .20); post (p, eq (220, -2.5, 1000, 0, 1, 7000, 1)); add (f, "Plancha clara", p);
        p = base (algPlate, 2.3, 1.1, 1.0, 0.62, 0.85); tap (p, pre1, 12, .78, 14, .78); tap (p, pre2nd, 23, .22, 27, .22); post (p, eq (160, -1, 900, 0.8, 0.7, 6000, 0.5)); add (f, "Plancha dorada", p);
        p = base (algPlate, 1.5, 0.9, 1.1, 0.68, 0.90); tap (p, pre1, 42, 1, 46, 1); tap (p, er2nd, 28.4, .24, 33.1, .24); post (p, eq (280, -5, 3200, 1.2, 0.8, 9000, 1)); add (f, "Plancha de voz", p);
        p = base (algPlate, 1.1, 0.7, 0.8, 0.74, 1.0); tap (p, pre1, 2, 1, 3, 1); tap (p, er1, 4.4, .38, 5.6, .38); tap (p, er2, 9.7, -.30, 11.8, -.30); post (p, eq (200, -2, 1600, 1, 0.9, 7000, 0)); add (f, "Plancha de caja", p);
        p = base (algPlate, 2.8, 1.2, 1.2, 0.34, 0.48); tap (p, pre1, 18, .90, 21, .90); tap (p, pre2, 37, .30, 41, .30); post (p, eq (130, -1.5, 350, -1.5, 0.8, 3500, -2)); add (f, "Plancha oscura", p);
        p = base (algPlate, 5.5, 1.3, 1.1, 0.72, 0.92); tap (p, pre1, 25, .66, 29, .66); tap (p, pre2nd, 61, .24, 68, .24); post (p, eq (220, -4, 1000, 0, 1, 7000, 1)); add (f, "Plancha larga", p);
        p = base (algPlate, 0.6, 0.6, 0.7, 0.66, 0.95); tap (p, pre1, 1, 1, 1.6, 1); tap (p, er2nd, 2.2, .45, 3.1, .45); post (p, eq (180, -2, 1000, 0, 1, 6000, 0)); add (f, "Plancha corta", p);
        p = base (algPlate, 2.0, 1.4, 1.5, 0.70, 0.92); tap (p, pre1, 9, .74, 24, .74); tap (p, er3, 15.2, .22, 35.7, -.22); tap (p, er2nd, 6.3, .26, 12.9, -.26); post (p, eq (200, -2, 1000, 0, 1, 7500, 1)); add (f, "Plancha ancha", p);

        // ───── Golpes: gates y baterias ─────
        f = "Golpes";
        p = base (algGate, 2, 1.8, 0.6, 1, 0.95); gate (p, 240, 240, 220, envLinear2, false, 60, .22, 20); tap (p, pre1, 4, 1, 5.5, 1); tap (p, crossPre, 9, .8, 11, .8); post (p, eq (160, 1, 420, -2.5, 0.8, 6000, 1)); add (f, "Caja de estadio", p);
        p = base (algGate, 2, 2.1, 0.9, 1, 0.90); gate (p, 380, 395, 360, envLinear1, true, 0.40, .25, 10); tap (p, pre1, 1, 1, 2.5, 1); tap (p, crossPre, 6, .7, 8, .7); post (p, eq (200, -2, 1000, 0, 1, 6000, 1)); add (f, "Marcha atrás", p);
        p = base (algGate, 2, 1.1, 0.5, 1, 0.85); gate (p, 95, 102, 88, envExp2, false, 0.14, .15, 10); tap (p, pre1, 2, 1, 3, 1); tap (p, crossPre, 5, .6, 6, .6); tap (p, er1, 7.3, .25, 9.1, .25); add (f, "Golpe seco", p);
        p = base (algRoom, 1.9, 1.5, 1.6, 0.58, 0.88); bass (p, 250, 1.0); tap (p, pre1, 8, .72, 10, .72); tap (p, er1, 15.6, .42, 18.3, .42); tap (p, er2, 31.4, .30, 35.8, .30); tap (p, er2nd, 5.8, .46, 7.1, .46); post (p, eq (110, 2.5, 380, -3.5, 0.8, 5500, 1)); add (f, "Tambor gigante", p);
        p = base (algPlate, 2.6, 1.0, 0.9, 0.80, 1.0); tap (p, pre1, 3, 1, 4.2, 1); gateFx (p, 1, 0.04, 0, 60); p.fx[1].v[fAttack] = 2; post (p, eq (170, -1, 500, -2, 0.8, 7000, 1)); add (f, "Plancha cortada", p);
        p = base (algGate, 2, 2.4, 1.2, 1, 1.0); gate (p, 320, 210, 400, envExp1, false, 0.9, .30, 60); tap (p, pre1, 1, .9, 46, .9); tap (p, crossPre, 92, .8, 92, .8); post (p, eq (220, -2, 1000, 0, 1, 8000, 1.5)); add (f, "Trueno partido", p);

        // ───── Gigantes: irreales, enormes y limpios ─────
        f = "Gigantes";
        p = base (algHall, 22, 1.5, 1.2, 0.90, 1.0); bass (p, 250, -0.2); tap (p, pre1, 90, .42, 104, .42); tap (p, pre2, 211, .24, 239, .24); tap (p, er2nd, 63.4, .22, 71.9, .22); post (p, eq (220, -5, 450, -1.5, 0.7, 8000, 1)); add (f, "Horizonte de sucesos", p);
        p = base (algHall, 11, 1.3, 1.0, 0.74, 0.90); bass (p, 250, -0.2); tap (p, pre1, 48, .50, 57, .50); tap (p, er1, 35.8, .20, 44.6, .20); tap (p, er2, 121, .18, 139, .18); tap (p, crossPre, 160, .24, 183, .24); post (p, eq (180, -3.5, 700, 1, 0.8, 6000, -0.5)); add (f, "Cisterna", p);
        p = base (algHall, 14, 1.4, 0.9, 0.95, 1.0); bass (p, 400, -0.4); tap (p, pre1, 70, .42, 82, .42); tap (p, er2, 148, .16, 171, .16); exciter (p, 1, 0.12); post (p, eq (350, -7, 1000, 0, 1, 9000, 1)); add (f, "Caverna helada", p);
        p = base (algHall, 60, 1.5, 1.4, 0.95, 1.0); bass (p, 200, -0.1); tap (p, pre1, 120, .26, 137, .26); tap (p, pre2, 310, .16, 347, .16); post (p, eq (250, -6, 420, -2, 0.7, 7000, 0.5)); add (f, "Vacío", p);
        p = base (algHall, 30, 1.5, 1.5, 0.80, 0.80); bass (p, 200, -0.1); tap (p, pre1, 150, .36, 170, .36); tap (p, pre2, 420, .20, 461, .20); tap (p, crossPre, 260, .20, 291, .20); post (p, eq (150, -4, 350, -2, 0.7, 5000, -1)); add (f, "Planeta hueco", p);
        p = base (algHall, 12, 1.2, 1.2, 0.86, 0.95); bass (p, 250, -0.3); tap (p, pre1, 200, .44, 260, .44); tap (p, er2nd, 320, .20, 390, .20); flanger (p, 1, 0.12, 0.45, 0.9, 0.2, 0.75, .35, -.35); post (p, eq (220, -4.5, 1000, 0, 1, 7000, 1)); add (f, "Marea", p);
        p = base (algPlate, 18, 1.5, 1.3, 0.93, 1.0); tap (p, pre1, 60, .40, 78, .40); tap (p, pre2nd, 190, .18, 226, .18); exciter (p, 0, 0.15); post (p, eq (400, -7, 1000, 0, 1, 9000, 1)); add (f, "Aurora", p);
        p = base (algHall, 26, 1.5, 1.4, 0.50, 0.50); bass (p, 200, -0.1); tap (p, pre1, 110, .46, 126, .46); tap (p, pre2, 280, .26, 314, .26); post (p, eq (100, -3, 300, -3, 0.7, 3000, -2)); add (f, "Abismo", p);
        p = base (algPlate, 13, 1.4, 1.2, 0.84, 0.95); tap (p, pre1, 85, .58, 97, .58); tap (p, pre2, 250, .26, 283, .26); pan (p, 1, 0.1, 0.1, 0.5); post (p, eq (260, -5, 1000, 0, 1, 7500, 1)); add (f, "Órbita", p);
        p = base (algHall, 40, 1.4, 1.5, 0.88, 0.85); bass (p, 250, -0.2); tap (p, pre1, 240, .30, 275, .30); tap (p, pre2, 520, .20, 590, .20); tap (p, crossPre, 700, .14, 780, .14); post (p, eq (280, -6, 600, -1, 0.7, 5500, -1)); add (f, "Niebla eterna", p);

        // ───── Turbo: un delay que alimenta a una plancha ─────
        f = "Turbo";
        p = serial (monoDelay1, monoPlate, 0.70, 0); delay (p.dual.slot[0], 50, 57, 1, 1, 50, 0.80); plate (p.dual.slot[1], 1.2, 1.0, 1.0, 0.80, 2); post (p, eq (200, -3, 1000, 0, 1, 7000, 1)); add (f, "Turbo corto", p);
        p = serial (monoDelay1, monoPlate, 0.35, 0); delay (p.dual.slot[0], 71, 83, 1, 1, 71, 0.985); loopTone (p.dual.slot[0], 120, -0.1, 12000, -0.1); plate (p.dual.slot[1], 2.4, 1.3, 1.2, 0.86, 4); post (p, eq (250, -5, 1000, 0, 1, 7000, 1)); add (f, "Turbo infinito", p);
        p = serial (monoDelay1, monoPlate, 0.50, 0); delay (p.dual.slot[0], 94, 109, 1, 1, 94, 0.90); loopTone (p.dual.slot[0], 150, -0.2, 2500, -1.2); plate (p.dual.slot[1], 2.0, 1.2, 1.2, 0.45, 3); post (p, eq (140, -2, 350, -2, 0.7, 4000, -1)); add (f, "Turbo oscuro", p);
        p = serial (monoDelay1, monoPlate, 0.35, 0.40); delay (p.dual.slot[0], 375, 500, 1, 1, 375, 0.55); loopTone (p.dual.slot[0], 200, -1, 5000, -1.5); plate (p.dual.slot[1], 3.0, 1.1, 1.1, 0.70, 10); post (p, eq (180, -2, 1000, 0, 1, 7000, 0)); add (f, "Eco que se disuelve", p);
        p = serial (monoDelay1, monoPlate, 0.28, 0.45); delay (p.dual.slot[0], 250, 500, 1, 0, 500, 0.60); p.dual.slot[0].v[sL2L] = 0; p.dual.slot[0].v[sT2R] = (float) w (500); p.dual.slot[0].v[sL2R] = 0.8f; loopTone (p.dual.slot[0], 200, -0.8, 6000, -1); plate (p.dual.slot[1], 4.5, 1.4, 1.2, 0.78, 20); post (p, eq (200, -3, 1000, 0, 1, 7000, 0.5)); add (f, "Ping-pong en la nave", p);
        p = serial (monoDelay1, monoPlate, 0.60, 0); delay (p.dual.slot[0], 31, 37, 1, 1, 33, 0.93); p.dual.slot[0].v[sT2L] = (float) w (47); p.dual.slot[0].v[sT2R] = (float) w (43); p.dual.slot[0].v[sL2L] = p.dual.slot[0].v[sL2R] = -0.7f; loopTone (p.dual.slot[0], 150, -0.2, 8000, -0.3); plate (p.dual.slot[1], 3.2, 1.5, 1.5, 0.82, 6); post (p, eq (220, -5, 1000, 0, 1, 7000, 1)); add (f, "Turbo denso", p);

        // ───── Movimiento ─────
        f = "Movimiento";
        p = base (algPlate, 2.6, 1.1, 1.1, 0.78, 1.0); tap (p, pre1, 15, .74, 19, .74); flanger (p, 0, 0.35, 0.35, 0.85, 0.1, 0.8, .55, -.55); post (p, eq (220, -3, 1000, 0, 1, 7000, 1)); add (f, "Coro líquido", p);
        p = base (algHall, 4.2, 1.2, 1.1, 0.80, 0.95); bass (p, 250, -0.3); tap (p, pre1, 35, .66, 41, .66); tap (p, er2nd, 24.6, .30, 28.3, .30); phaser (p, 1, 0.1, 0.55, 0.85, 0.35, 0.65, 0.55); post (p, eq (200, -3, 1000, 0, 1, 7000, 0.5)); add (f, "Fase lunar", p);
        p = base (algHall, 2.4, 1.0, 1.0, 0.70, 0.90); tap (p, pre1, 30, .70, 34, .70); tap (p, er1, 61, .34, 120, .34); tap (p, er2, 183, .24, 241, .24); pan (p, 1, 0.45, 0, 1); post (p, eq (200, -2, 1000, 0, 1, 6500, 0)); add (f, "Péndulo", p);
        p = base (algRoom, 2.4, 1.5, 1.8, 0.82, 1.0); bass (p, 315, -0.6); tap (p, pre1, 22, .56, 29, .56); tap (p, er1, 41.3, .30, 57.8, .30); tap (p, er2, 83.9, .24, 97.2, -.24); flanger (p, 1, 0.22, 0.6, 1.0, 0.3, 0.7, .45, -.45); post (p, eq (260, -4, 1000, 0, 1, 8000, 1.5)); add (f, "Reflejos en el agua", p);
        // Volumen de cada uno, para que al cambiar de preset suenen parecido de fuertes (medido con bateria y acordes)
        static constexpr float levels[] { 0.739f, 1, 0.872f, 0.724f, 0.614f, 1, 0.776f, 0.894f, 0.827f, 0.667f, 0.577f, 0.782f, 0.531f, 0.584f, 0.623f, 0.661f, 0.961f, 0.863f, 1, 0.956f, 0.821f, 0.812f, 1, 0.99f, 0.297f, 0.475f, 0.74f, 0.495f, 0.631f, 0.552f, 0.522f, 0.786f, 0.774f, 0.821f, 0.637f, 0.979f, 0.748f, 0.791f, 0.957f, 0.972f, 0.885f, 0.454f, 0.558f, 1, 1, 0.356f, 0.918f, 0.758f, 0.953f, 0.883f };
        for (size_t i = 0; i < v.size() && i < std::size (levels); ++i) level (v[i].p, levels[i]);

        // ───── Muelles (tipo propio, medido con una unidad de tres muelles por lado) ─────
        f = "Muelles";
        p = spring (4, 2.7, 0); add (f, "Muelle tal cual", p);
        p = spring (2.5, 2.4, 0.15); post (p, eq (200, -2, 1000, 0, 1, 7000, 1)); add (f, "Muelle limpio", p);
        p = spring (7, 2.7, 0); add (f, "Muelle apretado", p);
        p = spring (5, 3.5, -0.5); add (f, "Muelle oscuro", p);
        p = spring (4, 6.0, 0.1); add (f, "Muelle largo", p);
        p = spring (6, 2.7, -0.2); pre (p, eq (300, -6, 1000, 0, 1, 5000, -3)); p.feedback = 0.55f; p.fbLowHz = 220; p.fbHighHz = 3500; add (f, "Muelle dub", p);

        // ───── Oscuros: un poco oscuros, sin que los graves duren mas que los medios (medidos: agudos de -2 a +2 dB frente a los medios;
        //       los normales van de +2 a +6 y los muy oscuros, como Terciopelo, a -3/-4). Volumen igualado con los demas ─────
        f = "Oscuros";
        p = base (algHall, 2.8, 1.1, 1.1, 0.50, 0.72); bass (p, 400, 0); tap (p, pre1, 34, .70, 39, .70); tap (p, er2nd, 22, .40, 26, .40); post (p, eq (180, -2, 1000, 0, 1, 4500, -2)); level (p, 0.841); add (f, "Penumbra", p);
        p = base (algPlate, 2.2, 1.0, 1.0, 0.48, 0.75); tap (p, pre1, 14, 1, 17, 1); post (p, eq (200, -2.5, 900, 2.5, 0.5, 5000, -1.5)); p.move = 0.15f; level (p, 0.944); add (f, "Lana", p);
        p = base (algRoom, 1.3, 1.2, 1.0, 0.45, 0.70); tap (p, pre1, 9, .60, 11, .60); tap (p, er1, 13, .35, 16, .35); tap (p, er2, 27, .25, 31, .25); post (p, eq (200, -3, 1000, 0, 1, 4000, -2.5)); level (p, 0.871); add (f, "Bodega", p);
        p = base (algHall, 1.8, 1.0, 1.0, 0.50, 0.75); tap (p, pre1, 20, .70, 24, .70); p.turbo = true; p.turboMs = 140; p.turboFb = 0.65f; p.turboAmt = 0.8f; post (p, eq (220, -3, 1000, 0, 1, 4500, -2)); level (p, 0.813); add (f, "Brasas", p);
        p = base (algHall, 5.0, 1.3, 1.2, 0.55, 0.80); tap (p, pre1, 45, .60, 52, .60); p.shimmer = 0.35f; p.shimmerSemis = -12; p.feedback = 0.15f; p.fbLowHz = 400; p.fbHighHz = 3500; p.color = 0.4f; bass (p, 300, -0.6); post (p, eq (250, -4, 800, 2, 0.5, 5000, -1.5)); add (f, "Ceniza", p);
        p = spring (4, 3.0, -0.6); p.turbo = true; p.turboMs = 90; p.turboFb = 0.5f; p.turboAmt = 0.7f; post (p, eq (250, -2, 1000, 0, 1, 4500, -2.5)); add (f, "Sótano", p);
        p = base (algHall, 12, 1.4, 1.3, 0.70, 0.85); bass (p, 250, -0.2); tap (p, pre1, 70, .80, 82, .80); p.color = 0.7f; p.move = 0.7f; post (p, eq (250, -3.5, 800, 3, 0.5, 5000, 2)); level (p, 0.638); add (f, "Bruma nocturna", p);
        p = base (algPlate, 4.0, 1.2, 1.1, 0.55, 0.78); tap (p, pre1, 22, 1, 26, 1); p.color = 0.5f; post (p, eq (200, -3, 800, 3, 0.5, 4000, 0.5)); level (p, 0.861); add (f, "Carbón", p);

        // ───── Tadeo: los del usuario, tal cual los hizo (solo el volumen igualado con los demas) ─────
        f = "Tadeo";
        p = HallParams(); p.algorithm = 2; p.time = 4.45f; p.timeScale = 1.49f; p.presence = 1.0f; p.rotateHigh = 0.8f; bass (p, 630.0, 0.0); p.spread = 1.5f; p.size = 1.7f; tap (p, 0, 6.0, 0.8, 8.0, 0.8); tap (p, 5, 3.2, 0.2, 4.1, 0.2); p.turbo = true; p.turboMs = 448.8f; p.turboFb = 0.493f; p.turboAmt = 1.0f; p.color = 0.046f; p.move = 0.0f; p.feedback = 0.216f; p.shimmer = 0.375f; p.shimmerSemis = 3; p.fbLowHz = 150.0; p.fbHighHz = 7000.0; post (p, eq (220.0, -2.5, 1000.0, 0.0, 1.0, 7000.0, 1.0)); pan (p, 1, 0.22, 0.0, 1.0); level (p, 0.573); add (f, "Media noche", p);
        p = HallParams(); p.algorithm = 6; p.time = 14.4f; p.timeScale = 1.0f; p.presence = 1.0f; p.rotateHigh = 0.625f; bass (p, 630.0, 0.6); p.spread = 1.0f; p.size = 1.0f; tap (p, 0, 74.85, 0.5, 74.85, 0.5); tap (p, 3, 46.175, 0.25, 46.175, 0.25); tap (p, 4, 64.575, 0.5, 64.575, 0.5); tap (p, 5, 33.725, 0.75, 33.725, 0.75); p.spring = { 3.4f, 2.3259f, 0.03f, false }; p.turbo = true; p.turboMs = 40.9f; p.turboFb = 0.765f; p.turboAmt = 1.0f; p.color = 0.69f; p.move = 0.69f; p.feedback = 0.0f; p.shimmer = 0.2f; p.shimmerSemis = -12; p.fbLowHz = 150.0; p.fbHighHz = 7000; post (p, eq (500.0, 2.7, 1000.0, 0.0, 1.414, 4000.0, 2.3)); level (p, 0.507); add (f, "Resonador", p);
        p = HallParams(); p.algorithm = 0; p.time = 14.4f; p.timeScale = 1.0f; p.presence = 1.0f; p.rotateHigh = 0.625f; bass (p, 630.0, 0.6); p.spread = 1.0f; p.size = 1.0f; tap (p, 0, 74.85, 0.5, 74.85, 0.5); tap (p, 3, 46.175, 0.25, 46.175, 0.25); tap (p, 4, 64.575, 0.5, 64.575, 0.5); tap (p, 5, 33.725, 0.75, 33.725, 0.75); p.turbo = true; p.turboMs = 1.3f; p.turboFb = 0.625f; p.turboAmt = 1.0f; p.color = 0.69f; p.move = 0.69f; p.feedback = 0.0f; p.shimmer = 0.2f; p.shimmerSemis = -12; p.fbLowHz = 150.0; p.fbHighHz = 7000; p.volume[0] = 0.2399f; post (p, eq (500.0, 2.7, 1000.0, 0.0, 1.414, 4000.0, 2.3)); level (p, 0.295); add (f, "Tensión", p);
        p = HallParams(); p.algorithm = 2; p.time = 2.3f; p.timeScale = 1.0f; p.presence = 0.85f; p.rotateHigh = 0.62f; bass (p, 630.0, 0.0); p.spread = 1.0f; p.size = 1.1f; tap (p, 0, 12.0, 0.78, 14.0, 0.78); tap (p, 8, 23.0, 0.22, 27.0, 0.22); p.color = 0.0f; p.move = 0.0f; p.feedback = 0.224f; p.shimmer = 0.603f; p.shimmerSemis = -4; p.fbLowHz = 150.0; p.fbHighHz = 7000.0; post (p, eq (160.0, -1.0, 900.0, 0.8, 0.7, 6000.0, 0.5)); level (p, 0.736); add (f, "Un pasillo torcido", p);
        return v;
    }();
    return all;
}
}
