// Macro Osc host tests: the plugin running natively through the firmware's C ABI.
// Exits non-zero when any check fails. Writes one WAV per model to ./models/ and ./demo.wav.
//
// Results are measured from the audio (level, pitch, strikes), so each check can be shown to
// fail by breaking the engine; README.md lists the mutations that were tried.

#include "harness.h"

#include <chrono>
#include <sys/stat.h>

using namespace harness;
using Dry = Session::Defaults;

namespace
{

// Parameter values by their menu position, to keep the tests readable.
constexpr float kPing = 1;                                               // Amp Mode
constexpr float kPitch = 1, kModel = 5, kLevel = 6, kTrigger = 7;        // route destinations
constexpr float kAdsr = 0, kAd = 1, kAr = 2, kAdLoop = 3;                // Env 1 Type
constexpr float kUni = 0, kBi = 1, kPerNote = 1;                         // LFO Polarity, Retrig
constexpr float kGatePulses = 48; // wave F 049: 1 for the 1st and 3rd quarters, 0 for the 2nd and 4th
constexpr float kRamp = 79;       // wave F 080: rises almost linearly, then drops to 0 at 95%
constexpr float kUser1 = 128;     // wave U 001
constexpr float k8Steps = 8, k16Steps = 6; // LFO Rate: 1 s and 2 s per cycle at 120 BPM

Overrides with(Overrides base, const Overrides& extra)
{
    for (const auto& [k, v] : extra) base[k] = v;
    return base;
}

// A user wavetable for slot U 001: a falling ramp from full scale to 0 (unipolar), 16-bit mono.
void putUserWavetableOnCard(const std::string& root)
{
    const std::string dir = root + "/System/Envelopes";
    std::system(("mkdir -p '" + dir + "'").c_str());
    FILE* f = std::fopen((dir + "/001.wav").c_str(), "wb");
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f);
    u32(36 + 512);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(1); u32(44100); u32(88200); u16(2); u16(16);
    std::fwrite("data", 1, 4, f);
    u32(512);
    for (int i = 0; i < 256; ++i)
    {
        const int16_t s = static_cast<int16_t>((1.0f - i / 255.0f) * 32767.f);
        std::fwrite(&s, 2, 1, f);
    }
    std::fclose(f);
}

// ---- What the firmware is told ------------------------------------------------------------------

void testMetadata(const Plugin& plugin)
{
    std::printf("[metadata] parameters, pages, tile names\n");
    CHECK(plugin.params.size() == 52, "expected 52 params, got %zu", plugin.params.size());
    for (const auto& [id, p] : plugin.params)
    {
        std::printf("  %2d %-19s def=%-7g range=[%g, %g]%s\n", id, p.name.c_str(), p.def, p.min, p.max, p.isEnum ? " stepped" : "");
        CHECK(p.def >= p.min && p.def <= p.max, "%s default outside range", p.name.c_str());
    }
    CHECK(plugin.params.at(plugin.id("Env 2 Dest A")).def == 3.0f &&
            std::fabs(plugin.params.at(plugin.id("Env 2 Amount A")).def - 0.3f) < 1e-3f,
          "default Env 2 -> Timbre (+30%%) route missing");

    // Values as the Tracker displays them.
    const std::pair<std::pair<const char*, float>, const char*> shown[] = {
        { { "Model", 7 }, "Speech" },          { { "Env 1 Type", 3 }, "AD Loop" },   { { "LFO 1 Wave", 17 }, "F 018" },
        { { "Env 2 WT Wave", 128 }, "U 001" }, { { "LFO 1 Rate", 6 }, "16 steps" },  { { "LFO 2 Warp X", 3 }, "+3" },
        { { "Env 2 WT Warp Y", -2 }, "-2" },   { { "Env 2 WT Sustain", 0 }, "Off" }, { { "Env 2 WT Sustain", 40 }, "40%" },
        { { "LFO 1 Polarity", 1 }, "Bi" },     { { "Env 1 Dest A", 7 }, "Trigger" },
    };
    for (const auto& [input, want] : shown)
    {
        const std::string got = plugin.format(input.first, input.second);
        CHECK(got == want, "%s = %g is shown as \"%s\", expected \"%s\"", input.first, input.second, got.c_str(), want);
    }

    // The patch editor (SynthPatchEditor.cpp) shows the flat sections on a 4x4 grid, then macro
    // tiles M1-M7. It picks each tile's icon and label from keywords in the section name.
    const auto& sections = plugin.flatSections;
    const std::vector<std::string> wantOrder = { "Oscillator", "Voice",       "LPG Filter", "Modulation",
                                                 "Envelope 1", "WT Envelope", "WT LFO 1",   "WT LFO 2" };
    CHECK(sections == wantOrder, "tile order is not Osc Voice Filter Mod / Env 1, WT Env, WT LFO 1, WT LFO 2");
    CHECK(sections.size() <= 9, "%zu sections; with 7 macro tiles the 16-tile grid fits 9", sections.size());
    int envCount = 0, lfoCount = 0, wtLfoCount = 0, gears = 0;
    std::printf("  tiles:");
    for (size_t i = 0; i < sections.size(); ++i)
    {
        const std::string& n = sections[i];
        // The label rules of SynthPatchEditor.cpp, first match wins. Firmware with the WT icon
        // patch (firmware/) checks "WT Envelope" and "WT LFO" before these.
        std::string stock;
        if (n.find("Envelope") != std::string::npos) stock = "Env " + std::to_string(++envCount);
        else if (n.find("Filter") != std::string::npos) stock = "Filter";
        else if (n.find("Voice") != std::string::npos) stock = "Voice";
        else if (n.find("LFO") != std::string::npos) stock = "LFO " + std::to_string(++lfoCount);
        else if (n.find("Modulation") != std::string::npos) stock = "Mod";
        else if (n.find("Oscillator") != std::string::npos) stock = "Osc";
        else ++gears;
        std::string patched = stock;
        if (n.find("WT Envelope") != std::string::npos) patched = "WT ENV";
        else if (n.find("WT LFO") != std::string::npos) patched = "WTLFO " + std::to_string(++wtLfoCount);
        std::printf(patched == stock ? " [%s]" : " [%s, patched firmware: %s]", stock.c_str(), patched.c_str());
        CHECK(patched.size() <= 7, "tile label \"%s\" does not fit the grid's 7 characters", patched.c_str());
        // The list arrays hold 30 params and are not bounds-checked; the loader adds Voice Sleep to "Voice".
        const int limit = n == "Voice" ? 29 : 30;
        CHECK(plugin.flatSectionSizes[i] <= limit, "section [%s] has %d params (the firmware list holds %d)", n.c_str(),
              plugin.flatSectionSizes[i], limit);
    }
    std::printf("\n");
    CHECK(gears == 0, "%d sections match no icon keyword and fall back to the gear", gears);
    CHECK(envCount == 2 && lfoCount == 2 && wtLfoCount == 2, "expected Env 1, the WT envelope and two WT LFO tiles");
    CHECK(plugin.flatSectionSizes[4] == 5 && plugin.flatSectionSizes[5] == 5, "envelope pages are not 5 controls each");
    CHECK(std::find(sections.begin(), sections.end(), "Voice") != sections.end(),
          "no section named exactly \"Voice\" for the firmware's Voice Sleep switch");
}

