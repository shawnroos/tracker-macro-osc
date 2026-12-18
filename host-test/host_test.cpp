// Macro Osc host test harness: runs the .psyn engine natively on macOS through
// the same C plugin ABI (PsynPluginApi) the Tracker firmware uses, with a fake host.
// Exits non-zero on any failed check. Writes WAVs to ./models/ and ./demo.wav.

#include "psyn/psyn_plugin.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <sys/stat.h>
#include <vector>

static constexpr int kSampleRate = 44100;
static constexpr int kBlock = 128;

// ---------------------------------------------------------------- fake host --
struct ParamInfo
{
    std::string name;
    float def = 0, min = 0, max = 0;
    bool isEnum = false;
};
static std::map<int, ParamInfo> g_paramInfo;
static std::map<int, float> g_patchValues; // the "host patch"
static int g_failures = 0;

#define CHECK(cond, ...)                                                                   \
    do                                                                                     \
    {                                                                                      \
        if (!(cond))                                                                       \
        {                                                                                  \
            ++g_failures;                                                                  \
            std::printf("  FAIL: ");                                                       \
            std::printf(__VA_ARGS__);                                                      \
            std::printf("\n");                                                             \
        }                                                                                  \
    } while (0)

static void* host_slot_alloc(size_t size, size_t align)
{
    void* p = nullptr;
    if (posix_memalign(&p, std::max<size_t>(align, sizeof(void*)), size) != 0) return nullptr;
    return p;
}
static void host_slot_free(void* p) { free(p); }
static bool host_get_param(const void*, int id, float* out)
{
    auto it = g_patchValues.find(id);
    if (it == g_patchValues.end()) return false;
    *out = it->second;
    return true;
}
static void host_set_param(void*, int id, bool has, float v, int)
{
    if (has) g_patchValues[id] = v;
}
static bool host_get_sample(const void*, int, PsynSampleData*) { return false; }
static void host_meta_set_info(void*, int, bool, bool, int) {}
static void host_meta_set_param_count(void*, int) {}
static void host_meta_set_param(void*, int id, const PsynParamDesc* d)
{
    g_paramInfo[id] = { d->display_name ? d->display_name : "?", d->default_value, d->min_value,
                        d->max_value, d->is_enum != 0 };
}
static void host_meta_add_sample_slot(void*, const PsynSampleSlotDesc*) {}
static std::vector<std::string> g_flatSections;
static std::vector<int> g_flatSectionSizes;
static void host_meta_add_flat_section(void*, const char* name, const char*, const PsynLayoutElement*, int count)
{
    g_flatSections.push_back(name ? name : "");
    g_flatSectionSizes.push_back(count);
}
static int host_meta_add_33_section(void*, const char*, const char*, const PsynLayoutElement*, int) { return 0; }
static void host_meta_add_33_subsection(void*, int, const char*, const PsynLayoutElement*, int) {}
static void host_meta_set_default_macro(void*, int, const PsynMacroDesc*) {}
static int32_t host_read_file(const char*, void*, uint32_t) { return -1; }
static int32_t host_write_file(const char*, const void*, uint32_t) { return -1; }
static std::string g_hostFsRoot = "/tmp/macro-host-fs"; // stands in for the SD card root
// Minimal 16-bit PCM reader standing in for the firmware's load_wav_file (mono out).
static bool host_load_wav_file(const char* path, int16_t** out, uint32_t* frames, uint8_t* ch, uint32_t* rate)
{
    FILE* f = std::fopen((g_hostFsRoot + path).c_str(), "rb");
    if (!f) return false;
    unsigned char hdr[44];
    const bool ok = std::fread(hdr, 1, 44, f) == 44 && std::memcmp(hdr, "RIFF", 4) == 0;
    uint16_t channels = 1, bits = 16;
    uint32_t sr = 44100, dataBytes = 0;
    if (ok)
    {
        std::memcpy(&channels, hdr + 22, 2);
        std::memcpy(&sr, hdr + 24, 4);
        std::memcpy(&bits, hdr + 34, 2);
        std::memcpy(&dataBytes, hdr + 40, 4);
    }
    if (!ok || bits != 16 || channels != 1)
    {
        std::fclose(f);
        return false;
    }
    const uint32_t n = dataBytes / 2;
    auto* pcm = static_cast<int16_t*>(std::malloc(n * sizeof(int16_t)));
    const size_t got = std::fread(pcm, 2, n, f);
    std::fclose(f);
    *out = pcm;
    *frames = static_cast<uint32_t>(got);
    *ch = 1;
    *rate = sr;
    return true;
}
static void host_free_wav_file(int16_t* p) { std::free(p); }

