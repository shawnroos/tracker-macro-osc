// A fake Tracker host for running the TRASH plugin natively, through the same C ABI
// (PsynPluginApi) the firmware uses, plus what the tests and tools share: a voice Session,
// note phrases, WAV output and a few measurements.

#pragma once

#include "psyn/psyn_plugin.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>

extern "C" const PsynPluginApi* psyn_plugin_entry(const PsynHostApi* host);

namespace harness
{

inline constexpr int kSampleRate = 44100;
inline constexpr int kBlock = 128; // the Tracker's audio block

// ---- Checks ---------------------------------------------------------------------------------

inline int g_failures = 0;

#define CHECK(cond, ...)                                                                   \
    do                                                                                     \
    {                                                                                      \
        if (!(cond))                                                                       \
        {                                                                                  \
            ++harness::g_failures;                                                         \
            std::printf("  FAIL: ");                                                       \
            std::printf(__VA_ARGS__);                                                      \
            std::printf("\n");                                                             \
        }                                                                                  \
    } while (0)

// ---- What the plugin told the host ----------------------------------------------------------

struct ParamInfo
{
    std::string name;
    float def = 0, min = 0, max = 0;
    bool isEnum = false;
};

struct Plugin
{
    const PsynPluginApi* api = nullptr;
    std::map<int, ParamInfo> params;
    std::vector<std::string> flatSections; // names, in tile order
    std::vector<int> flatSectionSizes;     // params per section
    std::vector<std::vector<int>> flatIds;