// ---- Every model: sound, tuning, sleep ----------------------------------------------------------

void testModels(const Plugin& plugin)
{
    std::printf("[models] all 24, LPG Gate, A3 = 220 Hz\n");
    // Menu indices of models with a clean, stable fundamental at default settings.
    const std::vector<int> cleanPitch = { 0, 1, 3, 4, 5, 16, 17, 21 };
    std::vector<float> demoL, demoR;
    for (int m = 0; m < 24; ++m)
    {
        const std::string name = plugin.format("Model", static_cast<float>(m));
        const Session s = play(plugin, { { "Model", static_cast<float>(m) } }, 2.1f, { { 0.0f }, { 0.6f, false } });
        const float slept = s.sleptAfter(0.6f);
        std::printf("  %2d %-15s peak=%.3f %s sleeps %.2fs after release", m, name.c_str(), s.peak(), s.finite() ? "finite" : "NaN!", slept);
        CHECK(s.finite(), "model %d produced non-finite samples", m);
        CHECK(s.peak() > 0.02f, "model %d is silent (peak %.4f)", m, s.peak());
        CHECK(s.peak() < 1.5f, "model %d clips hard (peak %.3f)", m, s.peak());
        CHECK(slept >= 0.0f, "model %d never went idle after release", m);
        if (std::find(cleanPitch.begin(), cleanPitch.end(), m) != cleanPitch.end())
        {
            const float f0 = s.pitch(0.1f, 0.45f);
            std::printf("  f0=%.2f Hz (%+.2f c)", f0, centsOff(f0, 220.f));
            CHECK(std::fabs(centsOff(f0, 220.f)) < 3.0f, "model %d tuning %.2f c", m, centsOff(f0, 220.f));
        }
        std::printf("\n");

        std::string file = name;
        for (char& c : file)
        {
            if (c == ' ' || c == '/' || c == '+') c = '_';
        }
        char path[160];
        std::snprintf(path, sizeof path, "models/%02d_%s.wav", m, file.c_str());
        CHECK(writeWav(path, s.L, s.R), "could not write %s", path);
        demoL.insert(demoL.end(), s.L.begin(), s.L.begin() + kSampleRate);
        demoR.insert(demoR.end(), s.R.begin(), s.R.begin() + kSampleRate);
    }
    writeWav("demo.wav", demoL, demoR);
}

