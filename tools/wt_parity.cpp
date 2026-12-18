// Parity check: the plugin's ported wavetable shapes vs Polyend's firmware code.
// The Makefile extracts the firmware's generator and eval functions from
// vendor/tracker-ce/core/source/mtWavetableEnvelopes.cpp into firmware_wt.inc, compiled
// here in namespace fw with its OWN bank, so the two tables are built independently.
#include "wt_envelopes.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace fw
{
#define AUDIO_CORE_FLASH
constexpr int kWtEnvCount = 256;
constexpr int kWtEnvFactoryCount = 128;
constexpr int kWtEnvLength = 128;
int16_t g_wtEnvelopeBank[kWtEnvCount][kWtEnvLength];
#include "firmware_wt.inc"
} // namespace fw

int main()
{
    fw::initWavetableEnvelopes();
    tracker_wt::initFactory();

    long entries = 0, entryDiff = 0;
    for (int s = 0; s < 256; ++s)
        for (int i = 0; i < 128; ++i, ++entries)
            entryDiff += fw::g_wtEnvelopeBank[s][i] != tracker_wt::g_bank[s][i];

    long points = 0, evalDiff = 0;
    double maxErr = 0;
    for (int s = 0; s < 256; ++s)
        for (int wx = -7; wx <= 7; ++wx)
            for (int wy = -7; wy <= 7; ++wy)
                for (int i = 0; i <= 100; ++i, ++points)
                {
                    const float ph = i / 100.0f;
                    const float a = fw::evalWavetableEnvelopeFloat(ph, (uint8_t)s, fw::packWarpXY((int8_t)wx, (int8_t)wy));
                    const float b = tracker_wt::eval(ph, s, wx, wy);
                    const double e = std::fabs(a - b);
                    maxErr = e > maxErr ? e : maxErr;
                    evalDiff += e > 0.0;
                }
    std::printf("bank: %ld of %ld int16 entries differ; eval: %ld of %ld points differ (max %.3g)\n",
                entryDiff, entries, evalDiff, points, maxErr);
    return (entryDiff == 0 && evalDiff == 0) ? 0 : 1;
}
