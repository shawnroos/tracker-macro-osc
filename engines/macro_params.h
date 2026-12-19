// TRASH parameter contract: one table row per parameter (ID, name, range, default, format,
// editor section). Everything else is derived from it: the firmware metadata, the editor
// pages, the voice's default values and the clamping of what it reads back.
//
// Saved patches use positional IDs. Regenerate the bank if the table changes.
// Firmware adds its own Voice Sleep switch after the last parameter.

#pragma once

#include "psyn/psyn_cpp_bridge.h" // must precede SynthVoiceSDK.h (fmt shim)
#include "PolySynth/sdk/SynthVoiceSDK.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <string_view>

#include "plaits/dsp/dsp.h"
#include "stmlib/dsp/units.h"
#include "../third_party/polyend/wt_envelopes.h"

// Named, not anonymous: enumutil::EnumMax reflects enums from compiler-generated function
// names, and clang's "(anonymous namespace)::" spelling defeats it (EnumMax = -127).
namespace polysynth::macroosc
{

enum class Id : int
{
    // Oscillator
    kModel = 0,
    kHarmonics,
    kTimbre,
    kMorph,
    kTune,
    kFine,
    // Voice
    kOutput,
    kVolume,
    // Low-pass gate
    kAmpMode,
    kTail,
    kBrightness,
    // Hit: Plaits' internal decay envelope
    kHitPitch,
    kHitTimbre,
    kHitMorph,

    kEnv1Wave, kEnv1Frame, kEnv1Loop, kEnv1Rate,
    kEnv1Attack, kEnv1Decay, kEnv1Sustain, kEnv1Release,
    kEnv1Duration, kEnv1Hold, kEnv1WarpX, kEnv1WarpY,

    kEnv2Wave, kEnv2Frame, kEnv2Loop, kEnv2Rate,
    kEnv2Attack, kEnv2Decay, kEnv2Sustain, kEnv2Release,
    kEnv2Duration, kEnv2Hold, kEnv2WarpX, kEnv2WarpY,

    kLfo1Wave, kLfo1Frame, kLfo1Rate, kLfo1WarpX,
    kLfo1WarpY, kLfo1Polarity, kLfo1Retrig,

    kLfo2Wave, kLfo2Frame, kLfo2Rate, kLfo2WarpX,
    kLfo2WarpY, kLfo2Polarity, kLfo2Retrig,