void testTuning(const Plugin& plugin)
{
    std::printf("[tuning] across notes and with Tune/Fine (Virtual Analog)\n");
    struct Case { int note; float tune, fine; };
    for (const Case& c : { Case{ 33, 0, 0 }, Case{ 57, 0, 0 }, Case{ 81, 0, 0 }, Case{ 57, 7, 50 }, Case{ 57, -12, -25 } })
    {
        const Session s = play(plugin, { { "Tune", c.tune }, { "Fine", c.fine } }, 1.6f, { { 0.0f, true, c.note }, { 0.6f, false, c.note } });
        const float expected = 440.f * std::pow(2.f, (c.note - 69 + c.tune + c.fine * 0.01f) / 12.f);
        const float f0 = s.pitch(0.1f, 0.55f);
        std::printf("  note %d tune %+g fine %+g: expected %.2f Hz, got %.2f Hz (%+.2f c)\n", c.note, c.tune, c.fine, expected, f0,
                    centsOff(f0, expected));
        CHECK(std::fabs(centsOff(f0, expected)) < 3.0f, "tuning off at note %d tune %g fine %g", c.note, c.tune, c.fine);
    }
}

// ---- Amp, strikes and sleep -----------------------------------------------------------------------

void testPingAndRetrigger(const Plugin& plugin)
{
    std::printf("[ping] LPG Ping decays and sleeps while the key is still held; idle is silent; re-strikes\n");
    Session s(plugin, { { "Amp Mode", kPing }, { "LPG Decay", 0.3f } });
    s.noteOn();
    s.render(3.0f);
    std::printf("  went idle after %.2fs (key held)\n", s.sleptAfter());
    CHECK(s.sleptAfter() >= 0.0f, "ping voice never went idle");
    CHECK(rms(s.L, 0, 4410) > 10 * rms(s.L, s.L.size() - 4410, s.L.size()), "ping did not decay");

    size_t mark = s.L.size();
    s.renderBlocks(1);
    CHECK(s.peak(static_cast<float>(mark) / kSampleRate) == 0.0f, "idle voice is not silent");

    // The same note again while still held must strike again.
    mark = s.L.size();
    s.noteOn();
    s.render(0.3f);
    const float strike = rms(s.L, mark, s.L.size());
    std::printf("  re-strike RMS %.4f\n", strike);
    CHECK(strike > 0.01f, "repeated note-on did not re-strike");

    // Two quick notes on one voice, the second 250 ms in.
    s.set("LPG Decay", 0.15f);
    mark = s.L.size();
    s.noteOn(60);
    s.render(0.25f);
    s.noteOn(64);
    s.render(0.25f);
    const size_t second = mark + static_cast<size_t>(0.25f * kSampleRate);
    const float before = rms(s.L, second - 2205, second), after = rms(s.L, second + 441, second + 2646);
    std::printf("  RMS before 2nd note %.4f, after %.4f\n", before, after);
    CHECK(after > 0.02f && after > 2.0f * before, "second note did not re-strike the LPG");
}

void testPingSleepFollowsTheLpg(const Plugin& plugin)
{
    std::printf("[ping sleep] follows the LPG, not gaps in the output\n");
    auto sleepSeconds = [&](float model, float timbre, float harmonics)
    {
        // At LPG Decay 0.6 the LPG closes to 1e-4 in about 3.6 s (measured).
        return play(plugin, { { "Amp Mode", kPing }, { "LPG Decay", 0.6f }, { "Model", model }, { "Timbre", timbre }, { "Harmonics", harmonics } },
                    8.0f)
          .sleptAfter();
    };
    const float va = sleepSeconds(0, 0.5f, 0.5f);        // a continuous source
    const float particle = sleepSeconds(10, 0.05f, 0.5f); // sparse: low density
    const float speech = sleepSeconds(7, 0.5f, 0.6f);     // word bank (bypasses the LPG)
    std::printf("  sleeps after: Virtual Analog %.2fs, Particle (sparse) %.2fs, Speech (words) %.2fs\n", va, particle, speech);
    CHECK(va > 0.0f, "VA ping never slept within 8 s");
    CHECK(particle >= 0.9f * va, "sparse Particle slept at %.2fs, before the LPG closed (VA %.2fs)", particle, va);
    CHECK(speech > 0.3f, "Speech slept after only %.2fs (or never slept: -1)", speech);
}

