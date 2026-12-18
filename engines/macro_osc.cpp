// MACRO - "Macro Osc" synth engine for Polyend Tracker Community Edition (.psyn).
//
// A port of the Plaits macro-oscillator DSP by Emilie Gillet (MIT License; see
// third_party/mi/NOTICE.md). Each Tracker voice owns one complete Plaits voice
// with all 24 models and its own 16 KB engine RAM.
//
// Glue design:
//  * Plaits renders fixed 12-sample blocks, because its envelope and decay rates
//    are computed per kBlockSize. The Tracker asks for 128-sample blocks, so
//    renderVoiceAudio() pulls from a 12-frame FIFO and refills it one Plaits block
//    at a time. Added latency is at most 11 samples (0.25 ms).
//  * Notes drive Plaits' TRIGGER input, so the internal decay envelope modulates
//    FM, Timbre and Morph by their mod amounts, as on the module with a trigger
//    patched.
//  * Amp Mode "LPG Gate" drives Plaits' LEVEL input with an ADSR. The low-pass gate
//    then follows the envelope, so notes sustain. With LEVEL patched, Plaits' LPG falls
//    like a vactrol with a tail set by LPG Decay (over 1.5 s at 50%), so a release-only
//    fade after Plaits keeps the Release time true and lets released voices sleep. "LPG Ping" leaves LEVEL unpatched
//    to get the module's classic plucked strike, shaped by LPG Decay and Colour.
//  * The DSP runs at exactly 44.1 kHz (PLAITS_SAMPLE_RATE). See PATCHES.md.

#include "psyn/psyn_cpp_bridge.h"
#include "PolySynth/sdk/SynthVoiceSDK.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "plaits/dsp/voice.h"

#if !defined(PLAITS_SAMPLE_RATE_IS_EXACT)
#error "Build with PLAITS_SAMPLE_RATE_IS_EXACT: the Tracker clock is exact, unlike the module's"
#endif
static_assert(PLAITS_SAMPLE_RATE == 44100.0f, "Tracker CE renders at 44.1 kHz");

namespace polysynth
{

// Named, not anonymous: enumutil::EnumMax reflects enums from compiler-generated
// function names, and clang's "(anonymous namespace)::" spelling defeats it (EnumMax = -127).
namespace macroosc
{

enum class MacroParamId : int
{
    kModel = 0,
    kHarmonics,
    kTimbre,
    kMorph,
    kFmAmount,
    kTimbreModAmount,
    kMorphModAmount,
    kAmpMode,
    kLpgDecay,
    kLpgColour,
    kAttack,
    kDecay,
    kSustain,
    kRelease,
    kTune,
    kFine,
    kOutputMode,
    kVolume,
};

// Menu order: the 16 classic models first, then the 8 newer ones.
// Plaits' engine index for menu entry i is (i + 8) % 24.
static constexpr int kNumModels = 24;
static constexpr std::array<const char*, kNumModels> kModelNames = {
    "Virtual Analog", "Waveshaper",   "2-Op FM",      "Formant",       "Additive",
    "Wavetable",      "Chords",       "Speech",       "Swarm",         "Filtered Noise",
    "Particle",       "Inharm String", "Modal",       "Bass Drum",     "Snare Drum",
    "Hi-Hat",         "VA + Filter",  "Phase Dist",   "6-Op FM 1",     "6-Op FM 2",
    "6-Op FM 3",      "Wave Terrain", "String Machine", "Chiptune",
};

inline int plaitsEngineForMenuIndex(int menuIndex)
{
    return (std::clamp(menuIndex, 0, kNumModels - 1) + 8) % kNumModels;
}

enum class AmpMode : int
{
    kGate = 0, // ADSR -> Plaits LEVEL (sustained, LPG tracks envelope)
    kPing = 1, // Plaits LPG strike (percussive, ignores note length)
};
static constexpr std::array<const char*, 2> kAmpModeNames = { "LPG Gate", "LPG Ping" };

enum class OutputMode : int
{
    kMain = 0,
    kAux,
    kMix,
    kSplit, // Main left, Aux right
};
static constexpr std::array<const char*, 4> kOutputModeNames = { "Main", "Aux", "Mix", "Main/Aux" };

constexpr float kInt16ToFloat = 1.0f / 32768.0f;
// plaits::kSampleRate is `static const`, not constexpr.
const float kPlaitsBlockSeconds = static_cast<float>(plaits::kBlockSize) / plaits::kSampleRate;
// Ping mode sleeps when the LPG has closed to -80 dB. Self-enveloped models
// (drums, strings, modal, word-bank speech) bypass the LPG. For those, require
// 250 ms of output below -80 dBFS, so gaps between particles or words do not cut them off.
constexpr float kLpgClosedGain = 1e-4f;
const int kSilentBlocksSelfEnveloped = static_cast<int>(0.25f / kPlaitsBlockSeconds);
constexpr float kSilenceThreshold = 3.0f; // int16 LSBs, about -80 dBFS
// Plaits delays TRIGGER by 5 blocks; do not judge the LPG before the strike lands.
constexpr int kTriggerSettleBlocks = 16;
// A re-trigger during the release fade ramps back to full over 5 ms instead of jumping.
const float kFadeInPerBlock = kPlaitsBlockSeconds / 0.005f;

static_assert(enumutil::EnumMax<MacroParamId>::value == 17,
              "EnumMax must see all 18 params (kModel..kVolume)");

} // namespace macroosc

using namespace macroosc;

class MacroOscVoice : public sdk::CustomSynthVoice<MacroOscVoice, MacroParamId>
{
  public:
    MacroOscVoice()
    {
        stmlib::BufferAllocator allocator(engineRam, sizeof(engineRam));
        plaitsVoice.Init(&allocator);
        plaitsPatch = {};
        plaitsMods = {};
        plaitsMods.trigger_patched = true;
    }

