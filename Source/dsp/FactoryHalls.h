#pragma once
// Los tres halls medidos, con los valores que tienen en el hardware.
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
    b.eq[0] = b.eq[1] = { true, 500, 2.7f, 1000, 0, 1.414f, 4000, 2.3f };
    HallParams l; for (int s = 0; s < 2; ++s) l.tap[pre1][s] = { 1000, 0.875f };
    l.time = 2.4f; l.rotateHigh = 0.5f; l.rotateBassHz = 630; l.rotateBassDb = 2.0f; l.presence = 0.8008f;
    HallParams c; for (int s = 0; s < 2; ++s) { c.tap[pre1][s] = { 400, 0.625f }; c.tap[crossPre][s] = { 2223, 0.25f }; }
    c.time = 2.0f; c.rotateHigh = 0.59375f; c.rotateBassHz = 630; c.rotateBassDb = 2.0f; c.presence = 0.8008f;
    return { { "Brilliant Hall", b }, { "Standard Large Hall", l }, { "Classical Concert Hall", c } };
}
}