    kMatrix, // four consecutive depths per destination, in ModDest order
    kHitTime = kMatrix + 28,
};

inline constexpr int kModSources = 4;
// LFO 2's parameters mirror LFO 1's, one block later.
constexpr Id forLfo(int lfo, Id lfo1Param)
{
    constexpr int kStride = static_cast<int>(Id::kLfo2Wave) - static_cast<int>(Id::kLfo1Wave);
    return static_cast<Id>(static_cast<int>(lfo1Param) + lfo * kStride);
}
static_assert(forLfo(1, Id::kLfo1Retrig) == Id::kLfo2Retrig);

// The two envelopes use identical blocks of consecutive parameters.
constexpr int kEnvStride = static_cast<int>(Id::kEnv2Wave) - static_cast<int>(Id::kEnv1Wave);
constexpr Id forEnv(bool second, Id first)
{
    return static_cast<Id>(static_cast<int>(first) + (second ? kEnvStride : 0));
}
static_assert(forEnv(true, Id::kEnv1WarpY) == Id::kEnv2WarpY);

// Destinations: every input the hardware module takes as CV.
enum class ModDest : int
{
    kPitch,     // V/OCT and FM: +/-24 semitones at full amount
    kHarmonics, // HARMONICS CV
    kTimbre,    // TIMBRE CV
    kMorph,     // MORPH CV
    kModel,     // MODEL CV, latched at each strike like the module
    kLevel,     // LEVEL CV (opens the low-pass gate)
    kTrigger,   // TRIGGER input: a rising edge strikes the voice
    kCount,
};

inline constexpr int kMatrixSize = static_cast<int>(ModDest::kCount) * kModSources;
inline constexpr int kNumParams = static_cast<int>(Id::kHitTime) + 1;
constexpr int depthIndex(int dest, int source)
{
    return static_cast<int>(Id::kMatrix) + dest * kModSources + source;
}
static_assert(static_cast<int>(Id::kMatrix) + kMatrixSize == static_cast<int>(Id::kHitTime) && kNumParams < 128);

enum class AmpMode : int
{
    kGate = 0, // Env 1 -> Plaits LEVEL (sustained; the LPG follows the envelope)
    kPing,     // Plaits' own LPG strike (percussive; note length ignored)
};

enum class OutputMode : int
{
    kMain = 0,
    kAux,
    kMix,
    kSplit, // Main left, Aux right
};

// Model menu: the 16 classic models first, then the 8 newer ones.
inline constexpr std::array<const char*, 24> kModelNames = {
    "Virtual Analog", "Waveshaper",    "2-Op FM",        "Formant",    "Additive",
    "Wavetable",      "Chords",        "Speech",         "Swarm",      "Filtered Noise",
    "Particle",       "Inharm String", "Modal",          "Bass Drum",  "Snare Drum",
    "Hi-Hat",         "VA + Filter",   "Phase Dist",     "6-Op FM 1",  "6-Op FM 2",
    "6-Op FM 3",      "Wave Terrain",  "String Machine", "Chiptune",
};
inline constexpr int kSpeech = 7, kChiptune = 23; // menu indices, not Plaits engine IDs
// Plaits registers the 8 newer engines first.
constexpr int plaitsEngineForModel(int menuIndex) { return (menuIndex + 8) % 24; }

inline constexpr std::array<const char*, 4> kOutputNames = { "Main", "Aux", "Mix", "Main/Aux" };
inline constexpr std::array<const char*, 2> kAmpModeNames = { "Follow Env 1", "Pluck" };
inline constexpr std::array<const char*, 2> kPolarityNames = { "Uni", "Bi" };
inline constexpr std::array<const char*, 2> kRetrigNames = { "Free", "Note" };

// Avoid the stock firmware's numbered "Envelope" / "LFO" keyword matches:
// these two lists each contain both sources. Other custom labels use the stock gear.
enum class Section : uint8_t
{
    kModel, kHarm, kTimbre, kMorph, kPitch, kAmp, kEnvs, kLfos, kVoice, kCount,
};
struct SectionTitle
{
    const char* name;
    const char* shortName;
};
inline constexpr std::array<SectionTitle, static_cast<int>(Section::kCount)> kSectionTitles = { {
    { "Model", "Model" }, { "Harmonics", "Harm" }, { "Timbre", "Timbre" }, { "Morph", "Morph" },
    { "Pitch", "Pitch" }, { "Amplifier", "Amp" }, { "ENVs", "ENVs" }, { "Low frequency", "LFOs" },
    { "Voice", "Voice" },
} };

enum class Fmt : uint8_t
{
    kPercent,
    kSeconds,
    kSemitones,
    kCents,
    kLabels,       // one of `labels`
    kFrame,        // 1..16 in the selected bank
    kSigned,       // -7..+7
    kSustainPoint, // Off, 1%-99%
    kHitTime,
};
constexpr bool isStepped(Fmt f) { return f >= Fmt::kLabels; }

inline constexpr uint8_t kNoCC = 0xFF;

struct ParamSpec
{
    const char* name;
    Section section;
    float def, min, max;
    Fmt fmt;
    std::span<const char* const> labels{};
    bool exponential = false;     // edit curve (times)
    bool newPage = false;         // starts a new knob page on 3x3-layout devices
    bool macroMultiplies = false; // macros scale this param instead of adding to it
    uint8_t midiCC = kNoCC;