    bool isActive() override { return active; }

    // Called by the firmware's silencePart (init, patch load, instrument change).
    // Silence at once and forget held notes. The next Render resets the active
    // engine's internal state (Plaits' reload path), so old resonance does not reappear.
    void reset() final
    {
        gate = false;
        // triggerHigh is deliberately kept: Plaits' trigger delay line still holds
        // the old gate, so the next note-on must force a low block to re-arm it.
        forceTriggerLowBlocks = 0;
        active = false;
        envStage = EnvStage::kIdle;
        envLevel = 0.0f;
        releaseFade = 1.0f;
        silentBlocks = 0;
        noteAgeBlocks = 0;
        readPos = plaits::kBlockSize;
        mainFifo.fill(0.0f);
        auxFifo.fill(0.0f);
        lastGraphSamples.fill(0.0f);
        heldNotes.clear();
        lastNote = std::nullopt;
        plaitsVoice.ResetLPG();
        plaitsVoice.ReloadUserData();
    }

    void onNoteOn(const InstrumentVoiceContext& /*ctx*/,
                  note_t note,
                  float /*velocity*/,
                  bool isLegatoStep) final
    {
        currentNote = static_cast<float>(note);
        if (isLegatoStep && gate)
        {
            return; // Legato: change pitch only, no re-strike.
        }
        if (gate || triggerHigh)
        {
            forceTriggerLowBlocks = 1; // Re-arm Plaits' edge detector.
        }
        if (!active)
        {
            // Waking from sleep: the LPG was frozen wherever it was when the voice
            // stopped rendering. Close it so Attack starts from silence.
            plaitsVoice.ResetLPG();
            releaseFade = 1.0f;
            envLevel = 0.0f;
        }
        // Mid-release re-trigger: releaseFade ramps back up in renderPlaitsBlock().
        gate = true;
        envStage = EnvStage::kAttack;
        active = true;
        silentBlocks = 0;
        noteAgeBlocks = 0;
    }

    void onNoteOff(const InstrumentVoiceContext& /*ctx*/, note_t /*note*/) final
    {
        gate = false;
        if (envStage != EnvStage::kIdle)
        {
            envStage = EnvStage::kRelease;
        }
    }

    void renderVoiceAudio(const InstrumentVoiceContext& /*ctx*/,
                          AudioBufferStereoRef outputBuffer)
    {
        auto left = outputBuffer[0];
        auto right = outputBuffer[1];
        if (!active)
        {
            std::fill(left.begin(), left.end(), 0.0f);
            std::fill(right.begin(), right.end(), 0.0f);
            std::fill(lastGraphSamples.begin(), lastGraphSamples.end(), 0.0f);
            return;
        }

        const float gain = volume * kInt16ToFloat;
        for (size_t i = 0; i < left.size(); ++i)
        {
            if (readPos >= plaits::kBlockSize)
            {
                renderPlaitsBlock();
                readPos = 0;
            }
            const float mainOut = mainFifo[readPos] * gain;
            const float auxOut = auxFifo[readPos] * gain;
            ++readPos;

            float l = mainOut;
            float r = mainOut;
            switch (outputMode)
            {
                case OutputMode::kMain:
                    break;
                case OutputMode::kAux:
                    l = r = auxOut;
                    break;
                case OutputMode::kMix:
                    l = r = 0.5f * (mainOut + auxOut);
                    break;
                case OutputMode::kSplit:
                    r = auxOut;
                    break;
            }
            left[i] = l;
            right[i] = r;
            lastGraphSamples[i] = l;
        }
    }