void testSlowSpeechWord(const Plugin& plugin)
{
    std::printf("[speech] a slow word (silent first frame > 250 ms) still speaks, and sleep does not cut it\n");
    const Overrides slowWord = { { "Model", 7 }, { "Harmonics", 0.5f }, { "Morph", 0.0f }, { "Timbre", 0.0f }, { "Plaits Env > Morph", -1.0f } };
    const Session ping = play(plugin, with(slowWord, { { "Amp Mode", kPing } }), 12.0f);
    const float slept = ping.sleptAfter();
    std::printf("  peak %.4f, slept after %.2fs\n", ping.peak(), slept);
    CHECK(ping.peak() > 0.05f, "slow Speech word never sounded (peak %.5f)", ping.peak());
    CHECK(slept >= 0.0f, "slow Speech voice never went idle after its word (12 s)");
    // Reference: Gate mode with the key held never sleeps, and word playback bypasses the LPG, so
    // this is the same word rendered to the end. Nothing audible may remain after the sleep point.
    if (slept >= 0.0f)
    {
        const Session reference = play(plugin, slowWord, 12.0f);
        std::printf("  no-sleep reference: peak %.4f, peak after the sleep point %.6f\n", reference.peak(), reference.peak(slept));
        CHECK(reference.peak() > 0.05f, "no-sleep reference is silent; the comparison proves nothing");
        CHECK(reference.peak(slept) < 1e-3f, "sleep cut off audible speech (reference peak %.4f after the sleep point)", reference.peak(slept));
    }
}

void testReleaseAndWake(const Plugin& plugin)
{
    std::printf("[release] note-on during the release fade restores full level\n");
    {
        Session s(plugin, { { "Env 1 Release", 1.0f } });
        s.noteOn();
        s.render(0.6f);
        const float held = s.rms(0.4f, 0.6f);
        s.noteOff();
        s.render(0.4f); // mid-release
        const size_t mark = s.L.size(), markBlock = s.activity.size();
        const float midRelease = rms(s.L, mark - 4410, mark);
        s.noteOn();
        s.render(0.6f);
        const float restored = rms(s.L, mark + static_cast<size_t>(0.4f * kSampleRate), mark + static_cast<size_t>(0.6f * kSampleRate));
        std::printf("  held RMS %.4f, mid-release %.4f, after re-trigger %.4f\n", held, midRelease, restored);
        CHECK(midRelease < 0.8f * held, "release fade not audible before re-trigger");
        CHECK(restored > 0.9f * held && restored < 1.1f * held, "re-trigger did not restore the held level");
        CHECK(s.finite() && s.peak(static_cast<float>(mark) / kSampleRate) < 1.5f, "re-trigger produced non-finite or clipping output");
        CHECK(std::find(s.activity.begin() + markBlock, s.activity.end(), 0) == s.activity.end(), "voice slept while held after re-trigger");
    }

    std::printf("[wake] a note after the voice slept starts from silence, not the frozen LPG tail\n");
    for (float release : { 0.01f, 0.3f })
    {
        Session s(plugin, { { "Env 1 Attack", 0.5f }, { "Env 1 Release", release } });
        s.noteOn();
        s.render(1.0f);
        const float held = s.rms(0.8f, 1.0f);
        s.noteOff();
        s.render(2.0f);
        const bool slept = s.sleptAfter(1.0f) >= 0.0f;
        const size_t mark = s.L.size();
        s.noteOn();
        s.render(0.1f);
        const float onset = rms(s.L, mark, mark + static_cast<size_t>(0.02f * kSampleRate));
        std::printf("  Release %.2fs: slept=%d held RMS %.4f, first 20 ms after wake %.4f (%.1f%%)\n", release, slept ? 1 : 0, held, onset,
                    100.f * onset / held);
        CHECK(slept, "voice did not sleep before the wake test (Release %.2f)", release);
        CHECK(onset < 0.1f * held, "wake onset %.1f%% of held level with Attack 0.5 s (Release %.2f)", 100.f * onset / held, release);
    }
}

void testReset(const Plugin& plugin)
{
    std::printf("[reset] patch load / instrument change silences at once and clears note history\n");
    CHECK(plugin.api->voice_reset != nullptr, "voice_reset not exported");
    Session s(plugin, { { "Model", 12 } }); // Modal: rings on after the strike
    s.noteOn(57);
    s.noteOn(60); // held stack: 57, 60
    s.render(0.3f);
    s.reset();
    size_t mark = s.L.size(), markBlock = s.activity.size();
    s.render(0.2f);
    const float peakAfter = s.peak(static_cast<float>(mark) / kSampleRate);
    std::printf("  peak after reset %.6f, active after reset %d\n", peakAfter, s.activity[markBlock]);
    CHECK(peakAfter == 0.0f, "voice still sounding after reset (peak %.5f)", peakAfter);
    CHECK(s.activity[markBlock] == 0, "voice still active after reset");
    s.noteOff(60); // stale note history would re-strike 57 here
    markBlock = s.activity.size();
    s.render(0.2f);
    CHECK(std::find(s.activity.begin() + markBlock, s.activity.end(), 1) == s.activity.end(), "note-off after reset re-struck a forgotten held note");
    mark = s.L.size();
    s.noteOn(64);
    s.render(0.3f);
    CHECK(rms(s.L, mark, s.L.size()) > 0.01f, "voice does not play again after reset");
}

// ---- Env 1 (drives the amp in LPG Gate mode) ---------------------------------------------------

