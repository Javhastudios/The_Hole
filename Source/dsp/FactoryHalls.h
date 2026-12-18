#pragma once
// Los tres halls medidos. Brilliant Hall: valores del manual de servicio. Los otros dos, deducidos de las grabaciones.
#include "Hall.h"
namespace hole
{
struct NamedHall { const char* name; HallParams p; };
inline std::vector<NamedHall> factoryHalls()
{
    HallParams b;
    for (int s = 0; s < 2; ++s)
    {
        b.tap[pre1][s] = { 2994, 0.5f }; b.tap[er1][s] = { 1847, 0.25f }; b.tap[er2][s] = { 2583, 0.5f }; b.tap[er2nd][s] = { 1349, 0.75f };
    }
    b.time = 2.0f; b.rotateHigh = 0.625f; b.rotateBassHz = 630; b.rotateBassDb = 0.6f;
    b.eq = { true, 500, 2.7f, 1000, 0, 1.414f, 4000, 2.3f };
    HallParams l; for (int s = 0; s < 2; ++s) l.tap[pre1][s] = { 999, 0.75f };
    l.time = 3.0f; l.rotateHigh = 0.488f; l.rotateBassHz = 630; l.rotateBassDb = 2.3f; l.presence = 0.8f;
    HallParams c; for (int s = 0; s < 2; ++s) { c.tap[pre1][s] = { 399, 0.5f }; c.tap[pre2][s] = { 2222, 0.2f }; }
    c.time = 2.35f; c.rotateHigh = 0.573f; c.rotateBassHz = 600; c.rotateBassDb = 2.3f; c.presence = 0.8f;
    return { { "Brilliant Hall", b }, { "Standard Large Hall", l }, { "Classical Concert Hall", c } };
}
}
