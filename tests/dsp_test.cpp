#include <cstdio>
#include <cstdlib>
#include "../Source/Dsp.h"

int main()
{
    const float mains[vm::kNumFx] = { 1.0f, 0.5f, 0.25f, 1.0f, -12.0f, 18.0f };
    int failures = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int fx = 0; fx < vm::kNumFx; ++fx)
            for (int mode = 0; mode < 5; ++mode)
            {
                vm::Engine e;
                e.prepare (sr);
                vm::RegionSet rs;
                rs.add ({ fx, 0.25f, 0.75f, 0.0f, 0.0f });
                vm::EngineParams p;
                for (int i = 0; i < vm::kNumFx; ++i) { p.fx[(size_t) i].main = mains[i]; p.fx[(size_t) i].mode = mode; }
                const int n = (int) (sr * 2.0); // bucle de 4 beats a 120 BPM
                float peak = 0.0f, diff = 0.0f, dry = 0.0f;
                bool bad = false;
                for (int k = 0; k < n; ++k)
                {
                    const float v = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 220.0 * k / sr);
                    const auto o = e.process ({ v, v }, rs, p, { true, (float) k / (float) n });
                    if (! std::isfinite (o.l) || ! std::isfinite (o.r)) bad = true;
                    peak = std::max (peak, std::max (std::abs (o.l), std::abs (o.r)));
                    if (k < n / 5) dry = std::max (dry, std::abs (o.l - v));
                    if (k > n / 4) diff = std::max (diff, std::abs (o.l - v));
                }
                const bool ok = ! bad && peak < 2.0f && dry < 1.0e-6f && diff > 0.02f;
                if (! ok) { ++failures; std::printf ("FAIL sr=%.0f fx=%d mode=%d peak=%f dry=%f diff=%f\n", sr, fx, mode, peak, dry, diff); }
            }
    std::printf ("%d fallos en %d casos\n", failures, 4 * vm::kNumFx * 5);
    return failures == 0 ? 0 : 1;
}