void testEnvelope1(const Plugin& plugin)
{
    std::printf("[env 1] ADSR: Sustain level and Attack time\n");
    auto adsr = [&](float sustain, float attack)
    { return play(plugin, { { "Env 1 Sustain", sustain }, { "Env 1 Attack", attack }, { "Env 1 Decay", 0.05f } }, 1.4f); };
    const float full = adsr(1.0f, 0.0f).rms(1.2f, 1.4f), low = adsr(0.4f, 0.0f).rms(1.2f, 1.4f);
    const Session slow = adsr(1.0f, 1.0f);
    std::printf("  held RMS: Sustain 1.0 %.4f, Sustain 0.4 %.4f (ratio %.2f); Attack 1 s: first 50 ms %.4f vs held %.4f\n", full, low,
                low / full, slow.rms(0.0f, 0.05f), slow.rms(1.2f, 1.4f));
    // Regression pin, not a spec: the bounds bracket the measured 0.36 (the LPG darkens as it
    // closes, so RMS falls faster than the level). It catches a wrong LEVEL curve (a linear
    // curve gives 0.73) or a stuck stage, not small calibration drift.
    CHECK(low / full > 0.2f && low / full < 0.5f, "Sustain 0.4 gave RMS ratio %.2f (pinned near 0.36)", low / full);
    CHECK(slow.rms(0.0f, 0.05f) < 0.15f * slow.rms(1.2f, 1.4f), "Attack 1 s: the first 50 ms are not quiet");

    // As a modulation source Env 1 follows the key too: +12 st while held, falling back after release.
    const Session released = play(plugin, { { "Env 1 Sustain", 1.0f }, { "Env 1 Release", 1.0f }, { "Env 1 Dest A", kPitch }, { "Env 1 Amount A", 0.5f } },
                                  1.0f, { { 0.0f }, { 0.5f, false } });
    std::printf("  Env 1 -> Pitch: %.1f Hz held, %.1f Hz 0.4 s after release (expect 440, then under 300)\n", released.pitch(0.3f, 0.45f),
                released.pitch(0.9f, 1.0f));
    CHECK(std::fabs(centsOff(released.pitch(0.3f, 0.45f), 440.f)) < 5 && released.pitch(0.9f, 1.0f) > 215.f && released.pitch(0.9f, 1.0f) < 300.f,
          "Env 1 did not release as a modulation source");

    std::printf("[env 1] types: ADSR, AD, AR, AD Loop\n");
    // LPG Decay 0: the vactrol follows LEVEL closely, so RMS tracks the envelope.
    const Overrides base = { { "LPG Decay", 0.0f }, { "Env 1 Attack", 0.01f }, { "Env 1 Decay", 0.3f }, { "Env 1 Release", 0.05f } };
    auto typed = [&](float type, float sustain) { return play(plugin, with(base, { { "Env 1 Type", type }, { "Env 1 Sustain", sustain } }), 1.5f); };

    const Session ad = typed(kAd, 0.8f);
    const float adsrHeld = typed(kAdsr, 0.8f).rms(1.0f, 1.4f);
    std::printf("  ADSR held %.4f | AD: start %.4f, held %.5f, slept while held %d\n", adsrHeld, ad.rms(0.01f, 0.06f), ad.rms(1.0f, 1.4f),
                ad.sleptAfter() >= 0.0f ? 1 : 0);
    CHECK(adsrHeld > 0.1f, "ADSR did not sustain");
    CHECK(ad.rms(1.0f, 1.4f) < 0.02f * ad.rms(0.01f, 0.06f) && ad.sleptAfter() >= 0.0f, "AD did not finish and sleep while the key was held");

    const Session ar = typed(kAr, 0.2f);
    const float adsrFull = typed(kAdsr, 1.0f).rms(1.0f, 1.4f), adsrLow = typed(kAdsr, 0.2f).rms(1.0f, 1.4f);
    std::printf("  AR (Sustain 0.2) held %.4f vs ADSR Sustain 1.0 %.4f and ADSR Sustain 0.2 %.4f\n", ar.rms(1.0f, 1.4f), adsrFull, adsrLow);
    CHECK(std::fabs(ar.rms(1.0f, 1.4f) / adsrFull - 1.0f) < 0.05f, "AR did not hold full level");
    // Also right after the attack (where a decay stage would dip toward Sustain first).
    CHECK(ar.rms(0.15f, 0.35f) > 0.95f * ar.rms(1.0f, 1.4f), "AR dipped after the attack (%.4f vs %.4f)", ar.rms(0.15f, 0.35f), ar.rms(1.0f, 1.4f));
    CHECK(adsrLow < 0.6f * ar.rms(1.0f, 1.4f), "AR and ADSR Sustain 0.2 look the same");

    const Session loop = play(plugin, with(base, { { "Env 1 Type", kAdLoop }, { "Env 1 Attack", 0.05f }, { "Env 1 Decay", 0.15f } }), 1.5f);
    const int peaks = countStrikes(loop.L, 0, loop.L.size());
    std::printf("  AD Loop: %d peaks in 1.5 s held\n", peaks);
    CHECK(peaks >= 4, "AD Loop did not repeat while held (%d peaks)", peaks);
}