    constexpr ParamSpec cc(sdk::MidiCCs c, int offset = 0) const
    {
        ParamSpec p = *this;
        p.midiCC = static_cast<uint8_t>(static_cast<int>(c) + offset);
        return p;
    }
    constexpr ParamSpec page() const
    {
        ParamSpec p = *this;
        p.newPage = true;
        return p;
    }
    constexpr ParamSpec multiplies() const
    {
        ParamSpec p = *this;
        p.macroMultiplies = true;
        return p;
    }
};

constexpr ParamSpec percent(const char* name, Section s, float def, float min = 0.0f, float max = 1.0f)
{
    return { name, s, def, min, max, Fmt::kPercent };
}
constexpr ParamSpec seconds(const char* name, Section s, float def, float min, float max)
{
    return { .name = name, .section = s, .def = def, .min = min, .max = max, .fmt = Fmt::kSeconds, .exponential = true };
}
constexpr ParamSpec choice(const char* name, Section s, std::span<const char* const> labels, int def = 0)
{
    return { name, s, static_cast<float>(def), 0.0f, static_cast<float>(labels.size() - 1), Fmt::kLabels, labels };
}
constexpr ParamSpec warp(const char* name, Section s) { return { name, s, 0.0f, -7.0f, 7.0f, Fmt::kSigned }; }

// Negative codes are generated shapes. Non-negative codes index the existing WT bank.
enum class Wave : int { kSine = -6, kTriangle, kSawUp, kSawDown, kSquare, kRandom };
inline constexpr std::array<const char*, 25> kEnvWaves = {
    "ADSR", "AD", "AR", "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Sample & Hold",
    "WT Decay", "WT Hump & Bell", "WT Bounce", "WT Pulses", "WT Skew Triangle", "WT Damped", "WT Chirp", "WT Steps",
    "User 001-016", "User 017-032", "User 033-048", "User 049-064",
    "User 065-080", "User 081-096", "User 097-112", "User 113-128",
};
enum class EnvType : int { kAdsr, kAd, kAr, kWave };
constexpr int kStageShapes = static_cast<int>(EnvType::kWave);
constexpr int kClassicWaves = -static_cast<int>(Wave::kSine);
inline constexpr auto kLfoWaves = std::span(kEnvWaves).subspan(kStageShapes);
constexpr int waveCode(int index, int frame)
{
    const int family = index - kClassicWaves;
    return family < 0 ? family : family * 16 + frame;
}

// Shared by the editor and the DSP. A stage never uses the saved wave clock;
// a one-shot always uses seconds, even if it used to be a synced loop.
struct EnvelopeMode
{
    int shape;
    bool loop;
    int rate; // zero = free; synced choices have a one-position offset from LFOs