    // Preset scripts and DSP tests use stable authoring keys. The LCD label
    // alone is ambiguous (three different pages have a row named Hit).
    static constexpr const char* patchKeys[] = {
        "Model", "Harmonics", "Timbre", "Morph",
        "Tune", "Fine", "Output", "Volume",
        "Mode", "Tail", "Brightness", "Hit > Pitch",
        "Hit > Timbre", "Hit > Morph", "Env 1 Wave", "Env 1 Frame",
        "Env 1 Loop", "Env 1 Rate", "Env 1 Attack", "Env 1 Decay",
        "Env 1 Sustain", "Env 1 Release", "Env 1 Duration", "Env 1 Hold",
        "Env 1 Warp X", "Env 1 Warp Y", "Env 2 Wave", "Env 2 Frame",
        "Env 2 Loop", "Env 2 Rate", "Env 2 Attack", "Env 2 Decay",
        "Env 2 Sustain", "Env 2 Release", "Env 2 Duration", "Env 2 Hold",
        "Env 2 Warp X", "Env 2 Warp Y", "LFO 1 Wave", "LFO 1 Frame",
        "LFO 1 Rate", "LFO 1 Warp X", "LFO 1 Warp Y", "LFO 1 Polarity",
        "LFO 1 Retrig", "LFO 2 Wave", "LFO 2 Frame", "LFO 2 Rate",
        "LFO 2 Warp X", "LFO 2 Warp Y", "LFO 2 Polarity", "LFO 2 Retrig",
        "Env 1 > Pitch", "Env 2 > Pitch", "LFO 1 > Pitch", "LFO 2 > Pitch",
        "Env 1 > Harmonics", "Env 2 > Harmonics", "LFO 1 > Harmonics", "LFO 2 > Harmonics",
        "Env 1 > Timbre", "Env 2 > Timbre", "LFO 1 > Timbre", "LFO 2 > Timbre",
        "Env 1 > Morph", "Env 2 > Morph", "LFO 1 > Morph", "LFO 2 > Morph",
        "Env 1 > Model", "Env 2 > Model", "LFO 1 > Model", "LFO 2 > Model",
        "Env 1 > Level", "Env 2 > Level", "LFO 1 > Level", "LFO 2 > Level",
        "Env 1 > Trigger", "Env 2 > Trigger", "LFO 1 > Trigger", "LFO 2 > Trigger",
        "Hit Time",
    };
    int id(const std::string& name) const
    {
        for (const auto& [k, param] : params)
        {
            if (name == patchKeys[k]) return k;
        }
        return -1;
    }
    // The value as the Tracker would display it.
    std::string format(const std::string& name, float value) const;
};

namespace detail
{
inline Plugin g_plugin;
inline std::map<int, float> g_patchValues; // the host's "patch": what randomize_patch writes to
inline int g_patchHandle = 0;              // an opaque host patch pointer
inline char kSdRoot[] = "/tmp/macro-host-sd.XXXXXX"; // one per test process

inline void* slotAlloc(size_t size, size_t align)
{
    void* p = nullptr;
    return posix_memalign(&p, std::max<size_t>(align, sizeof(void*)), size) == 0 ? p : nullptr;
}
inline void slotFree(void* p) { free(p); }
inline bool getParam(const void*, int id, float* out)
{
    const auto it = g_patchValues.find(id);
    if (it == g_patchValues.end()) return false;
    *out = it->second;
    return true;
}
inline void setParam(void*, int id, bool has, float v, int)
{
    if (has) g_patchValues[id] = v;
}
inline void metaSetParam(void*, int id, const PsynParamDesc* d)
{
    CHECK(id >= 0 && size_t(id) < std::size(Plugin::patchKeys), "missing patch key: %d", id);
    g_plugin.params[id] = { d->display_name ? d->display_name : "?", d->default_value, d->min_value, d->max_value,
                            d->is_enum != 0 };
}
inline void metaAddFlatSection(void*, const char* name, const char*, const PsynLayoutElement* elements, int count)
{
    auto& ids = g_plugin.flatIds.emplace_back();
    for (int i = 0; i < count; ++i) ids.push_back(elements[i].id);
    g_plugin.flatSections.push_back(name ? name : "");
    g_plugin.flatSectionSizes.push_back(count);
}
// A minimal 16-bit mono PCM reader standing in for the firmware's load_wav_file.
inline bool loadWavFile(const char* path, int16_t** out, uint32_t* frames, uint8_t* channels, uint32_t* rate)
{
    FILE* f = std::fopen((std::string(kSdRoot) + path).c_str(), "rb");
    if (!f) return false;
    unsigned char hdr[44];
    uint16_t ch = 0, bits = 0;
    uint32_t sr = 0, dataBytes = 0;
    const bool ok = std::fread(hdr, 1, 44, f) == 44 && std::memcmp(hdr, "RIFF", 4) == 0;
    if (ok)
    {
        std::memcpy(&ch, hdr + 22, 2);
        std::memcpy(&sr, hdr + 24, 4);
        std::memcpy(&bits, hdr + 34, 2);
        std::memcpy(&dataBytes, hdr + 40, 4);
    }
    if (!ok || bits != 16 || ch != 1)
    {
        std::fclose(f);
        return false;
    }
    auto* pcm = static_cast<int16_t*>(std::malloc(dataBytes));
    *frames = static_cast<uint32_t>(std::fread(pcm, 2, dataBytes / 2, f));
    std::fclose(f);
    *out = pcm;
    *channels = 1;
    *rate = sr;
    return true;
}
} // namespace detail

inline std::string Plugin::format(const std::string& name, float value) const
{
    char buf[64] = "";
    api->format_param(&detail::g_patchHandle, id(name), value, buf, sizeof buf);
    return buf;
}

// Loads the plugin and collects its metadata. `prepareSdCard(root)` may put files on the fake SD
// card. It runs after plugin entry (from then on the SDK routes operator new through the host
// allocator; allocating before entry crashes) and before create_metadata (when the plugin
// scans the card).
inline const Plugin& loadPlugin(void (*prepareSdCard)(const std::string& root) = nullptr)
{
    static PsynHostApi host{};
    host.api_version = PSYN_API_VERSION;
    host.sample_rate = kSampleRate;
    host.block_size = kBlock;
    host.slot_alloc = detail::slotAlloc;
    host.slot_free = detail::slotFree;
    host.patch_get_param_value = detail::getParam;
    host.patch_get_param_final_value = detail::getParam;
    host.patch_set_param_value = detail::setParam;
    host.patch_get_sample = [](const void*, int, PsynSampleData*) { return false; };
    host.meta_set_info = [](void*, int, bool, bool, int) {};
    host.meta_set_param_count = [](void*, int) {};
    host.meta_set_param = detail::metaSetParam;
    host.meta_add_sample_slot = [](void*, const PsynSampleSlotDesc*) {};
    host.meta_add_flat_section = detail::metaAddFlatSection;
    host.meta_add_33_section = [](void*, const char*, const char*, const PsynLayoutElement*, int) { return 0; };
    host.meta_add_33_subsection = [](void*, int, const char*, const PsynLayoutElement*, int) {};
    host.meta_set_default_macro = [](void*, int, const PsynMacroDesc*) {};
    host.read_file = [](const char*, void*, uint32_t) -> int32_t { return -1; };
    host.write_file = [](const char*, const void*, uint32_t) -> int32_t { return -1; };
    host.load_wav_file = detail::loadWavFile;
    host.free_wav_file = [](int16_t* p) { std::free(p); };

    Plugin& plugin = detail::g_plugin;
    plugin.api = psyn_plugin_entry(&host);
    if (!plugin.api)
    {
        std::printf("FAIL: plugin entry returned null\n");
        std::exit(1);
    }
    if (!mkdtemp(detail::kSdRoot)) std::abort();
    if (prepareSdCard)
    {
        prepareSdCard(detail::kSdRoot);
    }
    plugin.api->create_metadata(&detail::g_patchHandle, &detail::g_patchHandle);
    std::system((std::string("rm -rf '") + detail::kSdRoot + "'").c_str());
    return plugin;
}

// The parameter values randomize_patch(seed) writes to the host's patch.
inline std::map<int, float> randomize(const Plugin& plugin, uint32_t seed)
{
    detail::g_patchValues.clear();
    plugin.api->randomize_patch(&detail::g_patchHandle, seed);
    return detail::g_patchValues;
}

// ---- Measurements ---------------------------------------------------------------------------

inline float rms(const std::vector<float>& x, size_t from, size_t to)
{
    double sum = 0;
    for (size_t i = from; i < to && i < x.size(); ++i) sum += double(x[i]) * x[i];
    return static_cast<float>(std::sqrt(sum / std::max<size_t>(1, to - from)));
}

// RMS of (a - b) relative to b, over [from, to). Zero means sample-identical.
inline double relDiff(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{
    double d = 0, r = 0;
    for (size_t i = from; i < to && i < a.size() && i < b.size(); ++i)
    {
        d += double(a[i] - b[i]) * (a[i] - b[i]);
        r += double(b[i]) * b[i];
    }
    return r > 0 ? std::sqrt(d / r) : (d > 0 ? 1e9 : 0.0);
}

// Fundamental by normalised autocorrelation (40 Hz - 2 kHz); 0 when there is none.
inline float estimatePitch(const float* x, int len, float sr)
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
        for (int i = 0; i < n; ++i)
        {
            acc += double(x[i]) * x[i + lag];
            e1 += double(x[i + lag]) * x[i + lag];
        }
        r[lag] = (e0 > 0 && e1 > 0) ? acc / std::sqrt(e0 * e1) : 0;
        if (lag <= maxLag) best = std::max(best, r[lag]);
    }
    // The first strong peak wins, to avoid octave errors.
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

inline float centsOff(float hz, float targetHz) { return hz > 0 ? 1200.f * std::log2(hz / targetHz) : 9999.f; }

// Counts rises of the 10 ms RMS from under 20% to over 60% of its maximum.
inline int countStrikes(const std::vector<float>& x, size_t from, size_t to)
{
    std::vector<float> w;
    for (size_t a = from; a + 441 <= to && a + 441 <= x.size(); a += 441) w.push_back(rms(x, a, a + 441));
    if (w.empty()) return 0;
    const float mx = *std::max_element(w.begin(), w.end());
    int strikes = 0;
    bool low = true;
    for (float v : w)
    {
        if (low && v > 0.6f * mx)
        {
            ++strikes;
            low = false;
        }
        else if (!low && v < 0.2f * mx)
        {
            low = true;
        }
    }
    return strikes;
}

inline bool writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const uint32_t n = static_cast<uint32_t>(l.size());
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f);
    u32(36 + n * 4);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32(kSampleRate); u32(kSampleRate * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f);
    u32(n * 4);
    for (uint32_t i = 0; i < n; ++i)
    {
        const int16_t a = static_cast<int16_t>(std::lround(std::clamp(l[i], -1.f, 1.f) * 32767.f));
        const int16_t b = static_cast<int16_t>(std::lround(std::clamp(r[i], -1.f, 1.f) * 32767.f));
        std::fwrite(&a, 2, 1, f);
        std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
    return true;
}