// ---- Env 2 (wavetable envelope), LFOs and routing ----------------------------------------------

void testEnvelope2(const Plugin& plugin)
{
    std::printf("[env 2] the wavetable envelope, measured through Pitch (+12 st at full level)\n");
    const Overrides toPitch = { { "Env 2 Dest A", kPitch }, { "Env 2 Amount A", 0.5f } };

    const Session decay = play(plugin, with(toPitch, { { "Env 2 WT Wave", 0 }, { "Env 2 WT Duration", 2.0f } }), 4.0f);
    std::printf("  F 001 over 2 s: early %.1f Hz, after the decay %.1f Hz (expect > 300, then 220)\n", decay.pitch(0.10f, 0.25f),
                decay.pitch(3.2f, 3.6f));
    CHECK(decay.pitch(0.10f, 0.25f) > 300.f, "Env 2 -> Pitch did not raise the start of the note");
    CHECK(std::fabs(centsOff(decay.pitch(3.2f, 3.6f), 220.f)) < 5, "pitch did not settle back to 220 Hz");

    // The gate shape: +12 st, 0, +12 st; after the shape ends it holds the last point, which for
    // this periodic shape is back at 1 (+12 st).
    const Session shape = play(plugin, with(toPitch, { { "Env 2 WT Wave", kGatePulses }, { "Env 2 WT Duration", 1.0f } }), 1.6f);
    const float s1 = shape.pitch(0.06f, 0.21f), s2 = shape.pitch(0.31f, 0.46f), s3 = shape.pitch(0.56f, 0.71f), s4 = shape.pitch(1.2f, 1.5f);
    std::printf("  F 049 over 1 s: %.1f %.1f %.1f Hz, after the end %.1f Hz (expect 440 220 440, 440)\n", s1, s2, s3, s4);
    CHECK(std::fabs(centsOff(s1, 440.f)) < 5 && std::fabs(centsOff(s2, 220.f)) < 5 && std::fabs(centsOff(s3, 440.f)) < 5,
          "Env 2 did not follow F 049");
    CHECK(std::fabs(centsOff(s4, 440.f)) < 5, "Env 2 did not hold its final value after the shape finished");

    // The ramp with WT Sustain 40%: holds there while the key is held, then continues after release
    // (at 1.8 s), measured while it is still rising.
    const Session sustain = play(plugin,
                                 with(toPitch, { { "Env 2 WT Wave", kRamp }, { "Env 2 WT Duration", 1.0f }, { "Env 2 WT Sustain", 40 },
                                                 { "Env 1 Release", 2.0f } }),
                                 2.6f, { { 0.0f }, { 1.8f, false } });
    const float h1 = sustain.pitch(0.6f, 0.9f), h2 = sustain.pitch(1.4f, 1.75f), after = sustain.pitch(2.05f, 2.2f);
    std::printf("  sustain 40%%: held %.1f Hz then %.1f Hz, after release %.1f Hz\n", h1, h2, after);
    CHECK(h1 > 240.f && std::fabs(centsOff(h2, h1)) < 3, "WT sustain point did not hold");
    CHECK(after > 1.15f * h2, "WT envelope did not continue past the sustain point after release");

    const double shipped = relDiff(play(plugin, {}, 0.5f, { NoteEvent{} }, Dry::kShipped).L, play(plugin, {}, 0.5f).L, 0, kSampleRate / 2);
    std::printf("  shipped default (Env 2 -> Timbre +30%%) vs the route muted: %.3f RMS difference\n", shipped);
    CHECK(shipped > 0.02, "the default Env 2 -> Timbre route has no effect");
}