    EnvType type() const { return static_cast<EnvType>(std::min(shape, kStageShapes)); }
    bool wave() const { return shape >= kStageShapes; }
    bool synced() const { return wave() && loop && rate > 0; }
    bool uses(Id field, bool ampFade) const
    {
        switch (field)
        {
            case Id::kEnv1Frame: return shape >= kStageShapes + kClassicWaves;
            case Id::kEnv1Rate: return wave() && loop;
            case Id::kEnv1Attack: return !wave();
            case Id::kEnv1Decay: return type() == EnvType::kAdsr || type() == EnvType::kAd;
            case Id::kEnv1Sustain: return type() == EnvType::kAdsr;
            case Id::kEnv1Release: return ampFade || (!wave() && (type() != EnvType::kAd || loop));
            case Id::kEnv1Duration: return wave() && !synced();
            case Id::kEnv1Hold: return wave() && !loop;
            case Id::kEnv1WarpX:
            case Id::kEnv1WarpY: return wave();
            default: return true;
        }
    }
};

template<class Select>
EnvelopeMode envelopeMode(bool second, Select select)
{
    return { select(forEnv(second, Id::kEnv1Wave)), select(forEnv(second, Id::kEnv1Loop)) != 0,
             select(forEnv(second, Id::kEnv1Rate)) };
}
inline constexpr std::array<const char*, 2> kLoopNames = { "Off", "On" };
inline constexpr auto kSyncLabels = [] {
    std::array<const char*, tracker_wt::kRateCount + 5> a{ "Free", "512 steps", "384 steps", "256 steps", "192 steps" };
    std::copy_n(tracker_wt::kRateLabels, tracker_wt::kRateCount, a.begin() + 5);
    return a;
}();
inline constexpr auto kSpeeds = std::span(kSyncLabels).subspan(1);
constexpr ParamSpec frame(const char* name, Section s, int def = 0)
{
    return { name, s, static_cast<float>(def), 0, 15, Fmt::kFrame };
}

namespace table
{
using S = Section;
using CC = sdk::MidiCCs;

inline constexpr std::array<ParamSpec, kNumParams> kRows = { {
    choice("Model", S::kModel, kModelNames).cc(CC::kOscParam0),
    percent("Harmonics", S::kHarm, 0.5f).cc(CC::kOscParam0, 1),
    percent("Timbre", S::kTimbre, 0.5f).cc(CC::kOscParam0, 2),
    percent("Morph", S::kMorph, 0.5f).cc(CC::kOscParam0, 3),
    ParamSpec{ "Tune", S::kPitch, 0.0f, -24.0f, 24.0f, Fmt::kSemitones }.cc(CC::kOscParam0, 9),
    ParamSpec{ "Fine", S::kPitch, 0.0f, -100.0f, 100.0f, Fmt::kCents }.cc(CC::kOscParam0, 10),

    choice("Output", S::kVoice, kOutputNames),
    percent("Volume", S::kVoice, 1.0f, 0.0f, 2.0f).multiplies(),

    choice("Mode", S::kAmp, kAmpModeNames),
    percent("Tail", S::kAmp, 0.5f).cc(CC::kOscParam0, 7),
    percent("Brightness", S::kAmp, 0.5f).cc(CC::kOscParam0, 8),

    percent("Hit > Pitch", S::kPitch, 0.0f, -1.0f, 1.0f).cc(CC::kOscParam0, 4),
    percent("Hit > Timbre", S::kTimbre, 0.0f, -1.0f, 1.0f).cc(CC::kOscParam0, 5),
    percent("Hit > Morph", S::kMorph, 0.0f, -1.0f, 1.0f).cc(CC::kOscParam0, 6),

    choice("Env 1 Wave", S::kEnvs, kEnvWaves),
    frame("Env 1 Frame", S::kEnvs),
    choice("Env 1 Loop", S::kEnvs, kLoopNames),
    choice("Env 1 Rate", S::kEnvs, kSyncLabels),
    seconds("Env 1 Attack", S::kEnvs, 0.005f, 0.0f, 5.0f).cc(CC::kAmpEnvAttack),
    seconds("Env 1 Decay", S::kEnvs, 0.3f, 0.01f, 5.0f).cc(CC::kAmpEnvDecay),
    percent("Env 1 Sustain", S::kEnvs, 0.8f).cc(CC::kAmpEnvSustain),
    seconds("Env 1 Release", S::kEnvs, 0.3f, 0.01f, 5.0f).cc(CC::kAmpEnvRelease),
    seconds("Env 1 Duration", S::kEnvs, 1.0f, 0.01f, 20.0f),
    ParamSpec{ "Env 1 Hold", S::kEnvs, 0.0f, 0.0f, 99.0f, Fmt::kSustainPoint },
    warp("Env 1 Warp X", S::kEnvs),
    warp("Env 1 Warp Y", S::kEnvs),

    choice("Env 2 Wave", S::kEnvs, kEnvWaves, 9).page(),
    frame("Env 2 Frame", S::kEnvs),
    choice("Env 2 Loop", S::kEnvs, kLoopNames),
    choice("Env 2 Rate", S::kEnvs, kSyncLabels),
    seconds("Env 2 Attack", S::kEnvs, 0.005f, 0.0f, 5.0f),
    seconds("Env 2 Decay", S::kEnvs, 0.3f, 0.01f, 5.0f),
    percent("Env 2 Sustain", S::kEnvs, 0.8f),
    seconds("Env 2 Release", S::kEnvs, 0.3f, 0.01f, 5.0f),
    seconds("Env 2 Duration", S::kEnvs, 1.0f, 0.01f, 20.0f),
    ParamSpec{ "Env 2 Hold", S::kEnvs, 0.0f, 0.0f, 99.0f, Fmt::kSustainPoint },
    warp("Env 2 Warp X", S::kEnvs),
    warp("Env 2 Warp Y", S::kEnvs),

    choice("LFO 1 Wave", S::kLfos, kLfoWaves, 7),
    frame("LFO 1 Frame", S::kLfos, 1),
    choice("LFO 1 Rate", S::kLfos, kSpeeds, 10),
    warp("LFO 1 Warp X", S::kLfos),
    warp("LFO 1 Warp Y", S::kLfos),
    choice("LFO 1 Polarity", S::kLfos, kPolarityNames, 1),
    choice("LFO 1 Retrig", S::kLfos, kRetrigNames),

    choice("LFO 2 Wave", S::kLfos, kLfoWaves, 7).page(),
    frame("LFO 2 Frame", S::kLfos, 1),
    choice("LFO 2 Rate", S::kLfos, kSpeeds, 14),
    warp("LFO 2 Warp X", S::kLfos),
    warp("LFO 2 Warp Y", S::kLfos),
    choice("LFO 2 Polarity", S::kLfos, kPolarityNames, 1),
    choice("LFO 2 Retrig", S::kLfos, kRetrigNames),

#define DEPTHS(dest, pageId, env2) \
    percent("Env 1 > " dest, S::pageId, 0.0f, -1.0f, 1.0f), \
    percent("Env 2 > " dest, S::pageId, env2, -1.0f, 1.0f), \
    percent("LFO 1 > " dest, S::pageId, 0.0f, -1.0f, 1.0f), \
    percent("LFO 2 > " dest, S::pageId, 0.0f, -1.0f, 1.0f)
    DEPTHS("Pitch", kPitch, 0.0f),
    DEPTHS("Harmonics", kHarm, 0.0f),
    DEPTHS("Timbre", kTimbre, 0.3f),
    DEPTHS("Morph", kMorph, 0.0f),
    DEPTHS("Model", kModel, 0.0f),
    DEPTHS("Level", kAmp, 0.0f),
    DEPTHS("Trigger", kAmp, 0.0f),
#undef DEPTHS
    ParamSpec{ "Hit Time", S::kEnvs, 0, 0, 101, Fmt::kHitTime }.page(),
} };
} // namespace table
inline constexpr const std::array<ParamSpec, kNumParams>& kParams = table::kRows;

constexpr const ParamSpec& spec(Id id) { return kParams[static_cast<int>(id)]; }
static_assert(std::string_view(spec(Id::kVolume).name) == "Volume" && std::string_view(spec(Id::kEnv1Wave).name) == "Env 1 Wave" &&
                std::string_view(spec(Id::kLfo2Retrig).name) == "LFO 2 Retrig",
              "kParams rows must be in Id order");

// ---- What the firmware is told ------------------------------------------------------------

// Position zero follows the Amp Tail. The other 101 steps span Plaits' decay range.
constexpr float hitSetting(int position) { return static_cast<float>(position - 1) / 100.0f; }

// Time to 10% of the initial modulation, not the length of the audible note.
// The pitch bend squares this contour. Chiptune's step envelope ticks per sample.
inline std::string decayTime(float dt, float coefficient)
{
    const float ms = 1000.0f * dt * std::log(0.1f) / std::log1p(-coefficient);
    if (ms < 20) return fmt::format("{:.1f} ms", ms);
    if (ms < 1500) return fmt::format("{:.0f} ms", ms);
    if (ms > 99900) return ">99 s";
    return fmt::format("{:.1f} s", ms * 0.001f);
}

inline std::string hitTimeLabel(int position)
{
    if (position == 0) return "Follow Tail";
    const float dt = static_cast<float>(plaits::kBlockSize) / plaits::kSampleRate;
    return decayTime(dt, 400.0f * dt * stmlib::SemitonesToRatio(-96.0f * hitSetting(position)));
}

inline std::string chipLength(float amount)
{
    if (amount == 0) return "Sustain";
    const float depth = std::fabs(amount);
    const float dt = 1.0f / plaits::kSampleRate;
    const auto length = decayTime(dt, 2.0f * dt * stmlib::SemitonesToRatio(60.0f * depth) * depth);
    return "Len " + length + (amount > 0 ? " +Bass" : " Lead");
}

// CE asks for each row separately, including hypothetical values for enum menus.
// Use saved selections, not the currently sounding voice or a moving macro.
class EditorValues
{
  public:
    explicit EditorValues(const Patch& patch) : patch(patch) {}