    void renderVoiceAudio(const InstrumentVoiceContext& ctx,
                          [[maybe_unused]] std::optional<AudioBufferStereoRef> inputBuffer,
                          AudioBufferStereoRef outputBuffer,
                          std::span<AudioBufferRef> /*auxOutBuffer*/)
    {
        renderVoiceAudio(ctx, outputBuffer);
    }

    void renderGraph(std::span<float> points) override
    {
        for (size_t i = 0; i < points.size(); ++i)
        {
            const size_t srcIdx = (i * lastGraphSamples.size()) / std::max<size_t>(1, points.size());
            points[i] = std::clamp(lastGraphSamples[srcIdx], -1.0f, 1.0f);
        }
    }

    static void randomizePatch(Patch& patch, uint32_t seed)
    {
        psyn::Rng rng(seed);
        auto set = [&](MacroParamId id, float val)
        { patch.setParamValue(*id, val, Patch::ParamChangeSource::kPatchAssign); };

        // Keep Tune, Fine, Volume, Output and Amp Mode as the user set them.
        set(MacroParamId::kModel, static_cast<float>(rng.rangeInt(0, kNumModels - 1)));
        set(MacroParamId::kHarmonics, rng.range(0.0f, 1.0f));
        set(MacroParamId::kTimbre, rng.range(0.1f, 0.9f));
        set(MacroParamId::kMorph, rng.range(0.1f, 0.9f));
        set(MacroParamId::kFmAmount, rng.chance(0.25f) ? rng.range(-0.4f, 0.4f) : 0.0f);
        set(MacroParamId::kTimbreModAmount, rng.chance(0.5f) ? rng.range(-0.6f, 0.6f) : 0.0f);
        set(MacroParamId::kMorphModAmount, rng.chance(0.4f) ? rng.range(-0.6f, 0.6f) : 0.0f);
        set(MacroParamId::kLpgDecay, rng.range(0.2f, 0.85f));
        set(MacroParamId::kLpgColour, rng.range(0.0f, 1.0f));
        set(MacroParamId::kAttack, rng.chance(0.75f) ? rng.range(0.0f, 0.02f) : rng.expRange(0.02f, 0.8f));
        set(MacroParamId::kDecay, rng.expRange(0.08f, 1.5f));
        set(MacroParamId::kSustain, rng.range(0.3f, 1.0f));
        set(MacroParamId::kRelease, rng.expRange(0.05f, 1.2f));
    }