// ---- A voice ----------------------------------------------------------------------------------

using Overrides = std::map<std::string, float>;

// One plugin voice with every parameter set, and everything it has rendered so far.
// Times are in seconds from the start of the session unless a method says otherwise.
class Session
{
  public:
    enum class Defaults
    {
        kDry,     // the shipped defaults with the Env 2 -> Timbre route muted (the oscillator alone)
        kShipped, // exactly the shipped defaults
    };

    explicit Session(const Plugin& plugin, const Overrides& overrides = {}, Defaults defaults = Defaults::kDry)
      : plugin(&plugin)
      , voice(plugin.api->create_voice(0))
    {
        plugin.api->voice_set_patch(voice, &detail::g_patchHandle);
        std::map<int, float> values;
        for (const auto& [id, info] : plugin.params) values[id] = info.def;
        if (defaults == Defaults::kDry) values[plugin.id("Env 2 > Timbre")] = 0.0f;
        for (const auto& [name, v] : overrides)
        {
            CHECK(plugin.id(name) >= 0, "no param named %s", name.c_str());
            values[plugin.id(name)] = v;
        }
        for (const auto& [id, v] : values) setById(id, v);
    }
    Session(Session&& o) noexcept
      : L(std::move(o.L)), R(std::move(o.R)), activity(std::move(o.activity)), plugin(o.plugin), voice(std::exchange(o.voice, nullptr))
    {
    }
    Session(const Session&) = delete;
    ~Session()
    {
        if (voice) plugin->api->destroy_voice(voice);
    }

