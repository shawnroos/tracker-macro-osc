// Exercise the compensation arithmetic with the same fast-math policy as the ARM engine.
#include "../engines/macro_modulators.h"
#include <cstdio>

int main()
{
    using namespace polysynth::macroosc;
    int failures = 0;
    for (int rate = 0; rate <= 6; ++rate)
    {
        const float period = cycleSeconds(rate, 120);
        const int ticks = static_cast<int>(period * 3675);
        WaveCursor cursor;
        int firstWrap = 0;
        for (int i = 1; i <= ticks + 1; ++i)
        {
            cursor.advance(1.0f / 3675, period, true, 0);
            if (i > ticks / 2 && cursor.read(static_cast<int>(Wave::kSawUp), 0, 0) < .25f)
            {
                firstWrap = i;
                break;
            }
        }
        if (std::abs(firstWrap - ticks) > 1)
        {
            std::printf("FAIL: %.0f steps wrapped at %d, expected %d ticks\n", period * 8, firstWrap, ticks);
            ++failures;
        }
    }
    if (!failures) std::puts("Optimized clocks: 64 to 512 steps within one tick");
    return failures != 0;
}