    static void createMetadata(const Patch& /*patch*/, Patch::Metadata& metadata)
    {
        using namespace polysynth::sdk;

        metadata.params.resize(enumutil::EnumMax<MacroParamId>::value + 1);
        metadata.params.shrink_to_fit();
        if (paramHandlers.empty())
        {
            paramHandlers.resize(enumutil::EnumMax<MacroParamId>::value + 1);
        }

        ParamHelper<MacroOscVoice> helper(metadata, paramHandlers);

        helper.addParam(
          *MacroParamId::kModel,
          {
            .displayName = "Model",
            .defaultValue = 0,
            .minValue = 0,
            .maxValue = static_cast<Patch::paramvalue_short_t>(kNumModels - 1),
            .isEnum = true,
            .midiCC = *MidiCCs::kOscParam0,
            .valueFormatter =
              [](const Patch& /*patch*/, Patch::paramvalue_t value)
            {
                const int idx =
                  std::clamp<int>(static_cast<int>(std::lround(value)), 0, kNumModels - 1);
                return std::string(kModelNames[idx]);
            },
          },
          [](auto& voice, Patch::optional_paramvalue_t val)
          {
              voice.plaitsEngine = plaitsEngineForMenuIndex(static_cast<int>(std::lround(*val)));
          });

        helper.addParam(*MacroParamId::kHarmonics,
                        {
                          .displayName = "Harmonics",
                          .defaultValue = 0.5f,
                          .minValue = 0,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 1,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.harmonics = *val; });

        helper.addParam(*MacroParamId::kTimbre,
                        {
                          .displayName = "Timbre",
                          .defaultValue = 0.5f,
                          .minValue = 0,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 2,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.timbre = *val; });

        helper.addParam(*MacroParamId::kMorph,
                        {
                          .displayName = "Morph",
                          .defaultValue = 0.5f,
                          .minValue = 0,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 3,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.morph = *val; });

        helper.addParam(*MacroParamId::kFmAmount,
                        {
                          .displayName = "Env > Pitch",
                          .defaultValue = 0.0f,
                          .minValue = -1,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 4,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.fmAmount = *val; });

        helper.addParam(*MacroParamId::kTimbreModAmount,
                        {
                          .displayName = "Env > Timbre",
                          .defaultValue = 0.0f,
                          .minValue = -1,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 5,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val)
                        { voice.timbreModAmount = *val; });

        helper.addParam(*MacroParamId::kMorphModAmount,
                        {
                          .displayName = "Env > Morph",
                          .defaultValue = 0.0f,
                          .minValue = -1,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 6,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val)
                        { voice.morphModAmount = *val; });

        helper.addParam(
          *MacroParamId::kAmpMode,
          {
            .displayName = "Amp Mode",
            .defaultValue = 0,
            .minValue = 0,
            .maxValue = 1,
            .isEnum = true,
            .valueFormatter =
              [](const Patch& /*patch*/, Patch::paramvalue_t value)
            { return std::string(kAmpModeNames[std::clamp<int>(std::lround(value), 0, 1)]); },
          },
          [](auto& voice, Patch::optional_paramvalue_t val)
          { voice.ampMode = static_cast<AmpMode>(std::clamp<int>(std::lround(*val), 0, 1)); });

        helper.addParam(*MacroParamId::kLpgDecay,
                        {
                          .displayName = "LPG Decay",
                          .defaultValue = 0.5f,
                          .minValue = 0,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 7,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.lpgDecay = *val; });

        helper.addParam(*MacroParamId::kLpgColour,
                        {
                          .displayName = "LPG Colour",
                          .defaultValue = 0.5f,
                          .minValue = 0,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 8,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.lpgColour = *val; });

        helper.addParam(*MacroParamId::kAttack,
                        {
                          .displayName = "Attack",
                          .defaultValue = 0.005f,
                          .minValue = 0.0f,
                          .maxValue = 5.0f,
                          .editCurve = Patch::Metadata::Param::Curve::kExponential,
                          .midiCC = *MidiCCs::kAmpEnvAttack,
                          .valueFormatter = createTimeFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.attackSec = *val; });

        helper.addParam(*MacroParamId::kDecay,
                        {
                          .displayName = "Decay",
                          .defaultValue = 0.3f,
                          .minValue = 0.01f,
                          .maxValue = 5.0f,
                          .editCurve = Patch::Metadata::Param::Curve::kExponential,
                          .midiCC = *MidiCCs::kAmpEnvDecay,
                          .valueFormatter = createTimeFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.decaySec = *val; });

        helper.addParam(*MacroParamId::kSustain,
                        {
                          .displayName = "Sustain",
                          .defaultValue = 0.8f,
                          .minValue = 0.0f,
                          .maxValue = 1.0f,
                          .midiCC = *MidiCCs::kAmpEnvSustain,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.sustainLevel = *val; });

        helper.addParam(*MacroParamId::kRelease,
                        {
                          .displayName = "Release",
                          .defaultValue = 0.3f,
                          .minValue = 0.01f,
                          .maxValue = 5.0f,
                          .editCurve = Patch::Metadata::Param::Curve::kExponential,
                          .midiCC = *MidiCCs::kAmpEnvRelease,
                          .valueFormatter = createTimeFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.releaseSec = *val; });

        helper.addParam(*MacroParamId::kTune,
                        {
                          .displayName = "Tune",
                          .defaultValue = 0.0f,
                          .minValue = -24,
                          .maxValue = 24,
                          .midiCC = *MidiCCs::kOscParam0 + 9,
                          .valueFormatter = createSemitoneFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val)
                        { voice.tuneSemitones = std::round(*val); });

        helper.addParam(*MacroParamId::kFine,
                        {
                          .displayName = "Fine",
                          .defaultValue = 0.0f,
                          .minValue = -100,
                          .maxValue = 100,
                          .midiCC = *MidiCCs::kOscParam0 + 10,
                          .valueFormatter = createCentsFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.fineCents = *val; });

        helper.addParam(
          *MacroParamId::kOutputMode,
          {
            .displayName = "Output",
            .defaultValue = 0,
            .minValue = 0,
            .maxValue = 3,
            .isEnum = true,
            .valueFormatter =
              [](const Patch& /*patch*/, Patch::paramvalue_t value)
            { return std::string(kOutputModeNames[std::clamp<int>(std::lround(value), 0, 3)]); },
          },
          [](auto& voice, Patch::optional_paramvalue_t val)
          { voice.outputMode = static_cast<OutputMode>(std::clamp<int>(std::lround(*val), 0, 3)); });

        helper.addParam(*MacroParamId::kVolume,
                        {
                          .displayName = "Volume",
                          .defaultValue = 1.0f,
                          .minValue = 0.0f,
                          .maxValue = 2.0f,
                          .macroOperation = Patch::Metadata::Param::MacroOperation::kMult,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.volume = *val; });

        using EE = EditorElement;
        auto p = [](MacroParamId id) { return EE{ .type = EE::Type::kParam, .id = *id }; };

        metadata.layout33 = Patch::Metadata::EditorLayout{
            .sections = {
              {
                .name = "Oscillator",
                .shortName = "Osc",
                .subsections = {
                  {
                    .elements = {
                      p(MacroParamId::kModel),
                      p(MacroParamId::kHarmonics),
                      p(MacroParamId::kTimbre),
                      p(MacroParamId::kMorph),
                      p(MacroParamId::kTune),
                      p(MacroParamId::kFine),
                    },
                  },
                },
              },
              {
                .name = "Modulation",
                .shortName = "Mod",
                .subsections = {
                  {
                    .elements = {
                      p(MacroParamId::kFmAmount),
                      p(MacroParamId::kTimbreModAmount),
                      p(MacroParamId::kMorphModAmount),
                    },
                  },
                },
              },
              {
                // "Filter" in the name picks the firmware's filter tile icon.
                .name = "LPG Filter",
                .shortName = "LPG",
                .subsections = {
                  {
                    .elements = {
                      p(MacroParamId::kAmpMode),
                      p(MacroParamId::kLpgDecay),
                      p(MacroParamId::kLpgColour),
                    },
                  },
                },
              },
              {
                .name = "Envelope",
                .shortName = "Env",
                .subsections = {
                  {
                    .name = "Amp",
                    .elements = {
                      p(MacroParamId::kAttack),
                      p(MacroParamId::kDecay),
                      p(MacroParamId::kSustain),
                      p(MacroParamId::kRelease),
                    },
                  },
                },
              },
              {
                // Exactly "Voice": the firmware appends its Voice Sleep switch here
                // (as param 18) and shows the gear tile icon.
                .name = "Voice",
                .shortName = "Voice",
                .subsections = {
                  {
                    .elements = {
                      p(MacroParamId::kOutputMode),
                      p(MacroParamId::kVolume),
                    },
                  },
                },
              },
            },
        };

        metadata.layoutFlat = Patch::Metadata::EditorLayout{
            .sections = {
              {
                .name = "Oscillator",
                .shortName = "Osc",
                .elements = {
                  p(MacroParamId::kModel),
                  p(MacroParamId::kHarmonics),
                  p(MacroParamId::kTimbre),
                  p(MacroParamId::kMorph),
                  p(MacroParamId::kTune),
                  p(MacroParamId::kFine),
                },
              },
              {
                .name = "Modulation",
                .shortName = "Mod",
                .elements = {
                  p(MacroParamId::kFmAmount),
                  p(MacroParamId::kTimbreModAmount),
                  p(MacroParamId::kMorphModAmount),
                },
              },
              {
                .name = "LPG Filter",
                .shortName = "LPG",
                .elements = {
                  p(MacroParamId::kAmpMode),
                  p(MacroParamId::kLpgDecay),
                  p(MacroParamId::kLpgColour),
                },
              },
              {
                // Tile label comes from the firmware: "Envelope" sections are numbered ("Env 1").
                .name = "Envelope",
                .shortName = "Env",
                .elements = {
                  p(MacroParamId::kAttack),
                  p(MacroParamId::kDecay),
                  p(MacroParamId::kSustain),
                  p(MacroParamId::kRelease),
                },
              },
              {
                .name = "Voice",
                .shortName = "Voice",
                .elements = {
                  p(MacroParamId::kOutputMode),
                  p(MacroParamId::kVolume),
                },
              },
            },
        };

        metadata.layout23 = metadata.layoutFlat;

        metadata.initDefaultMacros = [](auto& macros)
        {
            macros[0] = Patch::Metadata::Macro{
                .displayName = "Harmonics",
                .modifiers = { { *MacroParamId::kHarmonics, 1.0f } },
                .bipolar = true,
            };
            macros[1] = Patch::Metadata::Macro{
                .displayName = "Timbre",
                .modifiers = { { *MacroParamId::kTimbre, 1.0f } },
                .bipolar = true,
            };
            macros[2] = Patch::Metadata::Macro{
                .displayName = "Morph",
                .modifiers = { { *MacroParamId::kMorph, 1.0f } },
                .bipolar = true,
            };
            macros[3] = Patch::Metadata::Macro{
                .displayName = "LPG Decay",
                .modifiers = { { *MacroParamId::kLpgDecay, 1.0f } },
                .bipolar = true,
            };
            macros[4] = Patch::Metadata::Macro{
                .displayName = "LPG Colour",
                .modifiers = { { *MacroParamId::kLpgColour, 1.0f } },
                .bipolar = true,
            };
            macros[5] = Patch::Metadata::Macro{
                .displayName = "Env > Timbre",
                .modifiers = { { *MacroParamId::kTimbreModAmount, 1.0f } },
                .bipolar = true,
            };
            macros[*Patch::SystemMacroId::kVelocity].modifiers = {
                { *MacroParamId::kVolume, 1.0f },
            };
        };

        metadata.outputChannels = Patch::Metadata::OutputChannels::kStereo;
    }