    void set(const std::string& name, float v)
    {
        CHECK(plugin->id(name) >= 0, "no param named %s", name.c_str());
        setById(plugin->id(name), v);
    }
    void setById(int id, float v) { plugin->api->voice_on_param_change(voice, id, true, v); }
    void noteOn(int note = 57, int velocity = 100) { midi(PSYN_MIDI_NOTE_ON, note, velocity); }
    void noteOff(int note = 57) { midi(PSYN_MIDI_NOTE_OFF, note, 0); }
    void reset() { plugin->api->voice_reset(voice); }
    bool active() const { return plugin->api->voice_is_active(voice); }

    void render(float seconds) { renderBlocks(static_cast<int>(seconds * kSampleRate / kBlock)); }
    void renderBlocks(int blocks)
    {
        float l[kBlock], r[kBlock];
        for (int b = 0; b < blocks; ++b)
        {
            plugin->api->voice_render_audio(voice, &ctx, l, r, nullptr, 0);
            L.insert(L.end(), l, l + kBlock);
            R.insert(R.end(), r, r + kBlock);
            activity.push_back(active() ? 1 : 0);
        }
    }

    float seconds() const { return static_cast<float>(L.size()) / kSampleRate; }
    float rms(float from, float to) const { return harness::rms(L, at(from), at(to)); }
    float pitch(float from, float to) const
    {
        return estimatePitch(L.data() + static_cast<int>(from * kSampleRate), static_cast<int>((to - from) * kSampleRate), kSampleRate);
    }
    float peak(float from = 0.0f) const
    {
        float p = 0;
        for (size_t i = at(from); i < L.size(); ++i) p = std::max(p, std::fabs(L[i]));
        return p;
    }
    bool finite() const
    {
        return std::all_of(L.begin(), L.end(), [](float s) { return std::isfinite(s); });
    }
    // Seconds from `from` until the voice first reported itself inactive; -1 if it never did.
    float sleptAfter(float from = 0.0f) const
    {
        const size_t first = at(from) / kBlock;
        for (size_t b = first; b < activity.size(); ++b)
        {
            if (!activity[b]) return static_cast<float>((b - first) * kBlock) / kSampleRate;
        }
        return -1.0f;
    }
    bool stayedAwake(float from = 0.0f) const { return sleptAfter(from) < 0.0f; }

    std::vector<float> L, R;
    std::vector<int> activity; // per rendered block: was the voice active afterwards

  private:
    static size_t at(float seconds) { return static_cast<size_t>(seconds * kSampleRate); }
    void midi(uint8_t type, int note, int velocity)
    {
        PsynMidiEvent ev{};
        ev.type = type;
        ev.data1 = static_cast<uint8_t>(note);
        ev.data2 = static_cast<uint8_t>(velocity);
        plugin->api->voice_on_midi_event(voice, &ctx, &ev);
    }

    const Plugin* plugin;
    void* voice;
    PsynVoiceContext ctx{ .tempo = 120.f, .pitchbend_range_semitones = 2.f };
};

// A note going on or off at a time (applied at the start of the block that time falls in).
struct NoteEvent
{
    float at = 0.0f;
    bool on = true;
    int note = 57; // A3, 220 Hz
};

// A fresh voice playing `events` for `seconds`. Fresh voices start from identical state, so two
// renders can be compared sample by sample.
inline Session play(const Plugin& plugin, const Overrides& overrides, float seconds,
                    const std::vector<NoteEvent>& events = { NoteEvent{} },
                    Session::Defaults defaults = Session::Defaults::kDry)
{
    Session s(plugin, overrides, defaults);
    const int blocks = static_cast<int>(seconds * kSampleRate / kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        for (const auto& e : events)
        {
            if (static_cast<int>(e.at * kSampleRate / kBlock) == b)
            {
                e.on ? s.noteOn(e.note) : s.noteOff(e.note);
            }
        }
        s.renderBlocks(1);
    }
    return s;
}

} // namespace harness