    std::string display(Id id, float v) const
    {
        v = std::clamp(v, spec(id).min, spec(id).max);
        if (id >= Id::kHitPitch && id <= Id::kHitMorph) return hitAmount(id, v);
        const auto text = format(id, v);
        switch (id)
        {
            case Id::kAmpMode:
                if (std::lround(v) == 1 && routed(ModDest::kLevel)) return "Pluck via Level";
                break;
            case Id::kTail:
            case Id::kBrightness:
                if (!bypassesGate()) break;
                if (id == Id::kTail && selected(Id::kHitTime) == 0 && usesHit()) return "Hit only " + text;
                return inactive(text);
            case Id::kHitTime: return usesHit() ? text : inactive(text);
            case Id::kLfo1Frame: return selected(Id::kLfo1Wave) < kClassicWaves ? inactive(text) : text;
            case Id::kLfo2Frame: return selected(Id::kLfo2Wave) < kClassicWaves ? inactive(text) : text;
            default:
                if (id >= Id::kEnv1Wave && id <= Id::kEnv2WarpY && !usesEnvelopeField(id))
                    return inactive(text);
        }
        return text;
    }

  private:
    const Patch& patch;
    static std::string inactive(const std::string& text) { return "(" + text + ")"; }
    float read(Id id) const { return patch.getParamValue(static_cast<int>(id)).value_or(spec(id).def); }
    int selected(Id id) const { return static_cast<int>(std::lround(read(id))); }