  private:
    enum class EnvStage : uint8_t
    {
        kIdle = 0,
        kAttack,
        kDecay,
        kSustain,
        kRelease,
    };

    void advanceEnvelope()
    {
        const float dt = kPlaitsBlockSeconds;
        switch (envStage)
        {
            case EnvStage::kIdle:
                envLevel = 0.0f;
                break;
            case EnvStage::kAttack:
                envLevel += (attackSec <= 0.0005f) ? 1.0f : dt / attackSec;
                if (envLevel >= 1.0f)
                {
                    envLevel = 1.0f;
                    envStage = EnvStage::kDecay;
                }
                break;
            case EnvStage::kDecay:
            {
                // Exponential approach to sustain; about 99% settled after decaySec.
                const float k = 1.0f - std::exp(-4.6f * dt / std::max(decaySec, 0.001f));
                envLevel += (sustainLevel - envLevel) * k;
                if (std::fabs(envLevel - sustainLevel) < 1e-4f)
                {
                    envLevel = sustainLevel;
                    envStage = EnvStage::kSustain;
                }
                break;
            }
            case EnvStage::kSustain:
                envLevel = sustainLevel;
                break;
            case EnvStage::kRelease:
            {
                const float k = 1.0f - std::exp(-4.6f * dt / std::max(releaseSec, 0.001f));
                envLevel -= envLevel * k;
                if (envLevel < 1e-4f)
                {
                    envLevel = 0.0f;
                    envStage = EnvStage::kIdle;
                }
                break;
            }
        }
    }

