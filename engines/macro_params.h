// Macro Osc parameter contract: one table row per parameter (ID, name, range, default, format,
// editor section). Everything else is derived from it: the firmware metadata, the editor
// pages, the voice's default values and the clamping of what it reads back.
//
// APPEND-ONLY. Saved patches store parameters by position, and the firmware appends its own
// Voice Sleep switch after the last one. This layout was set on 18 Dec 2026, before any
// release. From the first release on: never reorder, remove or insert; add new rows at the
// end (a row's `section` still places it on the right page).

#pragma once

#include "psyn/psyn_cpp_bridge.h" // must precede SynthVoiceSDK.h (fmt shim)
#include "PolySynth/sdk/SynthVoiceSDK.h"

#include <array>
#include <cmath>
#include <span>
#include <string>
#include <string_view>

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
    kLpgDecay,
    kLpgColour,
    // Modulation: Plaits' internal decay envelope, then two routes (dest, amount) per source
    kPlaitsEnvPitch,
    kPlaitsEnvTimbre,
    kPlaitsEnvMorph,
    kEnv1DestA,
    kEnv1AmountA,
    kEnv1DestB,
    kEnv1AmountB,
    kEnv2DestA,
    kEnv2AmountA,
    kEnv2DestB,
    kEnv2AmountB,
    kLfo1DestA,
    kLfo1AmountA,
    kLfo1DestB,
    kLfo1AmountB,
    kLfo2DestA,
    kLfo2AmountA,
    kLfo2DestB,
    kLfo2AmountB,
    // Env 1: the regular envelope
    kEnv1Type,
    kEnv1Attack,
    kEnv1Decay,
    kEnv1Sustain,
    kEnv1Release,
    // Env 2: the wavetable envelope
    kEnv2Wave,
    kEnv2Duration,
    kEnv2WarpX,
    kEnv2WarpY,
    kEnv2Sustain,
    // Wavetable LFOs
    kLfo1Wave,
    kLfo1Rate,
    kLfo1WarpX,
    kLfo1WarpY,
    kLfo1Polarity,
    kLfo1Retrig,
    kLfo2Wave,
    kLfo2Rate,
    kLfo2WarpX,
    kLfo2WarpY,
    kLfo2Polarity,
    kLfo2Retrig,
};
inline constexpr int kNumParams = static_cast<int>(Id::kLfo2Retrig) + 1;

// Modulation sources and routes. Routes are consecutive (dest, amount) pairs from kEnv1DestA.
inline constexpr int kModSources = 4; // Env 1, Env 2, LFO 1, LFO 2
inline constexpr int kRoutesPerSource = 2;
inline constexpr int kNumRoutes = kModSources * kRoutesPerSource;
constexpr Id routeDest(int route) { return static_cast<Id>(static_cast<int>(Id::kEnv1DestA) + 2 * route); }
constexpr Id routeAmount(int route) { return static_cast<Id>(static_cast<int>(Id::kEnv1AmountA) + 2 * route); }
static_assert(routeAmount(kNumRoutes - 1) == Id::kLfo2AmountB);
// LFO 2's parameters mirror LFO 1's, one block later.
constexpr Id forLfo(int lfo, Id lfo1Param)
{
    constexpr int kStride = static_cast<int>(Id::kLfo2Wave) - static_cast<int>(Id::kLfo1Wave);
    return static_cast<Id>(static_cast<int>(lfo1Param) + lfo * kStride);
}
static_assert(forLfo(1, Id::kLfo1Retrig) == Id::kLfo2Retrig);

// Destinations: every input the hardware module takes as CV.
enum class ModDest : int
{
    kOff = 0,
    kPitch,     // V/OCT and FM: +/-24 semitones at full amount
    kHarmonics, // HARMONICS CV
    kTimbre,    // TIMBRE CV
    kMorph,     // MORPH CV
    kModel,     // MODEL CV, latched at each strike like the module
    kLevel,     // LEVEL CV (opens the low-pass gate)
    kTrigger,   // TRIGGER input: a rising edge strikes the voice
    kCount,
};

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
// Plaits registers the 8 newer engines first.
constexpr int plaitsEngineForModel(int menuIndex) { return (menuIndex + 8) % 24; }

inline constexpr std::array<const char*, 4> kOutputNames = { "Main", "Aux", "Mix", "Main/Aux" };
inline constexpr std::array<const char*, 2> kAmpModeNames = { "LPG Gate", "LPG Ping" };
inline constexpr std::array<const char*, static_cast<int>(ModDest::kCount)> kDestNames = {
    "Off", "Pitch", "Harmonics", "Timbre", "Morph", "Model", "Level", "Trigger",
};
inline constexpr std::array<const char*, 4> kEnvTypeNames = { "ADSR", "AD", "AR", "AD Loop" };
inline constexpr std::array<const char*, 2> kPolarityNames = { "Uni", "Bi" };
inline constexpr std::array<const char*, 2> kRetrigNames = { "Free", "Note" };