    bool routed(ModDest dest) const
    {
        for (int src = 0; src < kModSources; ++src)
            if (read(static_cast<Id>(depthIndex(static_cast<int>(dest), src))) != 0) return true;
        return false;
    }

    bool bypassesGate() const
    {
        // Inharm String through Hi-Hat, the DX banks and clocked Chiptune.
        // Speech switches at runtime between gated phonemes and self-enveloped words.
        const int model = selected(Id::kModel);
        const bool native = (model >= 11 && model <= 15) || (model >= 18 && model <= 20) || model == kChiptune;
        return native && !routed(ModDest::kModel);
    }

    // Speech attenuates the sweep to zero at group 2. The LPC controls start
    // strictly above it. With CV on either selector a strike can leave this region.
    float speechGroup() const { return read(Id::kHarmonics) * 6; }
    bool fixedSpeech() const { return !routed(ModDest::kHarmonics) && !routed(ModDest::kModel); }

    bool usesHit() const
    {
        const int model = selected(Id::kModel);
        const bool timbre = read(Id::kHitTimbre) != 0;
        const bool pitchOrMorph = read(Id::kHitPitch) != 0 || read(Id::kHitMorph) != 0;
        if (model == kChiptune && !routed(ModDest::kModel)) return pitchOrMorph;
        // Speech fades out the pitch/morph sweeps, but not the timbre sweep.
        if (model == kSpeech && speechGroup() >= 2 && fixedSpeech()) return timbre;
        return timbre || pitchOrMorph;
    }

    std::string hitAmount(Id id, float v) const
    {
        const int model = selected(Id::kModel);
        if (model == kChiptune && id == Id::kHitTimbre) return chipLength(v);
        const auto amount = fmt::format("{:+.0f}%", v * 100.0f);
        if (model == kSpeech && id != Id::kHitTimbre && speechGroup() >= 2)
        {
            if (speechGroup() == 2) return fixedSpeech() ? inactive(amount) : amount;
            if (id == Id::kHitPitch) return "Inflection " + amount;
            if (id == Id::kHitMorph) return "Speed " + amount;
        }
        return v == 0 ? "Off" : amount;
    }