void testLfos(const Plugin& plugin)
{
    std::printf("[lfo] Tracker wavetable shapes at tempo-synced rates (8 steps = 1 s at 120 BPM)\n");
    const Overrides gateLfo = { { "LFO 1 Wave", kGatePulses }, { "LFO 1 Rate", k8Steps }, { "LFO 1 Retrig", kPerNote } };

    const Session vibrato = play(plugin, with(gateLfo, { { "LFO 1 Polarity", kBi }, { "LFO 1 Dest A", kPitch }, { "LFO 1 Amount A", 0.5f } }), 1.0f);
    const float hi1 = vibrato.pitch(0.04f, 0.22f), lo1 = vibrato.pitch(0.29f, 0.47f), hi2 = vibrato.pitch(0.54f, 0.72f),
                lo2 = vibrato.pitch(0.79f, 0.97f);
    std::printf("  F 049 bipolar -> Pitch +/-12 st: %.1f, %.1f, %.1f, %.1f Hz (expect 440, 110, 440, 110)\n", hi1, lo1, hi2, lo2);
    CHECK(std::fabs(centsOff(hi1, 440.f)) < 5 && std::fabs(centsOff(hi2, 440.f)) < 5, "LFO high segments not +12 st");
    CHECK(std::fabs(centsOff(lo1, 110.f)) < 5 && std::fabs(centsOff(lo2, 110.f)) < 5, "LFO low segments not -12 st");

    const Session user = play(plugin, { { "LFO 1 Wave", kUser1 }, { "LFO 1 Rate", k8Steps }, { "LFO 1 Polarity", kUni }, { "LFO 1 Retrig", kPerNote },
                                        { "LFO 1 Dest A", kPitch }, { "LFO 1 Amount A", 0.5f } },
                              1.0f);
    std::printf("  U 001 from /System/Envelopes/001.wav (a falling ramp): %.1f Hz at the start, %.1f Hz at the end (about 420 to 230)\n",
                user.pitch(0.03f, 0.12f), user.pitch(0.85f, 0.97f));
    CHECK(user.pitch(0.03f, 0.12f) > 380.f && user.pitch(0.85f, 0.97f) < 260.f && user.pitch(0.85f, 0.97f) > 215.f,
          "U 001 did not follow the user .wav ramp");

    std::printf("[lfo] -> Trigger re-strikes a held LPG Ping note\n");
    const Overrides pingLfo = with(gateLfo, { { "Amp Mode", kPing }, { "LPG Decay", 0.15f }, { "LFO 1 Polarity", kUni } });
    const int plain = countStrikes(play(plugin, pingLfo, 2.0f).L, 0, 2 * kSampleRate);
    const int struck = countStrikes(play(plugin, with(pingLfo, { { "LFO 1 Dest A", kTrigger }, { "LFO 1 Amount A", 1.0f } }), 2.0f).L, 0, 2 * kSampleRate);
    std::printf("  strikes in 2 s: key only %d, with LFO -> Trigger %d (expect 1 and 4)\n", plain, struck);
    CHECK(plain == 1, "held Ping note struck %d times without a trigger route", plain);
    CHECK(struck == 4, "LFO -> Trigger gave %d strikes in 2 s (pulses at 0, 0.5, 1.0, 1.5 s)", struck);

    std::printf("[lfo] -> Model selects the model at the strike and holds it\n");
    // The gate shape (Uni) is 1 for the first quarter cycle, so the strike latches +0.3 (+7 models:
    // Virtual Analog -> Speech). "fast" drops to 0 at 0.25 s (1 s cycle); "slow" stays at 1 until
    // 0.5 s (2 s cycle). Their history is the same until 0.25 s, so if the model is latched they
    // must stay sample-identical after the drop.
    auto toModel = [&](float rate)
    {
        return play(plugin, with(gateLfo, { { "LFO 1 Rate", rate }, { "LFO 1 Polarity", kUni }, { "LFO 1 Dest A", kModel }, { "LFO 1 Amount A", 0.3f } }),
                    0.5f);
    };
    const Session fast = toModel(k8Steps), slow = toModel(k16Steps);
    const double afterDrop = relDiff(fast.L, slow.L, kSampleRate / 4, kSampleRate / 2);
    const double vsUnrouted = relDiff(fast.L, play(plugin, {}, 0.5f).L, 0, kSampleRate / 2);
    std::printf("  after the LFO drops: fast vs slow %.6f (latched = 0); routed vs unrouted %.3f\n", afterDrop, vsUnrouted);
    CHECK(afterDrop == 0.0, "model changed when the Model CV dropped mid-note (diff %.4f)", afterDrop);
    CHECK(vsUnrouted > 0.5, "Model CV had no effect");

    std::printf("[lfo] -> Level: tremolo in LPG Gate, and it replaces the strike in LPG Ping\n");
    // LPG Decay 0: the simulated vactrol closes slowly at longer settings (1.5 s at 50%), which
    // limits tremolo depth. That is Plaits' behaviour; the test wants it fast.
    const Overrides toLevel = with(gateLfo, { { "LPG Decay", 0.0f }, { "LFO 1 Dest A", kLevel } });
    const Session tremolo = play(plugin, with(toLevel, { { "LFO 1 Polarity", kBi }, { "LFO 1 Amount A", -0.5f } }), 1.0f);
    std::printf("  Gate: RMS where the LFO opens %.4f, where it closes %.4f\n", tremolo.rms(0.30f, 0.45f), tremolo.rms(0.55f, 0.70f));
    CHECK(tremolo.rms(0.30f, 0.45f) > 2.0f * tremolo.rms(0.55f, 0.70f), "Level CV did not modulate the Gate-mode level");
    const Session opened = play(plugin, with(toLevel, { { "Amp Mode", kPing }, { "LFO 1 Polarity", kUni }, { "LFO 1 Amount A", 1.0f } }), 2.0f);
    std::printf("  Ping: RMS at 1.55-1.70 s (LFO high) %.4f, at 1.85-1.98 s (LFO low) %.5f, awake while held %d\n", opened.rms(1.55f, 1.70f),
                opened.rms(1.85f, 1.98f), opened.stayedAwake() ? 1 : 0);
    CHECK(opened.rms(1.55f, 1.70f) > 0.05f && opened.rms(1.55f, 1.70f) > 10.0f * opened.rms(1.85f, 1.98f),
          "Level CV did not open and close the LPG in Ping mode");
    CHECK(opened.stayedAwake(), "Ping voice with Level routed slept while the key was held");
}