    void renderPlaitsBlock()
    {
        plaitsPatch.engine = plaitsEngine;
        plaitsPatch.note = currentNote + tuneSemitones + fineCents * 0.01f + pitchBendSemitones;
        plaitsPatch.harmonics = harmonics;
        plaitsPatch.timbre = timbre;
        plaitsPatch.morph = morph;
        plaitsPatch.frequency_modulation_amount = fmAmount;
        plaitsPatch.timbre_modulation_amount = timbreModAmount;
        plaitsPatch.morph_modulation_amount = morphModAmount;
        plaitsPatch.decay = lpgDecay;
        plaitsPatch.lpg_colour = lpgColour;

        triggerHigh = gate && forceTriggerLowBlocks == 0;
        if (forceTriggerLowBlocks > 0)
        {
            --forceTriggerLowBlocks;
        }
        plaitsMods.trigger = triggerHigh ? 1.0f : 0.0f;
        plaitsMods.trigger_patched = true;

        if (ampMode == AmpMode::kGate)
        {
            advanceEnvelope();
            // Plaits compresses LEVEL as 1.3x / (0.3 + x). Invert that so the LPG
            // opening follows the ADSR linearly: x = 0.3e / (1.3 - e).
            const float e = std::clamp(envLevel, 0.0f, 1.0f);
            plaitsMods.level = 0.3f * e / (1.3f - e);
            plaitsMods.level_patched = true;
        }
        else
        {
            plaitsMods.level = 0.0f;
            plaitsMods.level_patched = false;
        }

        plaitsVoice.Render(plaitsPatch, plaitsMods, frames.data(), plaits::kBlockSize);

        // Release-only fade (Gate mode): 1 while held, then follows Release.
        const float fadeStart = releaseFade;
        if (ampMode == AmpMode::kGate && !gate)
        {
            const float k = 1.0f - std::exp(-4.6f * kPlaitsBlockSeconds / std::max(releaseSec, 0.001f));
            releaseFade -= releaseFade * k;
            if (releaseFade < 1e-4f)
            {
                releaseFade = 0.0f;
            }
        }
        else
        {
            releaseFade = std::min(1.0f, releaseFade + kFadeInPerBlock);
        }
        const float fadeStep = (releaseFade - fadeStart) / static_cast<float>(plaits::kBlockSize);

        // Fill the FIFO with the fade applied; track the block peak for sleep detection.
        float peak = 0.0f;
        float fade = fadeStart;
        for (size_t i = 0; i < plaits::kBlockSize; ++i)
        {
            fade += fadeStep;
            mainFifo[i] = static_cast<float>(frames[i].out) * fade;
            auxFifo[i] = static_cast<float>(frames[i].aux) * fade;
            peak = std::max(peak, std::max(std::fabs(mainFifo[i]), std::fabs(auxFifo[i])));
        }
        ++noteAgeBlocks;
        silentBlocks = (peak < kSilenceThreshold) ? silentBlocks + 1 : 0;
        bool finished = false;
        if (ampMode == AmpMode::kGate)
        {
            finished = !gate && releaseFade == 0.0f; // output is exactly zero from here
        }
        else if (noteAgeBlocks > kTriggerSettleBlocks)
        {
            finished = plaitsVoice.lpg_bypassed()
                         ? silentBlocks >= kSilentBlocksSelfEnveloped &&
                             !plaitsVoice.speech_word_playing()
                         : plaitsVoice.lpg_gain() < kLpgClosedGain;
        }
        if (finished)
        {
            active = false;
        }
    }