    bool usesEnvelopeField(Id id) const
    {
        const bool second = id >= Id::kEnv2Wave;
        const auto field = static_cast<Id>(static_cast<int>(id) - (second ? kEnvStride : 0));
        const auto mode = envelopeMode(second, [this](Id param) { return selected(param); });
        return mode.uses(field, !second && selected(Id::kAmpMode) == static_cast<int>(AmpMode::kGate));
    }

    std::string format(Id id, float v) const
    {
        const auto& s = spec(id);
        switch (s.fmt)
        {
            case Fmt::kPercent: return sdk::createPercentFormatter()(patch, v);
            case Fmt::kSeconds: return sdk::createTimeFormatter()(patch, v);
            case Fmt::kSemitones: return sdk::createSemitoneFormatter()(patch, v);
            case Fmt::kCents: return sdk::createCentsFormatter()(patch, v);
            case Fmt::kLabels:
            {
                const int i = std::clamp(static_cast<int>(std::lround(v)), 0, static_cast<int>(s.labels.size()) - 1);
                return s.labels[i];
            }
            case Fmt::kFrame: return fmt::format("{} / 16", static_cast<int>(std::lround(v)) + 1);
            case Fmt::kSigned:
            {
                const int i = static_cast<int>(std::lround(v));
                return i > 0 ? fmt::format("+{:d}", i) : fmt::format("{:d}", i);
            }
            case Fmt::kSustainPoint:
            {
                const int pct = static_cast<int>(std::lround(v));
                return pct <= 0 ? std::string("Off") : fmt::format("{}%", pct);
            }
            case Fmt::kHitTime: return hitTimeLabel(static_cast<int>(std::lround(v)));
        }
        return {};
    }
};

inline Patch::Metadata::Param toMetadata(Id id)
{
    const auto& s = spec(id);
    using Param = Patch::Metadata::Param;
    Param p;
    p.displayName = s.name;
    p.defaultValue = s.def;
    p.minValue = static_cast<Patch::paramvalue_short_t>(s.min);
    p.maxValue = static_cast<Patch::paramvalue_short_t>(s.max);
    p.editCurve = s.exponential ? Param::Curve::kExponential : Param::Curve::kLinear;
    p.macroOperation = s.macroMultiplies ? Param::MacroOperation::kMult : Param::MacroOperation::kAdd;
    p.isEnum = isStepped(s.fmt);
    if (s.midiCC != kNoCC)
    {
        p.midiCC = s.midiCC;
    }
    p.valueFormatter = [id](const Patch& patch, float v) { return EditorValues(patch).display(id, v); };
    return p;
}

inline void buildLayouts(Patch::Metadata& metadata)
{
    using Layout = Patch::Metadata::EditorLayout;
    Layout flat, paged;
    for (int s = 0; s < static_cast<int>(Section::kCount); ++s)
    {
        Layout::EditorSection flatSection{ .name = kSectionTitles[s].name, .shortName = kSectionTitles[s].shortName };
        Layout::EditorSection pagedSection = flatSection;
        for (int id = 0; id < kNumParams; ++id)
        {
            if (kParams[id].section != static_cast<Section>(s))
            {
                continue;
            }
            const Layout::EditorElement element{ .type = Layout::EditorElement::Type::kParam, .id = id };
            flatSection.elements.push_back(element);
            if (pagedSection.subsections.empty() || kParams[id].newPage || pagedSection.subsections.back().elements.size() == 9)
            {
                pagedSection.subsections.emplace_back();
            }
            pagedSection.subsections.back().elements.push_back(element);
        }
        flat.sections.push_back(std::move(flatSection));
        paged.sections.push_back(std::move(pagedSection));
    }
    metadata.layoutFlat = flat;
    metadata.layout23 = std::move(flat);
    metadata.layout33 = std::move(paged);
}

} // namespace polysynth::macroosc