// Editor sections, in tile order (4 per row on the Tracker, followed by macro tiles M1-M7).
// The firmware picks each tile's icon and label from keywords in `name`: "Oscillator",
// "Voice" (exact; the loader appends its Voice Sleep switch there), "Filter", "Modulation",
// "Envelope" (numbered), "LFO" (numbered). Firmware with the WT icon patch (firmware/) matches
// "WT Envelope" and "WT LFO" first and labels those tiles WT ENV and WTLFO 1/2.
enum class Section : uint8_t
{
    kOsc = 0,
    kVoice,
    kLpg,
    kMod,
    kEnv1,
    kEnv2,
    kLfo1,
    kLfo2,
    kCount,
};
struct SectionTitle
{
    const char* name;
    const char* shortName;
};
inline constexpr std::array<SectionTitle, static_cast<int>(Section::kCount)> kSectionTitles = { {
    { "Oscillator", "Osc" },
    { "Voice", "Voice" },
    { "LPG Filter", "LPG" },
    { "Modulation", "Mod" },
    { "Envelope 1", "Env 1" },
    { "WT Envelope", "WT ENV" },
    { "WT LFO 1", "WTLFO 1" },
    { "WT LFO 2", "WTLFO 2" },
} };

enum class Fmt : uint8_t
{
    kPercent,
    kSeconds,
    kSemitones,
    kCents,
    kLabels,       // one of `labels`
    kWave,         // F 001-F 128, U 001-U 128
    kSigned,       // -7..+7
    kSustainPoint, // Off, 1%-99%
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
constexpr ParamSpec wave(const char* name, Section s, int def)
{
    return { name, s, static_cast<float>(def), 0.0f, static_cast<float>(tracker_wt::kCount - 1), Fmt::kWave };
}
constexpr ParamSpec warp(const char* name, Section s) { return { name, s, 0.0f, -7.0f, 7.0f, Fmt::kSigned }; }

namespace table
{
using S = Section;
using CC = sdk::MidiCCs;

inline constexpr std::array<ParamSpec, kNumParams> kRows = { {
    choice("Model", S::kOsc, kModelNames).cc(CC::kOscParam0),
    percent("Harmonics", S::kOsc, 0.5f).cc(CC::kOscParam0, 1),
    percent("Timbre", S::kOsc, 0.5f).cc(CC::kOscParam0, 2),
    percent("Morph", S::kOsc, 0.5f).cc(CC::kOscParam0, 3),
    ParamSpec{ "Tune", S::kOsc, 0.0f, -24.0f, 24.0f, Fmt::kSemitones }.cc(CC::kOscParam0, 9),
    ParamSpec{ "Fine", S::kOsc, 0.0f, -100.0f, 100.0f, Fmt::kCents }.cc(CC::kOscParam0, 10),

    choice("Output", S::kVoice, kOutputNames),
    percent("Volume", S::kVoice, 1.0f, 0.0f, 2.0f).multiplies(),

    choice("Amp Mode", S::kLpg, kAmpModeNames),
    percent("LPG Decay", S::kLpg, 0.5f).cc(CC::kOscParam0, 7),
    percent("LPG Colour", S::kLpg, 0.5f).cc(CC::kOscParam0, 8),

    percent("Plaits Env > Pitch", S::kMod, 0.0f, -1.0f, 1.0f).cc(CC::kOscParam0, 4),
    percent("Plaits Env > Timbre", S::kMod, 0.0f, -1.0f, 1.0f).cc(CC::kOscParam0, 5),
    percent("Plaits Env > Morph", S::kMod, 0.0f, -1.0f, 1.0f).cc(CC::kOscParam0, 6),
    choice("Env 1 Dest A", S::kMod, kDestNames).page(),
    percent("Env 1 Amount A", S::kMod, 0.0f, -1.0f, 1.0f),
    choice("Env 1 Dest B", S::kMod, kDestNames),
    percent("Env 1 Amount B", S::kMod, 0.0f, -1.0f, 1.0f),
    choice("Env 2 Dest A", S::kMod, kDestNames, static_cast<int>(ModDest::kTimbre)).page(), // Env 2 -> Timbre by default:
    percent("Env 2 Amount A", S::kMod, 0.3f, -1.0f, 1.0f),       // Timbre is the "filter" of most models
    choice("Env 2 Dest B", S::kMod, kDestNames),
    percent("Env 2 Amount B", S::kMod, 0.0f, -1.0f, 1.0f),
    choice("LFO 1 Dest A", S::kMod, kDestNames).page(),
    percent("LFO 1 Amount A", S::kMod, 0.0f, -1.0f, 1.0f),
    choice("LFO 1 Dest B", S::kMod, kDestNames),
    percent("LFO 1 Amount B", S::kMod, 0.0f, -1.0f, 1.0f),
    choice("LFO 2 Dest A", S::kMod, kDestNames).page(),
    percent("LFO 2 Amount A", S::kMod, 0.0f, -1.0f, 1.0f),
    choice("LFO 2 Dest B", S::kMod, kDestNames),
    percent("LFO 2 Amount B", S::kMod, 0.0f, -1.0f, 1.0f),

    choice("Env 1 Type", S::kEnv1, kEnvTypeNames),
    seconds("Env 1 Attack", S::kEnv1, 0.005f, 0.0f, 5.0f).cc(CC::kAmpEnvAttack),
    seconds("Env 1 Decay", S::kEnv1, 0.3f, 0.01f, 5.0f).cc(CC::kAmpEnvDecay),
    percent("Env 1 Sustain", S::kEnv1, 0.8f).cc(CC::kAmpEnvSustain),
    seconds("Env 1 Release", S::kEnv1, 0.3f, 0.01f, 5.0f).cc(CC::kAmpEnvRelease),

    wave("Env 2 WT Wave", S::kEnv2, 0), // F 001: an instant rise and a smooth decay
    seconds("Env 2 WT Duration", S::kEnv2, 1.0f, 0.01f, 20.0f),
    warp("Env 2 WT Warp X", S::kEnv2),
    warp("Env 2 WT Warp Y", S::kEnv2),
    ParamSpec{ "Env 2 WT Sustain", S::kEnv2, 0.0f, 0.0f, 99.0f, Fmt::kSustainPoint },

    wave("LFO 1 Wave", S::kLfo1, 17), // F 018: a smooth half-sine bump
    choice("LFO 1 Rate", S::kLfo1, tracker_wt::kRateLabels, 6), // 16 steps
    warp("LFO 1 Warp X", S::kLfo1),
    warp("LFO 1 Warp Y", S::kLfo1),
    choice("LFO 1 Polarity", S::kLfo1, kPolarityNames, 1),
    choice("LFO 1 Retrig", S::kLfo1, kRetrigNames),

    wave("LFO 2 Wave", S::kLfo2, 17),
    choice("LFO 2 Rate", S::kLfo2, tracker_wt::kRateLabels, 10), // 4 steps
    warp("LFO 2 Warp X", S::kLfo2),
    warp("LFO 2 Warp Y", S::kLfo2),
    choice("LFO 2 Polarity", S::kLfo2, kPolarityNames, 1),
    choice("LFO 2 Retrig", S::kLfo2, kRetrigNames),
} };
} // namespace table
inline constexpr const std::array<ParamSpec, kNumParams>& kParams = table::kRows;

constexpr const ParamSpec& spec(Id id) { return kParams[static_cast<int>(id)]; }
static_assert(std::string_view(spec(Id::kVolume).name) == "Volume" && std::string_view(spec(Id::kEnv1Type).name) == "Env 1 Type" &&
                std::string_view(spec(Id::kLfo2Retrig).name) == "LFO 2 Retrig",
              "kParams rows must be in Id order");

// ---- What the firmware is told ------------------------------------------------------------

inline decltype(Patch::Metadata::Param::valueFormatter) formatterFor(const ParamSpec& s)
{
    switch (s.fmt)
    {
        case Fmt::kPercent:
            return sdk::createPercentFormatter();
        case Fmt::kSeconds:
            return sdk::createTimeFormatter();
        case Fmt::kSemitones:
            return sdk::createSemitoneFormatter();
        case Fmt::kCents:
            return sdk::createCentsFormatter();
        case Fmt::kLabels:
            return [labels = s.labels](const Patch&, Patch::paramvalue_t v) {
                const int i = std::clamp(static_cast<int>(std::lround(v)), 0, static_cast<int>(labels.size()) - 1);
                return std::string(labels[i]);
            };
        case Fmt::kWave:
            return [](const Patch&, Patch::paramvalue_t v) {
                // "F 018" / "U 001", as the Tracker names them. Padded by hand: the SDK's fmt
                // shim ignores width specifiers ("{:03d}" prints "18").
                const int i = std::clamp(static_cast<int>(std::lround(v)), 0, tracker_wt::kCount - 1);
                const int number = i % tracker_wt::kFactoryCount + 1;
                std::string text = i < tracker_wt::kFactoryCount ? "F 000" : "U 000";
                text[2] = static_cast<char>('0' + number / 100);
                text[3] = static_cast<char>('0' + number / 10 % 10);
                text[4] = static_cast<char>('0' + number % 10);
                return text;
            };
        case Fmt::kSigned:
            return [](const Patch&, Patch::paramvalue_t v) {
                const int i = static_cast<int>(std::lround(v));
                return i > 0 ? fmt::format("+{:d}", i) : fmt::format("{:d}", i);
            };
        case Fmt::kSustainPoint:
            return [](const Patch&, Patch::paramvalue_t v) {
                const int pct = static_cast<int>(std::lround(v));
                return pct <= 0 ? std::string("Off") : fmt::format("{}%", pct);
            };
    }
    return {};
}

inline Patch::Metadata::Param toMetadata(const ParamSpec& s)
{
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
    p.valueFormatter = formatterFor(s);
    return p;
}

// Editor pages from the table: one section per Section, its parameters in ID order. The
// Tracker uses the flat layout; 3x3-knob devices get a new page wherever a row says so.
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
            if (pagedSection.subsections.empty() || kParams[id].newPage)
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