// ------------------------------------------------------------------ helpers --
static bool writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const uint32_t n = static_cast<uint32_t>(l.size());
    const uint32_t dataBytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32(kSampleRate); u32(kSampleRate * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(dataBytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = static_cast<int16_t>(std::lround(std::clamp(l[i], -1.f, 1.f) * 32767.f));
        int16_t b = static_cast<int16_t>(std::lround(std::clamp(r[i], -1.f, 1.f) * 32767.f));
        std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
    return true;
}

static float estimatePitch(const float* x, int len, float sr)
{
    const int minLag = static_cast<int>(sr / 2000.0f), maxLag = static_cast<int>(sr / 40.0f);
    const int n = len - maxLag - 2;
    if (n <= 0) return 0.0f;
    std::vector<double> r(maxLag + 2, 0.0);
    double e0 = 0;
    for (int i = 0; i < n; ++i) e0 += double(x[i]) * x[i];
    double best = 0;
    for (int lag = minLag; lag <= maxLag + 1; ++lag)
    {
        double acc = 0, e1 = 0;
        for (int i = 0; i < n; ++i) { acc += double(x[i]) * x[i + lag]; e1 += double(x[i + lag]) * x[i + lag]; }
        r[lag] = (e0 > 0 && e1 > 0) ? acc / std::sqrt(e0 * e1) : 0;
        if (lag <= maxLag) best = std::max(best, r[lag]);
    }
    for (int lag = minLag + 1; lag <= maxLag; ++lag)
    {
        if (r[lag] > r[lag - 1] && r[lag] >= r[lag + 1] && r[lag] > 0.8 * best)
        {
            const double a = r[lag - 1], b = r[lag], c = r[lag + 1], d = a - 2 * b + c;
            return static_cast<float>(sr / (lag + (d != 0 ? 0.5 * (a - c) / d : 0)));
        }
    }
    return 0.0f;
}

static float rms(const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0;
    for (size_t i = a; i < b && i < x.size(); ++i) s += double(x[i]) * x[i];
    return static_cast<float>(std::sqrt(s / std::max<size_t>(1, b - a)));
}

// ------------------------------------------------------------------- driver --
extern "C" const PsynPluginApi* psyn_plugin_entry(const PsynHostApi* host);

struct Rig
{
    const PsynPluginApi* api;
    void* voice;
    PsynVoiceContext ctx{ .tempo = 120.f, .pitchbend_range_semitones = 2.f };
    std::vector<float> L, R;

    int id(const char* name) const
    {
        for (auto& [k, v] : g_paramInfo) if (v.name == name) return k;
        std::printf("  FAIL: no param named %s\n", name);
        ++g_failures;
        return -1;
    }
    void set(const char* name, float v)
    {
        const int i = id(name);
        if (i < 0) return;
        g_patchValues[i] = v;
        api->voice_on_param_change(voice, i, true, v);
    }
    void resetToDefaults()
    {
        for (auto& [k, v] : g_paramInfo) { g_patchValues[k] = v.def; api->voice_on_param_change(voice, k, true, v.def); }
        // Mute the default Env 2 -> Timbre route so the amp, tuning and sleep tests measure the
        // oscillator alone; T1 checks the route itself is present by default.
        set("Env 2 Amount A", 0.0f);
    }
    void midi(uint8_t type, uint8_t note, uint8_t vel = 100)
    {
        PsynMidiEvent ev{};
        ev.type = type; ev.data1 = note; ev.data2 = vel;
        api->voice_on_midi_event(voice, &ctx, &ev);
    }
    void render(float seconds, std::vector<int>* activity = nullptr)
    {
        const int blocks = static_cast<int>(seconds * kSampleRate / kBlock);
        float bl[kBlock], br[kBlock];
        for (int b = 0; b < blocks; ++b)
        {
            api->voice_render_audio(voice, &ctx, bl, br, nullptr, 0);
            L.insert(L.end(), bl, bl + kBlock);
            R.insert(R.end(), br, br + kBlock);
            if (activity) activity->push_back(api->voice_is_active(voice) ? 1 : 0);
        }
    }
};

int main()
{
    mkdir("models", 0755);

    PsynHostApi host{};
    host.api_version = PSYN_API_VERSION;
    host.sample_rate = kSampleRate;
    host.block_size = kBlock;
    host.slot_alloc = host_slot_alloc;
    host.slot_free = host_slot_free;
    host.patch_get_param_value = host_get_param;
    host.patch_get_param_final_value = host_get_param;
    host.patch_set_param_value = host_set_param;
    host.patch_get_sample = host_get_sample;
    host.meta_set_info = host_meta_set_info;
    host.meta_set_param_count = host_meta_set_param_count;
    host.meta_set_param = host_meta_set_param;
    host.meta_add_sample_slot = host_meta_add_sample_slot;
    host.meta_add_flat_section = host_meta_add_flat_section;
    host.meta_add_33_section = host_meta_add_33_section;
    host.meta_add_33_subsection = host_meta_add_33_subsection;
    host.meta_set_default_macro = host_meta_set_default_macro;
    host.read_file = host_read_file;
    host.write_file = host_write_file;
    host.load_wav_file = host_load_wav_file;
    host.free_wav_file = host_free_wav_file;

    const PsynPluginApi* api = psyn_plugin_entry(&host);
    if (!api) { std::printf("FAIL: plugin entry returned null\n"); return 1; }

    // After plugin entry: the SDK bridge routes operator new through the host allocator.
    // Before create_metadata: that is when the plugin scans /System/Envelopes.
    // A user wavetable for slot U 001: a falling ramp from +32767 to 0 (unipolar).
    {
        const std::string dir = g_hostFsRoot + "/System/Envelopes";
        std::system(("rm -rf '" + g_hostFsRoot + "' && mkdir -p '" + dir + "'").c_str());
        std::vector<float> ramp(256);
        for (int i = 0; i < 256; ++i) ramp[i] = 1.0f - i / 255.0f;
        // writeWav writes stereo; write mono 16-bit by hand instead.
        FILE* f = std::fopen((dir + "/001.wav").c_str(), "wb");
        auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
        auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
        std::fwrite("RIFF", 1, 4, f); u32(36 + 512); std::fwrite("WAVEfmt ", 1, 8, f);
        u32(16); u16(1); u16(1); u32(44100); u32(88200); u16(2); u16(16);
        std::fwrite("data", 1, 4, f); u32(512);
        for (float v : ramp) { int16_t s = static_cast<int16_t>(v * 32767.f); std::fwrite(&s, 2, 1, f); }
        std::fclose(f);
    }


    // T1 metadata ---------------------------------------------------------------
    std::printf("[T1] metadata\n");
    int dummyPatch = 0;
    api->create_metadata(&dummyPatch, &dummyPatch);
    CHECK(g_paramInfo.size() == 62, "expected 62 params, got %zu", g_paramInfo.size());
    for (auto& [k, v] : g_paramInfo)
    {
        std::printf("  %2d %-14s def=%-7g range=[%g, %g]%s\n", k, v.name.c_str(), v.def, v.min, v.max, v.isEnum ? " enum" : "");
        CHECK(v.def >= v.min && v.def <= v.max, "%s default outside range", v.name.c_str());
    }
    // Tile icons come from firmware substring matches on section names (SynthPatchEditor.cpp);
    // the loader injects Voice Sleep only into a section named exactly "Voice".
    std::printf("  flat sections:");
    for (const auto& n : g_flatSections) std::printf(" [%s]", n.c_str());
    std::printf("\n");
    // SynthPatchEditor.cpp: a 4x4 grid holds the sections, then macro tiles M1-M7.
    CHECK(g_flatSections.size() <= 9, "%zu flat sections; with 7 macro tiles the 16-tile grid fits 9", g_flatSections.size());
    {
        // Tile labels the firmware derives (numbered per keyword, in order).
        int envN = 0, lfoN = 0;
        std::printf("  tile labels:");
        for (const auto& n : g_flatSections)
        {
            if (n.find("Envelope") != std::string::npos) std::printf(" [Env %d]", ++envN);
            else if (n.find("LFO") != std::string::npos) std::printf(" [LFO %d]", ++lfoN);
            else std::printf(" [%s]", n.c_str());
        }
        std::printf("\n");
        CHECK(envN == 2 && lfoN == 2, "expected separate Env 1/Env 2 and LFO 1/LFO 2 tiles");
        const std::vector<std::string> wantOrder = { "Oscillator", "Voice", "LPG Filter", "Modulation",
                                                     "Envelope 1", "WT Envelope", "LFO 1", "LFO 2" };
        CHECK(g_flatSections == wantOrder, "tile order is not Osc Voice Filter Mod / Env 1 Env 2 LFO 1 LFO 2");
        // Light pages: Env 1 = Type + ADSR, Env 2 = the five WT Env controls.
        CHECK(g_flatSections.size() == 8 && g_flatSectionSizes[4] == 5 && g_flatSectionSizes[5] == 5,
              "envelope pages are not 5 controls each");
    }
    // The firmware's section list arrays hold 30 params and do not bounds-check; the loader
    // adds Voice Sleep to the Voice section, so that one must leave a spare slot.
    for (size_t i = 0; i < g_flatSections.size(); ++i)
    {
        const int limit = g_flatSections[i] == "Voice" ? 29 : 30;
        CHECK(g_flatSectionSizes[i] <= limit, "section [%s] has %d params (firmware list holds %d)",
              g_flatSections[i].c_str(), g_flatSectionSizes[i], limit);
    }
    for (const auto& n : g_flatSections)
    {
        static const char* kIconKeys[] = { "Amp Envelope", "Amplifier", "Envelope", "Filter", "Voice", "LFO",
                                           "Modulation", "Oscillator", "Shaper", "Mixer", "FX" };
        bool matched = false;
        for (const char* k : kIconKeys) matched |= n.find(k) != std::string::npos;
        CHECK(matched, "section [%s] has no icon keyword and falls back to the gear", n.c_str());
    }
    CHECK(std::find(g_flatSections.begin(), g_flatSections.end(), "Voice") != g_flatSections.end(),
          "no section named exactly \"Voice\" for the firmware's Voice Sleep switch");
    // Tooling modes for tools/presets.py (the normal test run ignores them).
    if (const char* dumpPath = std::getenv("MACRO_DUMP_PARAMS"))
    {
        FILE* f = std::fopen(dumpPath, "w");
        for (auto& [k, v] : g_paramInfo)
            std::fprintf(f, "%d\t%s\t%g\t%g\t%g\t%d\n", k, v.name.c_str(), v.def, v.min, v.max, v.isEnum ? 1 : 0);
        std::fclose(f);
        std::printf("dumped %zu params to %s\n", g_paramInfo.size(), dumpPath);
        return 0;
    }
    if (const char* listPath = std::getenv("MACRO_RENDER"))
    {
        // Each line: <wav path>\t<phrase>\t<note>\t<id>=<value>;<id>=<value>;...
        // phrase: hold (one long note), pluck (four short notes), drum (four hits), chord-hold.
        PsynVoiceContext rctx{ .tempo = 120.f, .pitchbend_range_semitones = 2.f };
        FILE* f = std::fopen(listPath, "r");
        char line[8192];
        while (f && std::fgets(line, sizeof line, f))
        {
            std::string l(line);
            if (!l.empty() && l.back() == '\n') l.pop_back();
            if (l.empty()) continue;
            const size_t t1 = l.find('\t'), t2 = l.find('\t', t1 + 1), t3 = l.find('\t', t2 + 1);
            const std::string wav = l.substr(0, t1), phrase = l.substr(t1 + 1, t2 - t1 - 1);
            const int note = std::atoi(l.substr(t2 + 1, t3 - t2 - 1).c_str());
            std::map<int, float> values;
            for (auto& [k, v] : g_paramInfo) values[k] = v.def;
            std::string rest = l.substr(t3 + 1);
            size_t pos = 0;
            while (pos < rest.size())
            {
                size_t semi = rest.find(';', pos);
                if (semi == std::string::npos) semi = rest.size();
                const std::string kv = rest.substr(pos, semi - pos);
                const size_t eq = kv.find('=');
                if (eq != std::string::npos) values[std::atoi(kv.substr(0, eq).c_str())] = std::strtof(kv.substr(eq + 1).c_str(), nullptr);
                pos = semi + 1;
            }
            void* v = api->create_voice(2);
            api->voice_set_patch(v, &dummyPatch);
            for (auto& [k, val] : values) api->voice_on_param_change(v, k, true, val);
            std::vector<float> L, R;
            float bl[kBlock], br[kBlock];
            auto run = [&](float sec) {
                const int blocks = static_cast<int>(sec * kSampleRate / kBlock);
                for (int b = 0; b < blocks; ++b) { api->voice_render_audio(v, &rctx, bl, br, nullptr, 0); L.insert(L.end(), bl, bl + kBlock); R.insert(R.end(), br, br + kBlock); }
            };
            auto on = [&](int n) { PsynMidiEvent e{}; e.type = PSYN_MIDI_NOTE_ON; e.data1 = (uint8_t)n; e.data2 = 100; api->voice_on_midi_event(v, &rctx, &e); };
            auto off = [&](int n) { PsynMidiEvent e{}; e.type = PSYN_MIDI_NOTE_OFF; e.data1 = (uint8_t)n; api->voice_on_midi_event(v, &rctx, &e); };
            if (phrase == "pluck")
            {
                const int seq[4] = { 0, 7, 12, 3 };
                for (int i = 0; i < 4; ++i) { on(note + seq[i]); run(0.25f); off(note + seq[i]); run(0.25f); }
                run(1.0f);
            }
            else if (phrase == "drum")
            {
                for (int i = 0; i < 4; ++i) { on(note); run(0.05f); off(note); run(0.45f); }
                run(1.0f);
            }
            else
            {
                on(note); run(2.5f); off(note); run(1.5f);
            }
            float peak = 0; double sum = 0; bool finite = true; size_t sounding = 0;
            for (size_t i = 0; i < L.size(); ++i)
            {
                finite &= std::isfinite(L[i]) && std::isfinite(R[i]);
                const float a = std::max(std::fabs(L[i]), std::fabs(R[i]));
                peak = std::max(peak, a);
                if (a > 1e-3f) { sum += 0.5 * (double(L[i]) * L[i] + double(R[i]) * R[i]); ++sounding; }
            }
            const double rmsSounding = sounding ? std::sqrt(sum / sounding) : 0.0;
            const bool asleep = !api->voice_is_active(v);
            api->destroy_voice(v);
            writeWav(wav, L, R);
            std::printf("STAT\t%s\t%.5f\t%.5f\t%d\t%d\t%.3f\n", wav.c_str(), peak, rmsSounding, finite ? 1 : 0, asleep ? 1 : 0,
                        double(sounding) / std::max<size_t>(1, L.size()));
        }
        if (f) std::fclose(f);
        return 0;
    }

    {
        int destA = -1, amtA = -1;
        for (auto& [k, v] : g_paramInfo)
        {
            if (v.name == "Env 2 Dest A") destA = k;
            if (v.name == "Env 2 Amount A") amtA = k;
        }
        CHECK(destA >= 0 && amtA >= 0 && g_paramInfo[destA].def == 3.0f && std::fabs(g_paramInfo[amtA].def - 0.3f) < 1e-3f,
              "default Env 2 -> Timbre (+30%%) route missing");
    }
    char buf[64];
    const int modelId = [&] { for (auto& [k, v] : g_paramInfo) if (v.name == "Model") return k; return -1; }();
    std::vector<std::string> modelNames;
    for (int m = 0; m < 24; ++m)
    {
        api->format_param(&dummyPatch, modelId, static_cast<float>(m), buf, sizeof buf);
        modelNames.push_back(buf);
    }

    Rig rig{ api, api->create_voice(0) };
    CHECK(rig.voice != nullptr, "create_voice returned null");
    if (!rig.voice) return 1;
    api->voice_set_patch(rig.voice, &dummyPatch);
    rig.resetToDefaults();

    // T2 every model, gate mode ----------------------------------------------------
    std::printf("[T2] all 24 models, LPG Gate, A3 = 220 Hz\n");
    // Menu indices of models with a clean, stable fundamental at default settings.
    const std::vector<int> cleanPitch = { 0, 1, 3, 4, 5, 16, 17, 21 };
    std::vector<float> demoL, demoR;
    for (int m = 0; m < 24; ++m)
    {
        rig.L.clear(); rig.R.clear();
        rig.resetToDefaults();
        rig.set("Model", static_cast<float>(m));
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        rig.render(0.6f);
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        std::vector<int> act;
        rig.render(1.5f, &act);

        bool finite = true;
        float peak = 0;
        for (float s : rig.L) { finite &= std::isfinite(s); peak = std::max(peak, std::fabs(s)); }
        const int sleptAtBlock = static_cast<int>(std::find(act.begin(), act.end(), 0) - act.begin());
        const float sleptAfterRelease = sleptAtBlock * kBlock / float(kSampleRate);
        float f0 = 0, cents = NAN;
        const bool isClean = std::find(cleanPitch.begin(), cleanPitch.end(), m) != cleanPitch.end();
        if (isClean)
        {
            const int a = static_cast<int>(0.1f * kSampleRate), len = static_cast<int>(0.35f * kSampleRate);
            f0 = estimatePitch(rig.L.data() + a, len, kSampleRate);
            cents = f0 > 0 ? 1200.f * std::log2(f0 / 220.f) : NAN;
        }
        std::printf("  %2d %-15s peak=%.3f %s sleeps %.2fs after release%s",
                    m, modelNames[m].c_str(), peak, finite ? "finite" : "NaN!",
                    sleptAfterRelease, sleptAtBlock >= static_cast<int>(act.size()) ? " (NEVER)" : "");
        if (isClean) std::printf("  f0=%.2f Hz (%+.2f c)", f0, cents);
        std::printf("\n");
        CHECK(finite, "model %d produced non-finite samples", m);
        CHECK(peak > 0.02f, "model %d is silent (peak %.4f)", m, peak);
        CHECK(peak < 1.5f, "model %d clips hard (peak %.3f)", m, peak);
        CHECK(sleptAtBlock < static_cast<int>(act.size()), "model %d never went idle after release", m);
        if (isClean) CHECK(std::isfinite(cents) && std::fabs(cents) < 3.0f, "model %d tuning %.2f c", m, cents);

        std::string file = modelNames[m];
        for (char& c : file) if (c == ' ' || c == '/' || c == '+') c = '_';
        char path[160];
        std::snprintf(path, sizeof path, "models/%02d_%s.wav", m, file.c_str());
        CHECK(writeWav(path, rig.L, rig.R), "could not write %s", path);
        const size_t keep = static_cast<size_t>(1.0f * kSampleRate);
        demoL.insert(demoL.end(), rig.L.begin(), rig.L.begin() + std::min(keep, rig.L.size()));
        demoR.insert(demoR.end(), rig.R.begin(), rig.R.begin() + std::min(keep, rig.R.size()));
    }
    writeWav("demo.wav", demoL, demoR);

    // T3 ping mode sleeps while held -------------------------------------------------
    std::printf("[T3] LPG Ping decays and sleeps while the key is still held\n");
    rig.resetToDefaults();
    rig.set("Amp Mode", 1);
    rig.set("LPG Decay", 0.3f);
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    std::vector<int> act;
    rig.render(3.0f, &act);
    const int slept = static_cast<int>(std::find(act.begin(), act.end(), 0) - act.begin());
    std::printf("  went idle after %.2fs (key held)\n", slept * kBlock / float(kSampleRate));
    CHECK(slept < static_cast<int>(act.size()), "ping voice never went idle");
    CHECK(rms(rig.L, 0, 4410) > 10 * rms(rig.L, rig.L.size() - 4410, rig.L.size()), "ping did not decay");

    // T4 sleeping voice is silent; retrigger re-strikes ------------------------------
    std::printf("[T4] silent while idle; repeated note re-strikes\n");
    float idleBuf[kBlock], idleBufR[kBlock];
    api->voice_render_audio(rig.voice, &rig.ctx, idleBuf, idleBufR, nullptr, 0);
    float idlePeak = 0;
    for (float s : idleBuf) idlePeak = std::max(idlePeak, std::fabs(s));
    CHECK(idlePeak == 0.0f, "idle voice output %.6f", idlePeak);
    // Same note again while still held: must strike again.
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    rig.render(0.3f);
    const float strike2 = rms(rig.L, 0, rig.L.size());
    std::printf("  re-strike RMS %.4f\n", strike2);
    CHECK(strike2 > 0.01f, "repeated note-on did not re-strike");
    // Two quick notes on one voice in ping mode, the second 250 ms in.
    rig.L.clear(); rig.R.clear();
    rig.set("LPG Decay", 0.15f);
    rig.midi(PSYN_MIDI_NOTE_ON, 60);
    rig.render(0.25f);
    rig.midi(PSYN_MIDI_NOTE_ON, 64);
    rig.render(0.25f);
    const size_t at = static_cast<size_t>(0.25f * kSampleRate);
    const float before = rms(rig.L, at - 2205, at), after = rms(rig.L, at + 441, at + 2646);
    std::printf("  RMS before 2nd note %.4f, after %.4f\n", before, after);
    CHECK(after > 0.02f && after > 2.0f * before, "second note did not re-strike the LPG");
    rig.midi(PSYN_MIDI_NOTE_OFF, 64);
    rig.midi(PSYN_MIDI_NOTE_OFF, 60);

    // T2b tuning across the keyboard and through Tune / Fine ------------------------
    std::printf("[T2b] tuning across notes and with Tune/Fine (Virtual Analog)\n");
    struct TuneCase { int note; float tune, fine; };
    const TuneCase tuneCases[] = { { 33, 0, 0 }, { 57, 0, 0 }, { 81, 0, 0 }, { 57, 7, 50 }, { 57, -12, -25 } };
    for (const auto& tc : tuneCases)
    {
        rig.resetToDefaults();
        rig.set("Tune", tc.tune);
        rig.set("Fine", tc.fine);
        rig.L.clear(); rig.R.clear();
        rig.midi(PSYN_MIDI_NOTE_ON, static_cast<uint8_t>(tc.note));
        rig.render(0.6f);
        rig.midi(PSYN_MIDI_NOTE_OFF, static_cast<uint8_t>(tc.note));
        rig.render(1.0f);
        const float expected = 440.f * std::pow(2.f, (tc.note - 69 + tc.tune + tc.fine * 0.01f) / 12.f);
        const int a = static_cast<int>(0.1f * kSampleRate), len = static_cast<int>(0.45f * kSampleRate);
        const float f0 = estimatePitch(rig.L.data() + a, len, kSampleRate);
        const float cents = f0 > 0 ? 1200.f * std::log2(f0 / expected) : NAN;
        std::printf("  note %d tune %+g fine %+g: expected %.2f Hz, got %.2f Hz (%+.2f c)\n",
                    tc.note, tc.tune, tc.fine, expected, f0, cents);
        CHECK(std::isfinite(cents) && std::fabs(cents) < 3.0f, "tuning off at note %d tune %g fine %g", tc.note, tc.tune, tc.fine);
    }

    // T7 note-on during the release fade ----------------------------------------------
    std::printf("[T7] note-on during the release fade restores full level\n");
    rig.resetToDefaults();
    rig.set("Env 1 Release", 1.0f);
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    rig.render(0.6f);
    const float held = rms(rig.L, static_cast<size_t>(0.4f * kSampleRate), static_cast<size_t>(0.6f * kSampleRate));
    rig.midi(PSYN_MIDI_NOTE_OFF, 57);
    rig.render(0.4f); // mid-release
    const size_t relEnd = rig.L.size();
    const float midRelease = rms(rig.L, relEnd - 4410, relEnd);
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    std::vector<int> act7;
    rig.render(0.6f, &act7);
    const float restored = rms(rig.L, relEnd + static_cast<size_t>(0.4f * kSampleRate), relEnd + static_cast<size_t>(0.6f * kSampleRate));
    float peak7 = 0;
    bool finite7 = true;
    for (size_t i = relEnd; i < rig.L.size(); ++i) { finite7 &= std::isfinite(rig.L[i]); peak7 = std::max(peak7, std::fabs(rig.L[i])); }
    std::printf("  held RMS %.4f, mid-release %.4f, after re-trigger %.4f\n", held, midRelease, restored);
    CHECK(midRelease < 0.8f * held, "release fade not audible before re-trigger");
    CHECK(restored > 0.9f * held && restored < 1.1f * held, "re-trigger did not restore the held level");
    CHECK(finite7 && peak7 < 1.5f, "re-trigger produced non-finite or clipping output");
    CHECK(std::find(act7.begin(), act7.end(), 0) == act7.end(), "voice slept while held after re-trigger");
    rig.midi(PSYN_MIDI_NOTE_OFF, 57);
    rig.render(3.0f);

    // T8 Ping mode must not cut sparse models early ---------------------------------
    std::printf("[T8] Ping sleep follows the LPG, not output gaps\n");
    auto pingSleepSeconds = [&](int model, float timbre, float harmonics)
    {
        rig.resetToDefaults();
        rig.set("Amp Mode", 1);
        rig.set("LPG Decay", 0.6f); // LPG closes to 1e-4 in about 3.6 s (measured)
        rig.set("Model", static_cast<float>(model));
        rig.set("Timbre", timbre);
        rig.set("Harmonics", harmonics);
        rig.L.clear(); rig.R.clear();
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        std::vector<int> a;
        rig.render(8.0f, &a);
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        rig.render(0.5f);
        const auto it = std::find(a.begin(), a.end(), 0);
        return it == a.end() ? -1.0f : (it - a.begin()) * kBlock / float(kSampleRate);
    };
    const float vaSleep = pingSleepSeconds(0, 0.5f, 0.5f);        // continuous source
    const float particleSleep = pingSleepSeconds(10, 0.05f, 0.5f); // sparse: low density
    const float speechSleep = pingSleepSeconds(7, 0.5f, 0.6f);     // word bank (self-enveloped)
    std::printf("  sleeps after: Virtual Analog %.2fs, Particle (sparse) %.2fs, Speech (words) %.2fs\n",
                vaSleep, particleSleep, speechSleep);
    CHECK(vaSleep > 0.0f, "VA ping never slept within 8 s");
    CHECK(particleSleep >= 0.9f * vaSleep, "sparse Particle slept at %.2fs, before the LPG closed (VA %.2fs)", particleSleep, vaSleep);
    CHECK(speechSleep > 0.3f, "Speech slept after only %.2fs (or never slept: -1)", speechSleep);

    // T9 waking from sleep starts from silence (Gate mode, long Attack) ----------------
    std::printf("[T9] note after the voice slept starts from silence, not the frozen LPG tail\n");
    auto onsetVsHeld = [&](float releaseSec)
    {
        rig.resetToDefaults();
        rig.set("Env 1 Attack", 0.5f);
        rig.set("Env 1 Release", releaseSec);
        rig.L.clear(); rig.R.clear();
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        rig.render(1.0f);
        const float held = rms(rig.L, static_cast<size_t>(0.8f * kSampleRate), static_cast<size_t>(1.0f * kSampleRate));
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        std::vector<int> a;
        rig.render(2.0f, &a);
        const bool slept = std::find(a.begin(), a.end(), 0) != a.end();
        const size_t at = rig.L.size();
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        rig.render(0.1f);
        const float onset = rms(rig.L, at, at + static_cast<size_t>(0.02f * kSampleRate));
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        rig.render(2.0f);
        std::printf("  Release %.2fs: slept=%d held RMS %.4f, first 20 ms after wake %.4f (%.1f%%)\n",
                    releaseSec, slept ? 1 : 0, held, onset, 100.f * onset / held);
        CHECK(slept, "voice did not sleep before the wake test (Release %.2f)", releaseSec);
        CHECK(onset < 0.1f * held, "wake onset %.1f%% of held level with Attack 0.5 s (Release %.2f)", 100.f * onset / held, releaseSec);
    };
    onsetVsHeld(0.01f);
    onsetVsHeld(0.3f);

    // T10 reset() silences at once and forgets held notes ------------------------------
    std::printf("[T10] reset (patch load / instrument change) silences and clears note history\n");
    rig.resetToDefaults();
    rig.set("Model", 12); // Modal: rings on after the strike
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    rig.midi(PSYN_MIDI_NOTE_ON, 60); // held stack: 57, 60
    rig.render(0.3f);
    CHECK(api->voice_reset != nullptr, "voice_reset not exported");
    api->voice_reset(rig.voice);
    const size_t afterReset = rig.L.size();
    std::vector<int> act10;
    rig.render(0.2f, &act10);
    float resetPeak = 0;
    for (size_t i = afterReset; i < rig.L.size(); ++i) resetPeak = std::max(resetPeak, std::fabs(rig.L[i]));
    std::printf("  peak after reset %.6f, active after reset %d\n", resetPeak, act10.empty() ? -1 : act10.front());
    CHECK(resetPeak == 0.0f, "voice still sounding after reset (peak %.5f)", resetPeak);
    CHECK(!act10.empty() && act10.front() == 0, "voice still active after reset");
    rig.midi(PSYN_MIDI_NOTE_OFF, 60); // stale history would re-strike 57 here
    std::vector<int> act10b;
    rig.render(0.2f, &act10b);
    CHECK(std::find(act10b.begin(), act10b.end(), 1) == act10b.end(), "note-off after reset re-struck a forgotten held note");
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 64);
    rig.render(0.3f);
    CHECK(rms(rig.L, 0, rig.L.size()) > 0.01f, "voice does not play again after reset");
    rig.midi(PSYN_MIDI_NOTE_OFF, 64);
    rig.render(3.0f);

    // T11 slow Speech word is not cut before it speaks ---------------------------------
    std::printf("[T11] slow Speech word (silent first frame > 250 ms) still speaks\n");
    rig.resetToDefaults();
    rig.set("Model", 7);
    rig.set("Amp Mode", 1);
    rig.set("Harmonics", 0.5f);
    rig.set("Morph", 0.0f);
    rig.set("Timbre", 0.0f);
    rig.set("Plaits Env > Morph", -1.0f);
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    std::vector<int> act11;
    rig.render(12.0f, &act11);
    float speechPeak = 0;
    for (float s : rig.L) speechPeak = std::max(speechPeak, std::fabs(s));
    const auto sl = std::find(act11.begin(), act11.end(), 0);
    std::printf("  peak %.4f, slept after %.2fs\n", speechPeak, sl == act11.end() ? -1.f : (sl - act11.begin()) * kBlock / float(kSampleRate));
    CHECK(speechPeak > 0.05f, "slow Speech word never sounded (peak %.5f)", speechPeak);
    CHECK(sl != act11.end(), "slow Speech voice never went idle after its word (12 s)");
    rig.midi(PSYN_MIDI_NOTE_OFF, 57);
    rig.render(1.0f);
    // No-sleep reference: Gate mode with the key held never sleeps, and word playback
    // bypasses the LPG, so this is the same word rendered to the end. Nothing audible
    // may remain after the moment the Ping voice went to sleep.
    if (sl != act11.end())
    {
        const size_t sleptAt = static_cast<size_t>(sl - act11.begin()) * kBlock;
        rig.set("Amp Mode", 0);
        rig.L.clear(); rig.R.clear();
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        rig.render(12.0f);
        float refPeak = 0, tailPeak = 0;
        for (size_t i = 0; i < rig.L.size(); ++i)
        {
            refPeak = std::max(refPeak, std::fabs(rig.L[i]));
            if (i >= sleptAt) tailPeak = std::max(tailPeak, std::fabs(rig.L[i]));
        }
        std::printf("  no-sleep reference: peak %.4f, peak after the sleep point %.6f\n", refPeak, tailPeak);
        CHECK(refPeak > 0.05f, "no-sleep reference is silent; the comparison proves nothing");
        CHECK(tailPeak < 1e-3f, "sleep cut off audible speech (reference peak %.4f after the sleep point)", tailPeak);
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        rig.render(2.0f);
    }

    // T12 ADSR: Sustain level and Attack time shape Gate-mode output ------------------
    std::printf("[T12] Gate-mode ADSR: Sustain level and Attack time\n");
    auto heldRms = [&](float sustain, float attack, float* early)
    {
        rig.resetToDefaults();
        rig.set("Env 1 Sustain", sustain);
        rig.set("Env 1 Attack", attack);
        rig.set("Env 1 Decay", 0.05f);
        rig.L.clear(); rig.R.clear();
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        rig.render(1.4f);
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        rig.render(2.0f);
        if (early) *early = rms(rig.L, 0, static_cast<size_t>(0.05f * kSampleRate));
        return rms(rig.L, static_cast<size_t>(1.2f * kSampleRate), static_cast<size_t>(1.4f * kSampleRate));
    };
    const float sFull = heldRms(1.0f, 0.0f, nullptr);
    const float sLow = heldRms(0.4f, 0.0f, nullptr);
    float earlySlow = 0;
    const float sSlow = heldRms(1.0f, 1.0f, &earlySlow);
    std::printf("  held RMS: Sustain 1.0 %.4f, Sustain 0.4 %.4f (ratio %.2f); Attack 1 s: first 50 ms %.4f vs held %.4f\n",
                sFull, sLow, sLow / sFull, earlySlow, sSlow);
    // Regression pin, not a spec: the bounds bracket the measured 0.36 (the LPG darkens as it
    // closes, so RMS falls faster than the level). It catches a wrong LEVEL curve (a linear
    // curve gives 0.73) or a stuck stage, not small calibration drift.
    CHECK(sLow / sFull > 0.2f && sLow / sFull < 0.5f, "Sustain 0.4 gave RMS ratio %.2f (pinned near 0.36)", sLow / sFull);
    CHECK(earlySlow < 0.15f * sSlow, "Attack 1 s: first 50 ms at %.0f%% of held level", 100.f * earlySlow / sSlow);

    auto f0At = [&](float a, float b)
    {
        return estimatePitch(rig.L.data() + static_cast<int>(a * kSampleRate),
                             static_cast<int>((b - a) * kSampleRate), kSampleRate);
    };
    auto centsOff = [](float f, float target) { return f > 0 ? 1200.f * std::log2(f / target) : 9999.f; };

    // T13 LFO (Tracker wavetable F 049, tempo-synced) -> Pitch ---------------------------
    std::printf("[T13] LFO 1 -> Pitch: F 049 gate shape, 8 steps at 120 BPM, bipolar, +/-12 st\n");
    rig.resetToDefaults();
    rig.set("LFO 1 Wave", 48);    // F 049: two 50%-duty pulses per cycle
    rig.set("LFO 1 Rate", 8);     // 8 steps = 1 s at 120 BPM
    rig.set("LFO 1 Polarity", 1); // Bi
    rig.set("LFO 1 Retrig", 1);   // Note
    rig.set("LFO 1 Dest A", 1);   // Pitch
    rig.set("LFO 1 Amount A", 0.5f);
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    rig.render(1.0f);
    rig.midi(PSYN_MIDI_NOTE_OFF, 57);
    rig.render(2.0f);
    {
        const float hi1 = f0At(0.04f, 0.22f), lo1 = f0At(0.29f, 0.47f), hi2 = f0At(0.54f, 0.72f), lo2 = f0At(0.79f, 0.97f);
        std::printf("  segments: %.1f Hz, %.1f Hz, %.1f Hz, %.1f Hz (expect 440, 110, 440, 110)\n", hi1, lo1, hi2, lo2);
        CHECK(std::fabs(centsOff(hi1, 440.f)) < 5 && std::fabs(centsOff(hi2, 440.f)) < 5, "LFO high segments not +12 st");
        CHECK(std::fabs(centsOff(lo1, 110.f)) < 5 && std::fabs(centsOff(lo2, 110.f)) < 5, "LFO low segments not -12 st");
    }

    // T14 LFO -> Trigger re-strikes a held Ping note -------------------------------------
    std::printf("[T14] LFO 1 -> Trigger re-strikes a held LPG Ping note\n");
    auto countStrikes = [&](bool routeTrigger)
    {
        rig.resetToDefaults();
        rig.set("Amp Mode", 1);
        rig.set("LPG Decay", 0.15f);
        rig.set("LFO 1 Wave", 48);
        rig.set("LFO 1 Rate", 8);
        rig.set("LFO 1 Polarity", 0); // Uni: 0 or 1
        rig.set("LFO 1 Retrig", 1);
        if (routeTrigger)
        {
            rig.set("LFO 1 Dest A", 7); // Trigger
            rig.set("LFO 1 Amount A", 1.0f);
        }
        rig.L.clear(); rig.R.clear();
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        rig.render(2.0f);
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        rig.render(2.0f);
        // RMS in 10 ms windows over the first 2 s; a strike is a rise from < 20% to > 60% of max.
        std::vector<float> w;
        for (size_t a = 0; a + 441 <= static_cast<size_t>(2.0f * kSampleRate); a += 441) w.push_back(rms(rig.L, a, a + 441));
        const float mx = *std::max_element(w.begin(), w.end());
        int strikes = 0;
        bool low = true;
        for (float v : w)
        {
            if (low && v > 0.6f * mx) { ++strikes; low = false; }
            else if (!low && v < 0.2f * mx) { low = true; }
        }
        return strikes;
    };
    const int strikesPlain = countStrikes(false);
    const int strikesLfo = countStrikes(true);
    std::printf("  strikes in 2 s: key only %d, with LFO -> Trigger %d (expect 1 and 4)\n", strikesPlain, strikesLfo);
    CHECK(strikesPlain == 1, "held Ping note struck %d times without a trigger route", strikesPlain);
    CHECK(strikesLfo == 4, "LFO -> Trigger gave %d strikes in 2 s (pulses at 0, 0.5, 1.0, 1.5 s)", strikesLfo);

    // T15 Env 2 -> Pitch sweep ----------------------------------------------------------
    std::printf("[T15] Env 2 -> Pitch: a decaying sweep from +12 st down to the note\n");
    rig.resetToDefaults();
    rig.set("Env 2 WT Wave", 0);        // F 001: an instant rise and a smooth decay
    rig.set("Env 2 WT Duration", 2.0f);
    rig.set("Env 2 Dest A", 1); // Pitch (replaces the default Timbre route)
    rig.set("Env 2 Amount A", 0.5f);
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    rig.render(4.0f);
    rig.midi(PSYN_MIDI_NOTE_OFF, 57);
    rig.render(2.0f);
    {
        const float early = f0At(0.10f, 0.25f), late = f0At(3.2f, 3.6f);
        std::printf("  early %.1f Hz, after the decay %.1f Hz (expect > 300, then 220)\n", early, late);
        CHECK(early > 300.f, "Env 2 -> Pitch did not raise the start of the note (%.1f Hz)", early);
        CHECK(std::fabs(centsOff(late, 220.f)) < 5, "pitch did not settle back to 220 Hz (%.1f Hz)", late);
    }

    // T16 user wavetable from /System/Envelopes/001.wav drives LFO wave U 001 -----------
    std::printf("[T16] LFO wave U 001 uses /System/Envelopes/001.wav (a falling ramp)\n");
    rig.resetToDefaults();
    rig.set("LFO 1 Wave", 128); // U 001
    rig.set("LFO 1 Rate", 8);   // 1 s
    rig.set("LFO 1 Polarity", 0);
    rig.set("LFO 1 Retrig", 1);
    rig.set("LFO 1 Dest A", 1);
    rig.set("LFO 1 Amount A", 0.5f); // 0..+12 st
    rig.L.clear(); rig.R.clear();
    rig.midi(PSYN_MIDI_NOTE_ON, 57);
    rig.render(1.0f);
    rig.midi(PSYN_MIDI_NOTE_OFF, 57);
    rig.render(2.0f);
    {
        const float start = f0At(0.03f, 0.12f), end = f0At(0.85f, 0.97f);
        std::printf("  start of cycle %.1f Hz, end of cycle %.1f Hz (ramp: about 420 falling to about 230)\n", start, end);
        CHECK(start > 380.f && end < 260.f && end > 215.f, "U 001 did not follow the user .wav ramp");
    }

    // Fresh-voice renders: identical starting state, so two renders can be compared sample by sample.
    auto renderFresh = [&](std::map<std::string, float> overrides, bool muteDefaultEnv2, float seconds,
                           float retrigAt, std::vector<int>* activity, float noteOffAt = -1.0f) {
        std::map<int, float> values;
        for (auto& [k, v] : g_paramInfo) values[k] = v.def;
        auto idOf = [&](const std::string& n) { for (auto& [k, v] : g_paramInfo) if (v.name == n) return k; return -1; };
        if (muteDefaultEnv2) values[idOf("Env 2 Amount A")] = 0.0f;
        for (auto& [n, v] : overrides)
        {
            const int id = idOf(n);
            CHECK(id >= 0, "renderFresh: no param %s", n.c_str());
            if (id >= 0) values[id] = v;
        }
        void* v = api->create_voice(1);
        api->voice_set_patch(v, &dummyPatch);
        for (auto& [k, val] : values) api->voice_on_param_change(v, k, true, val);
        PsynMidiEvent ev{};
        ev.type = PSYN_MIDI_NOTE_ON; ev.data1 = 57; ev.data2 = 100;
        api->voice_on_midi_event(v, &rig.ctx, &ev);
        std::vector<float> out;
        float bl[kBlock], br[kBlock];
        const int blocks = static_cast<int>(seconds * kSampleRate / kBlock);
        const int retrigBlock = retrigAt > 0 ? static_cast<int>(retrigAt * kSampleRate / kBlock) : -1;
        const int offBlock = noteOffAt > 0 ? static_cast<int>(noteOffAt * kSampleRate / kBlock) : -1;
        for (int b = 0; b < blocks; ++b)
        {
            if (b == retrigBlock) api->voice_on_midi_event(v, &rig.ctx, &ev);
            if (b == offBlock)
            {
                PsynMidiEvent offEv = ev;
                offEv.type = PSYN_MIDI_NOTE_OFF;
                api->voice_on_midi_event(v, &rig.ctx, &offEv);
            }
            api->voice_render_audio(v, &rig.ctx, bl, br, nullptr, 0);
            out.insert(out.end(), bl, bl + kBlock);
            if (activity) activity->push_back(api->voice_is_active(v) ? 1 : 0);
        }
        api->destroy_voice(v);
        return out;
    };
    auto relDiff = [](const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to) {
        double d = 0, r = 0;
        for (size_t i = from; i < to && i < a.size() && i < b.size(); ++i) { d += double(a[i] - b[i]) * (a[i] - b[i]); r += double(b[i]) * b[i]; }
        return r > 0 ? std::sqrt(d / r) : (d > 0 ? 1e9 : 0.0);
    };
    const size_t all = static_cast<size_t>(0.5f * kSampleRate);

    // T17 every source x slot x CV destination changes the sound -------------------------
    std::printf("[T17] every source x slot x destination is live (4 x 2 x 7 routes)\n");
    {
        // LFOs move during the render; Plaits' internal envelope on Timbre makes extra strikes
        // audible; a re-trigger at 0.25 s lets the envelopes reach Model, which latches at strikes.
        const std::map<std::string, float> base = {
            { "LFO 1 Rate", 14 }, { "LFO 2 Rate", 12 }, { "Plaits Env > Timbre", 0.5f },
            // Env 2 (WT) jumps to its first point at each strike, so Trigger from it only adds
            // strikes of its own with a multi-pulse shape: F 049's second pulse starts halfway through
            // its duration; at 0.3 s that is 0.15 s after each strike, inside this 0.5 s render.
            { "Env 2 WT Wave", 48 }, { "Env 2 WT Duration", 0.3f },
        };
        const auto refA = renderFresh(base, true, 0.5f, 0.25f, nullptr);
        const auto refB = renderFresh(base, true, 0.5f, 0.25f, nullptr);
        CHECK(relDiff(refA, refB, 0, all) == 0.0, "fresh-voice renders are not deterministic");
        static const char* kSrc[4] = { "Env 1", "Env 2", "LFO 1", "LFO 2" };
        static const char* kDest[8] = { "Off", "Pitch", "Harmonics", "Timbre", "Morph", "Model", "Level", "Trigger" };
        int dead = 0;
        for (int src = 0; src < 4; ++src)
            for (int slot = 0; slot < 2; ++slot)
                for (int dest = 1; dest <= 7; ++dest)
                {
                    auto o = base;
                    const std::string s = kSrc[src], sl = slot == 0 ? "A" : "B";
                    o[s + " Dest " + sl] = static_cast<float>(dest);
                    o[s + " Amount " + sl] = 0.6f;
                    const double d = relDiff(renderFresh(o, true, 0.5f, 0.25f, nullptr), refA, 0, all);
                    if (d < 0.02)
                    {
                        ++dead;
                        std::printf("  dead route: %s slot %s -> %s (diff %.4f)\n", kSrc[src], sl.c_str(), kDest[dest], d);
                    }
                }
        std::printf("  %d of 56 routes changed the output by >= 2%% RMS\n", 56 - dead);
        CHECK(dead == 0, "%d routes had no measurable effect", dead);
    }

    // T18 Model CV latches at the strike, like the module ---------------------------------
    std::printf("[T18] LFO -> Model selects the model at the strike and holds it\n");
    {
        // F 049 Uni is 1 for the first quarter cycle, so the strike latches +0.3 (+7 models:
        // Virtual Analog -> Speech). "fast" drops to 0 at 0.25 s (1 s cycle); "slow" stays at 1
        // until 0.5 s (2 s cycle). Both have the same history until 0.25 s, so if the model is
        // latched they must stay sample-identical after the drop.
        auto route = [](float rate) {
            return std::map<std::string, float>{ { "LFO 1 Wave", 48 }, { "LFO 1 Rate", rate }, { "LFO 1 Polarity", 0 },
                                                 { "LFO 1 Retrig", 1 }, { "LFO 1 Dest A", 5 }, { "LFO 1 Amount A", 0.3f } };
        };
        const auto fast = renderFresh(route(8), true, 0.5f, -1, nullptr);
        const auto slow = renderFresh(route(6), true, 0.5f, -1, nullptr);
        const auto va = renderFresh({}, true, 0.5f, -1, nullptr);
        const size_t drop = static_cast<size_t>(0.25f * kSampleRate);
        const double afterDrop = relDiff(fast, slow, drop, all), vsVa = relDiff(fast, va, 0, all);
        std::printf("  after the LFO drops: fast vs slow %.6f (latched = 0); routed vs unrouted %.3f\n", afterDrop, vsVa);
        CHECK(afterDrop == 0.0, "model changed when the Model CV dropped mid-note (diff %.4f)", afterDrop);
        CHECK(vsVa > 0.5, "Model CV had no effect");
    }

    // T19 Level CV: tremolo in Gate mode; replaces the strike in Ping mode -------------------
    std::printf("[T19] LFO -> Level in LPG Gate and LPG Ping\n");
    {
        auto segRms = [&](const std::vector<float>& x, float a, float b) {
            return rms(x, static_cast<size_t>(a * kSampleRate), static_cast<size_t>(b * kSampleRate));
        };
        // LPG Decay 0: the simulated vactrol closes slowly at longer settings (1.5 s at 50%),
        // which limits tremolo depth. That is Plaits' behaviour; the test wants it fast.
        const auto gateMode = renderFresh({ { "LPG Decay", 0.0f }, { "LFO 1 Wave", 48 }, { "LFO 1 Rate", 8 }, { "LFO 1 Polarity", 1 },
                                            { "LFO 1 Retrig", 1 }, { "LFO 1 Dest A", 6 }, { "LFO 1 Amount A", -0.5f } },
                                          true, 1.0f, -1, nullptr);
        const float gHi = segRms(gateMode, 0.30f, 0.45f), gLo = segRms(gateMode, 0.55f, 0.70f);
        std::printf("  Gate: RMS where the LFO opens %.4f, where it closes %.4f\n", gHi, gLo);
        CHECK(gHi > 2.0f * gLo, "Level CV did not modulate the Gate-mode level");
        std::vector<int> act;
        const auto pingMode = renderFresh({ { "Amp Mode", 1 }, { "LPG Decay", 0.0f }, { "LFO 1 Wave", 48 }, { "LFO 1 Rate", 8 },
                                            { "LFO 1 Polarity", 0 }, { "LFO 1 Retrig", 1 }, { "LFO 1 Dest A", 6 },
                                            { "LFO 1 Amount A", 1.0f } },
                                          true, 2.0f, -1, &act);
        const float pOpen = segRms(pingMode, 1.55f, 1.70f), pShut = segRms(pingMode, 1.85f, 1.98f);
        const bool awake = std::find(act.begin(), act.end(), 0) == act.end();
        std::printf("  Ping: RMS at 1.55-1.70 s (LFO high) %.4f, at 1.85-1.98 s (LFO low) %.5f, awake while held %d\n",
                    pOpen, pShut, awake ? 1 : 0);
        CHECK(pOpen > 0.05f && pOpen > 10.0f * pShut, "Level CV did not open and close the LPG in Ping mode");
        CHECK(awake, "Ping voice with Level routed slept while the key was held");
    }

    // T20 the shipped default Env 2 -> Timbre route is audible -----------------------------
    std::printf("[T20] default Env 2 -> Timbre (+30%%) route changes the init sound\n");
    {
        const double d = relDiff(renderFresh({}, false, 0.5f, -1, nullptr), renderFresh({}, true, 0.5f, -1, nullptr), 0, all);
        std::printf("  default vs muted route: %.3f RMS difference\n", d);
        CHECK(d > 0.02, "default Env 2 -> Timbre route has no effect");
    }

    // T21 envelope types (measured through the amp: Env 1 drives LEVEL in LPG Gate mode) ------
    std::printf("[T21] envelope types: ADSR, AD, AR, AD Loop, Wavetable (with sustain point)\n");
    {
        auto seg = [&](const std::vector<float>& x, float a, float b) {
            return rms(x, static_cast<size_t>(a * kSampleRate), static_cast<size_t>(b * kSampleRate));
        };
        // LPG Decay 0: the vactrol follows LEVEL closely, so RMS tracks the envelope.
        std::map<std::string, float> base = { { "LPG Decay", 0.0f }, { "Env 1 Attack", 0.01f },
                                              { "Env 1 Decay", 0.3f }, { "Env 1 Release", 0.05f } };
        auto with = [&](std::map<std::string, float> extra) { auto m = base; for (auto& [k, v] : extra) m[k] = v; return m; };

        const auto adsr = renderFresh(with({ { "Env 1 Type", 0 }, { "Env 1 Sustain", 0.8f } }), true, 1.5f, -1, nullptr);
        std::vector<int> actAd;
        const auto ad = renderFresh(with({ { "Env 1 Type", 1 }, { "Env 1 Sustain", 0.8f } }), true, 1.5f, -1, &actAd);
        const float adsrHeld = seg(adsr, 1.0f, 1.4f), adHeld = seg(ad, 1.0f, 1.4f), adPeak = seg(ad, 0.01f, 0.06f);
        const bool adSlept = std::find(actAd.begin(), actAd.end(), 0) != actAd.end();
        std::printf("  ADSR held %.4f | AD: start %.4f, held %.5f, slept while held %d\n", adsrHeld, adPeak, adHeld, adSlept ? 1 : 0);
        CHECK(adsrHeld > 0.1f, "ADSR did not sustain");
        CHECK(adHeld < 0.02f * adPeak && adSlept, "AD did not finish and sleep while the key was held");

        const auto arLow = renderFresh(with({ { "Env 1 Type", 2 }, { "Env 1 Sustain", 0.2f } }), true, 1.5f, -1, nullptr);
        const auto adsrLow = renderFresh(with({ { "Env 1 Type", 0 }, { "Env 1 Sustain", 0.2f } }), true, 1.5f, -1, nullptr);
        const auto adsrFull = renderFresh(with({ { "Env 1 Type", 0 }, { "Env 1 Sustain", 1.0f } }), true, 1.5f, -1, nullptr);
        std::printf("  AR (Sustain 0.2) held %.4f vs ADSR Sustain 1.0 %.4f and ADSR Sustain 0.2 %.4f\n",
                    seg(arLow, 1.0f, 1.4f), seg(adsrFull, 1.0f, 1.4f), seg(adsrLow, 1.0f, 1.4f));
        CHECK(std::fabs(seg(arLow, 1.0f, 1.4f) / seg(adsrFull, 1.0f, 1.4f) - 1.0f) < 0.05f, "AR did not hold full level");
        // Also right after the attack (where a decay stage would dip toward Sustain first).
        CHECK(seg(arLow, 0.15f, 0.35f) > 0.95f * seg(arLow, 1.0f, 1.4f), "AR dipped after the attack (%.4f vs %.4f)",
              seg(arLow, 0.15f, 0.35f), seg(arLow, 1.0f, 1.4f));
        CHECK(seg(adsrLow, 1.0f, 1.4f) < 0.6f * seg(arLow, 1.0f, 1.4f), "AR and ADSR Sustain 0.2 look the same");

        const auto loop = renderFresh(with({ { "Env 1 Type", 3 }, { "Env 1 Attack", 0.05f }, { "Env 1 Decay", 0.15f } }),
                                      true, 1.5f, -1, nullptr);
        std::vector<float> w;
        for (size_t a = 0; a + 441 <= loop.size(); a += 441) w.push_back(rms(loop, a, a + 441));
        const float mx = *std::max_element(w.begin(), w.end());
        int peaks = 0;
        bool low = true;
        for (float x : w)
        {
            if (low && x > 0.6f * mx) { ++peaks; low = false; }
            else if (!low && x < 0.2f * mx) low = true;
        }
        std::printf("  AD Loop: %d peaks in 1.5 s held\n", peaks);
        CHECK(peaks >= 4, "AD Loop did not repeat while held (%d peaks)", peaks);

        // Env 2 is the wavetable envelope. F 049 into Pitch: +12 st, 0, +12 st; after the shape
        // ends it holds the final point, which for this periodic shape is back at 1 (+12 st).
        auto pitchAt = [&](const std::vector<float>& x, float a, float b) {
            return estimatePitch(x.data() + static_cast<int>(a * kSampleRate), static_cast<int>((b - a) * kSampleRate), kSampleRate);
        };
        auto cents = [](float f, float target) { return f > 0 ? std::fabs(1200.f * std::log2(f / target)) : 9999.f; };
        const auto wtShape = renderFresh({ { "Env 2 WT Wave", 48 }, { "Env 2 WT Duration", 1.0f },
                                           { "Env 2 Dest A", 1 }, { "Env 2 Amount A", 0.5f } },
                                         false, 1.6f, -1, nullptr);
        const float s1 = pitchAt(wtShape, 0.06f, 0.21f), s2 = pitchAt(wtShape, 0.31f, 0.46f),
                    s3 = pitchAt(wtShape, 0.56f, 0.71f), s4 = pitchAt(wtShape, 1.2f, 1.5f);
        std::printf("  Env 2 WT F 049 -> Pitch: %.1f %.1f %.1f Hz, after the end %.1f Hz (expect 440 220 440, 440)\n", s1, s2, s3, s4);
        CHECK(cents(s1, 440.f) < 5 && cents(s2, 220.f) < 5 && cents(s3, 440.f) < 5, "Env 2 WT did not follow F 049");
        CHECK(cents(s4, 440.f) < 5, "Env 2 WT did not hold its final value after the shape finished");

        // F 080 rises almost linearly to 95% of the way, then drops to 0. WT Sustain 40% holds while
        // held; after release (1.8 s) it continues from 0.4, measured while still rising.
        const auto sus = renderFresh({ { "Env 2 WT Wave", 79 }, { "Env 2 WT Duration", 1.0f }, { "Env 2 WT Sustain", 40 },
                                       { "Env 2 Dest A", 1 }, { "Env 2 Amount A", 0.5f }, { "Env 1 Release", 2.0f } },
                                     false, 2.6f, -1, nullptr, 1.8f);
        const float h1 = pitchAt(sus, 0.6f, 0.9f), h2 = pitchAt(sus, 1.4f, 1.75f), after = pitchAt(sus, 2.05f, 2.2f);
        std::printf("  Env 2 WT sustain 40%%: held %.1f Hz then %.1f Hz, after release %.1f Hz\n", h1, h2, after);
        CHECK(h1 > 240.f && std::fabs(1200.f * std::log2(h2 / h1)) < 3, "WT sustain point did not hold");
        CHECK(after > 1.15f * h2, "WT envelope did not continue past the sustain point after release");
    }

    // T5 randomizer stays in range ---------------------------------------------------
    std::printf("[T5] randomizer stays inside each parameter's range\n");
    if (api->randomize_patch)
    {
        for (uint32_t seed = 1; seed <= 200; ++seed)
        {
            g_patchValues.clear();
            api->randomize_patch(&dummyPatch, seed);
            for (auto& [k, v] : g_patchValues)
            {
                const auto& info = g_paramInfo[k];
                CHECK(v >= info.min - 1e-4f && v <= info.max + 1e-4f, "seed %u: %s=%g outside [%g,%g]",
                      seed, info.name.c_str(), v, info.min, info.max);
            }
        }
    }
    else
    {
        CHECK(false, "randomize_patch not exported");
    }

    // T6 relative CPU cost (host machine, not the Tracker) -------------------------
    std::printf("[T6] render cost per 128-sample block on this Mac (relative only)\n");
    for (int m = 0; m < 24; ++m)
    {
        rig.resetToDefaults();
        rig.set("Model", static_cast<float>(m));
        rig.midi(PSYN_MIDI_NOTE_ON, 57);
        float bl[kBlock], br[kBlock];
        for (int b = 0; b < 50; ++b) api->voice_render_audio(rig.voice, &rig.ctx, bl, br, nullptr, 0);
        const int n = 2000;
        auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < n; ++b) api->voice_render_audio(rig.voice, &rig.ctx, bl, br, nullptr, 0);
        auto t1 = std::chrono::steady_clock::now();
        rig.midi(PSYN_MIDI_NOTE_OFF, 57);
        const double us = std::chrono::duration<double, std::micro>(t1 - t0).count() / n;
        std::printf("  %2d %-15s %6.2f us/block  (%.2f%% of the 2.9 ms block budget)\n",
                    m, modelNames[m].c_str(), us, 100.0 * us / (1e6 * kBlock / kSampleRate));
    }

    api->destroy_voice(rig.voice);
    std::printf(g_failures == 0 ? "\nALL CHECKS PASSED\n" : "\n%d CHECK(S) FAILED\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