void testEveryRoute(const Plugin& plugin)
{
    std::printf("[routes] every source x slot x destination is live (4 x 2 x 7)\n");
    // The LFOs move during the render. Plaits' internal envelope on Timbre makes extra strikes
    // audible. A re-trigger at 0.25 s lets the envelopes reach Model, which latches at strikes.
    // Env 2 jumps to its first point at each strike, so Trigger from it only adds strikes of its
    // own with a multi-pulse shape: the gate shape's second pulse starts halfway through its
    // duration; at 0.3 s that is 0.15 s after each strike.
    const Overrides base = { { "LFO 1 Rate", 14 }, { "LFO 2 Rate", 12 }, { "Plaits Env > Timbre", 0.5f },
                             { "Env 2 WT Wave", kGatePulses }, { "Env 2 WT Duration", 0.3f } };
    const std::vector<NoteEvent> notes = { { 0.0f }, { 0.25f } };
    const size_t all = kSampleRate / 2;
    const Session reference = play(plugin, base, 0.5f, notes);
    CHECK(relDiff(play(plugin, base, 0.5f, notes).L, reference.L, 0, all) == 0.0, "fresh-voice renders are not deterministic");
    int dead = 0;
    for (const char* source : { "Env 1", "Env 2", "LFO 1", "LFO 2" })
    {
        for (const char* slot : { "A", "B" })
        {
            for (int dest = 1; dest <= 7; ++dest)
            {
                const Overrides routed = with(base, { { std::string(source) + " Dest " + slot, static_cast<float>(dest) },
                                                      { std::string(source) + " Amount " + slot, 0.6f } });
                const double diff = relDiff(play(plugin, routed, 0.5f, notes).L, reference.L, 0, all);
                if (diff < 0.02)
                {
                    ++dead;
                    std::printf("  dead route: %s slot %s -> %s (diff %.4f)\n", source, slot,
                                plugin.format("Env 1 Dest A", static_cast<float>(dest)).c_str(), diff);
                }
            }
        }
    }
    std::printf("  %d of 56 routes changed the output by >= 2%% RMS\n", 56 - dead);
    CHECK(dead == 0, "%d routes had no measurable effect", dead);
}

// ---- Randomizer and cost ------------------------------------------------------------------------

void testRandomizer(const Plugin& plugin)
{
    std::printf("[randomizer] stays inside each parameter's range\n");
    CHECK(plugin.api->randomize_patch != nullptr, "randomize_patch not exported");
    for (uint32_t seed = 1; plugin.api->randomize_patch && seed <= 200; ++seed)
    {
        for (const auto& [id, v] : randomize(plugin, seed))
        {
            const ParamInfo& p = plugin.params.at(id);
            CHECK(v >= p.min - 1e-4f && v <= p.max + 1e-4f, "seed %u: %s=%g outside [%g,%g]", seed, p.name.c_str(), v, p.min, p.max);
        }
    }
}

void reportCost(const Plugin& plugin)
{
    std::printf("[cost] render time per 128-sample block on this Mac (relative only; no pass/fail)\n");
    for (int m = 0; m < 24; ++m)
    {
        Session s(plugin, { { "Model", static_cast<float>(m) } });
        s.noteOn();
        s.renderBlocks(50);
        const int n = 2000;
        const auto t0 = std::chrono::steady_clock::now();
        s.renderBlocks(n);
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / n;
        std::printf("  %2d %-15s %6.2f us/block  (%.2f%% of the 2.9 ms block)\n", m, plugin.format("Model", static_cast<float>(m)).c_str(), us,
                    100.0 * us / (1e6 * kBlock / kSampleRate));
    }
}

} // namespace

int main()
{
    const Plugin& plugin = loadPlugin(putUserWavetableOnCard);
    mkdir("models", 0755);

    testMetadata(plugin);
    testModels(plugin);
    testTuning(plugin);
    testPingAndRetrigger(plugin);
    testPingSleepFollowsTheLpg(plugin);
    testSlowSpeechWord(plugin);
    testReleaseAndWake(plugin);
    testReset(plugin);
    testEnvelope1(plugin);
    testEnvelope2(plugin);
    testLfos(plugin);
    testEveryRoute(plugin);
    testRandomizer(plugin);
    reportCost(plugin);

    std::printf(g_failures == 0 ? "\nALL CHECKS PASSED\n" : "\n%d CHECK(S) FAILED\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
