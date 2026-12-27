#pragma once
// Modelo de la linea de tiempo. C++ puro (sin JUCE).
#include <algorithm>
#include <array>
#include <cmath>

namespace vm
{
constexpr int kNumFx = 6;
constexpr int kMaxRegions = 128;
constexpr int kBarsInLoop = 4;

enum Fx { Throw = 0, Reverse, Stutter, Tape, Demon, Doubler };
enum Shape { Linear = 0, Exponential, SCurve };

// start/end: posicion normalizada [0,1] dentro de los 4 compases.
// fadeIn/fadeOut: fraccion de la longitud de la region.
struct Region
{
    int fx = 0;
    float start = 0.0f, end = 0.0f, fadeIn = 0.0f, fadeOut = 0.0f;
};

struct RegionSet
{
    std::array<Region, kMaxRegions> items {};
    int count = 0;

    bool add (const Region& r)
    {
        if (count >= kMaxRegions) return false;
        items[(size_t) count++] = r;
        return true;
    }
    void remove (int i)
    {
        if (i < 0 || i >= count) return;
        for (int k = i; k < count - 1; ++k) items[(size_t) k] = items[(size_t) k + 1];
        --count;
    }
    int countFor (int fx) const
    {
        int n = 0;
        for (int i = 0; i < count; ++i) n += items[(size_t) i].fx == fx ? 1 : 0;
        return n;
    }
};

inline float shapeCurve (float x, int shape)
{
    x = std::min (1.0f, std::max (0.0f, x));
    if (shape == Exponential) return x * x;
    if (shape == SCurve)      return x * x * (3.0f - 2.0f * x);
    return x;
}

inline float regionGain (const Region& r, float pos, int shape)
{
    const float len = r.end - r.start;
    if (len <= 0.0f || pos < r.start || pos >= r.end) return 0.0f;
    const float t = (pos - r.start) / len;
    float g = 1.0f;
    if (r.fadeIn > 0.0f && t < r.fadeIn)          g = shapeCurve (t / r.fadeIn, shape);
    if (r.fadeOut > 0.0f && t > 1.0f - r.fadeOut) g = std::min (g, shapeCurve ((1.0f - t) / r.fadeOut, shape));
    return g;
}
} // namespace vm