    // Plaits state (about 11 KB, plus 16 KB engine RAM shared by all 24 models).
    plaits::Voice plaitsVoice;
    alignas(16) char engineRam[16384];
    plaits::Patch plaitsPatch{};
    plaits::Modulations plaitsMods{};
    std::array<plaits::Voice::Frame, plaits::kBlockSize> frames{};
    std::array<float, plaits::kBlockSize> mainFifo{}; // int16 scale, release fade applied
    std::array<float, plaits::kBlockSize> auxFifo{};
    size_t readPos = plaits::kBlockSize;
    float releaseFade = 1.0f;

    // Parameters.
    int plaitsEngine = plaitsEngineForMenuIndex(0);
    float harmonics = 0.5f;
    float timbre = 0.5f;
    float morph = 0.5f;
    float fmAmount = 0.0f;
    float timbreModAmount = 0.0f;
    float morphModAmount = 0.0f;
    AmpMode ampMode = AmpMode::kGate;
    float lpgDecay = 0.5f;
    float lpgColour = 0.5f;
    float attackSec = 0.005f;
    float decaySec = 0.3f;
    float sustainLevel = 0.8f;
    float releaseSec = 0.3f;
    float tuneSemitones = 0.0f;
    float fineCents = 0.0f;
    OutputMode outputMode = OutputMode::kMain;
    float volume = 1.0f;

    // Note and voice state.
    float currentNote = 60.0f;
    bool gate = false;
    bool triggerHigh = false;
    int forceTriggerLowBlocks = 0;
    bool active = false;
    EnvStage envStage = EnvStage::kIdle;
    float envLevel = 0.0f;
    int silentBlocks = 0;
    int noteAgeBlocks = 0;

    std::array<float, kAudioBufferSize> lastGraphSamples{};
};

} // namespace polysynth

PSYN_REGISTER_CPP_VOICE(polysynth::MacroOscVoice)
