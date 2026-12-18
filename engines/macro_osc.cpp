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

#include "../third_party/polyend/wt_envelopes.h"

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
    // IDs from here on were added with the envelopes and LFOs. Append only: saved
    // patches store params by index.
    kEnv2Attack,
    kEnv2Decay,
    kEnv2Sustain,
    kEnv2Release,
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
    // Mod routing: for each source (Env 1, Env 2, LFO 1, LFO 2), slot A dest/amount,
    // then slot B dest/amount.
    kModFirst,
    kModLast = kModFirst + 15,
    // Envelope types (added later; append only). ID 50 held the loader's Voice Sleep switch
    // (0 or 1) in patches saved before these existed, so it is a param where 0/1 is harmless.
    kEnv1WtWarpX,
    kEnv1Type,
    kEnv1WtWave,
    kEnv1WtDuration,
    kEnv1WtWarpY,
    kEnv1WtSustain,
    kEnv2Type,
    kEnv2WtWave,
    kEnv2WtDuration,
    kEnv2WtWarpX,
    kEnv2WtWarpY,
    kEnv2WtSustain,
};

enum class EnvType : int
{
    kAdsr = 0,
    kAd,        // one-shot attack/decay; note length ignored
    kAr,        // attack to full, hold while gated, release
    kAdLoop,    // attack/decay repeating while gated, then release
    kWavetable, // Tracker WT Env: shape over Duration, optional sustain point
    kCount,
};
static constexpr std::array<const char*, static_cast<int>(EnvType::kCount)> kEnvTypeNames = {
    "ADSR", "AD", "AR", "AD Loop", "Wavetable",
};
constexpr int kEnvExtParamsPer = 6; // Type, WT Wave, WT Duration, WT Warp X, WT Warp Y, WT Sustain
// Param ID for envelope `e` (0/1), field `w` (0 Type, 1 Wave, 2 Duration, 3 Warp X, 4 Warp Y, 5 Sustain).
inline constexpr int envExtParam(int e, int w)
{
    constexpr int kEnv1[kEnvExtParamsPer] = { 51, 52, 53, 50, 54, 55 };
    return e == 0 ? kEnv1[w] : 56 + w;
}

constexpr int kLfoParamsPer = 6; // Wave, Rate, Warp X, Warp Y, Polarity, Retrig
constexpr int kModSources = 4;   // Env 1, Env 2, LFO 1, LFO 2
constexpr int kModSlots = 2;     // A, B per source
static constexpr std::array<const char*, kModSources> kModSourceNames = { "Env 1", "Env 2", "LFO 1", "LFO 2" };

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
static constexpr std::array<const char*, static_cast<int>(ModDest::kCount)> kModDestNames = {
    "Off", "Pitch", "Harmonics", "Timbre", "Morph", "Model", "Level", "Trigger",
};
constexpr float kPitchModSemitones = 24.0f;

inline constexpr int modDestParam(int src, int slot) { return static_cast<int>(MacroParamId::kModFirst) + src * 4 + slot * 2; }
inline constexpr int modAmountParam(int src, int slot) { return modDestParam(src, slot) + 1; }
inline constexpr int lfoParam(int lfo, int which) { return static_cast<int>(MacroParamId::kLfo1Wave) + lfo * kLfoParamsPer + which; }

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

static_assert(enumutil::EnumMax<MacroParamId>::value == 61,
              "EnumMax must see all 62 params (kModel..kEnv2WtSustain)");
static_assert(static_cast<int>(MacroParamId::kEnv1WtWarpX) == 50 && static_cast<int>(MacroParamId::kEnv2WtSustain) == 61 &&
                envExtParam(0, 0) == static_cast<int>(MacroParamId::kEnv1Type) &&
                envExtParam(0, 3) == static_cast<int>(MacroParamId::kEnv1WtWarpX) &&
                envExtParam(1, 5) == static_cast<int>(MacroParamId::kEnv2WtSustain),
              "envExtParam must match the enum");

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
        if (!tracker_wt::g_factoryReady)
        {
            tracker_wt::initFactory(); // normally already done in createMetadata
        }
        env[1].type = EnvType::kWavetable; // Env 2 is the wavetable envelope (WT Env)
        modDest[1][0] = ModDest::kTimbre; // Env 2 -> Timbre by default (see kModFirst params)
        modAmount[1][0] = 0.3f;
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
        env[0].clear();
        env[1].clear();
        lfo[0].phase = 0.0f;
        lfo[1].phase = 0.0f;
        trigCvHigh = false;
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
            env[0].clear();
            env[1].clear();
        }
        // Mid-release re-trigger: releaseFade ramps back up in renderPlaitsBlock().
        gate = true;
        env[0].gateOn();
        env[1].gateOn();
        for (auto& l : lfo)
        {
            if (l.retrig)
            {
                l.phase = 0.0f;
            }
        }
        active = true;
        silentBlocks = 0;
        noteAgeBlocks = 0;
    }

    void onNoteOff(const InstrumentVoiceContext& /*ctx*/, note_t /*note*/) final
    {
        gate = false;
        env[0].gateOff();
        env[1].gateOff();
    }

    void renderVoiceAudio(const InstrumentVoiceContext& ctx,
                          AudioBufferStereoRef outputBuffer)
    {
        if (ctx.tempo > 0.0f)
        {
            tempoBpm = ctx.tempo; // LFO rates are tempo-synced pattern steps
        }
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

    // Stateless handlers (the SDK's ParamHelper requires empty types), one per new param.
    template<int I>
    struct Env2Handler
    {
        void operator()(MacroOscVoice& v, Patch::optional_paramvalue_t val) const
        {
            auto& e = v.env[1];
            if constexpr (I == 0) e.attack = *val;
            else if constexpr (I == 1) e.decay = *val;
            else if constexpr (I == 2) e.sustain = *val;
            else e.release = *val;
        }
    };

    template<int L, int W>
    struct LfoHandler
    {
        void operator()(MacroOscVoice& v, Patch::optional_paramvalue_t val) const
        {
            auto& l = v.lfo[L];
            const int x = static_cast<int>(std::lround(*val));
            if constexpr (W == 0) l.wave = std::clamp(x, 0, tracker_wt::kCount - 1);
            else if constexpr (W == 1) l.rate = std::clamp(x, 0, tracker_wt::kRateCount - 1);
            else if constexpr (W == 2) l.warpX = std::clamp(x, -7, 7);
            else if constexpr (W == 3) l.warpY = std::clamp(x, -7, 7);
            else if constexpr (W == 4) l.bipolar = x != 0;
            else l.retrig = x != 0;
        }
    };

    template<int Src, int Slot, bool IsDest>
    struct ModHandler
    {
        void operator()(MacroOscVoice& v, Patch::optional_paramvalue_t val) const
        {
            if constexpr (IsDest)
            {
                v.modDest[Src][Slot] = static_cast<ModDest>(
                  std::clamp(static_cast<int>(std::lround(*val)), 0, static_cast<int>(ModDest::kCount) - 1));
            }
            else
            {
                v.modAmount[Src][Slot] = *val;
            }
        }
    };

    template<int E, int W>
    struct EnvExtHandler
    {
        void operator()(MacroOscVoice& v, Patch::optional_paramvalue_t val) const
        {
            auto& e = v.env[E];
            const int x = static_cast<int>(std::lround(*val));
            if constexpr (W == 0)
            {
                // Env 1: ADSR, AD, AR or AD Loop. Env 2 is always the wavetable envelope, so its
                // (hidden) Type param is ignored.
                if constexpr (E == 0)
                {
                    e.type = static_cast<EnvType>(std::clamp(x, 0, static_cast<int>(EnvType::kWavetable) - 1));
                }
            }
            else if constexpr (W == 1) e.wtWave = std::clamp(x, 0, tracker_wt::kCount - 1);
            else if constexpr (W == 2) e.wtDuration = *val;
            else if constexpr (W == 3) e.wtWarpX = std::clamp(x, -7, 7);
            else if constexpr (W == 4) e.wtWarpY = std::clamp(x, -7, 7);
            else e.wtSustain = std::clamp(x, 0, 99) * 0.01f;
        }
    };

    static Patch::Metadata::Param envExtParamDef(int e, int w)
    {
        static constexpr const char* kWhat[kEnvExtParamsPer] = { "Type", "WT Wave", "WT Duration", "WT Warp X", "WT Warp Y", "WT Sustain" };
        Patch::Metadata::Param d{ .displayName = fmt::format("Env {} {}", e + 1, kWhat[w]) };
        switch (w)
        {
            case 0:
                d.defaultValue = e == 0 ? 0 : static_cast<int>(EnvType::kWavetable);
                d.minValue = 0;
                d.maxValue = (e == 0 ? static_cast<int>(EnvType::kWavetable) : static_cast<int>(EnvType::kCount)) - 1;
                d.isEnum = true;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) {
                    return std::string(kEnvTypeNames[std::clamp(static_cast<int>(std::lround(v)), 0, static_cast<int>(EnvType::kCount) - 1)]);
                };
                break;
            case 1:
            {
                auto lfoWave = lfoParamDef(0, 0); // same F 001 / U 001 naming
                d.defaultValue = 0;
                d.minValue = 0;
                d.maxValue = tracker_wt::kCount - 1;
                d.isEnum = true;
                d.valueFormatter = lfoWave.valueFormatter;
                break;
            }
            case 2:
                d.defaultValue = 1.0f;
                d.minValue = static_cast<Patch::paramvalue_short_t>(0.01f);
                d.maxValue = 20.0f;
                d.editCurve = Patch::Metadata::Param::Curve::kExponential;
                d.valueFormatter = sdk::createTimeFormatter();
                break;
            case 3:
            case 4:
            {
                auto warp = lfoParamDef(0, 2);
                d.defaultValue = 0;
                d.minValue = -7;
                d.maxValue = 7;
                d.isEnum = true;
                d.valueFormatter = warp.valueFormatter;
                break;
            }
            default:
                d.defaultValue = 0;
                d.minValue = 0;
                d.maxValue = 99;
                d.isEnum = true;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) {
                    const int pct = static_cast<int>(std::lround(v));
                    return pct <= 0 ? std::string("Off") : fmt::format("{}%", pct);
                };
                break;
        }
        return d;
    }

    template<int... Is>
    static void addEnvExtParams(sdk::ParamHelper<MacroOscVoice>& helper, std::integer_sequence<int, Is...>)
    {
        (helper.addParam(envExtParam(Is / kEnvExtParamsPer, Is % kEnvExtParamsPer),
                         envExtParamDef(Is / kEnvExtParamsPer, Is % kEnvExtParamsPer),
                         EnvExtHandler<Is / kEnvExtParamsPer, Is % kEnvExtParamsPer>{}),
         ...);
    }

    template<int... Is>
    static void addEnv2Params(sdk::ParamHelper<MacroOscVoice>& helper, std::integer_sequence<int, Is...>)
    {
        static constexpr const char* kNames[4] = { "Env 2 Attack", "Env 2 Decay", "Env 2 Sustain", "Env 2 Release" };
        static constexpr float kDefaults[4] = { 0.005f, 0.4f, 0.3f, 0.3f };
        auto def = [](int i) {
            Patch::Metadata::Param d{
                .displayName = kNames[i],
                .defaultValue = kDefaults[i],
                .minValue = static_cast<Patch::paramvalue_short_t>((i == 0 || i == 2) ? 0.0f : 0.01f),
                .maxValue = static_cast<Patch::paramvalue_short_t>((i == 2) ? 1.0f : 5.0f),
            };
            if (i == 2)
            {
                d.valueFormatter = sdk::createPercentFormatter();
            }
            else
            {
                d.editCurve = Patch::Metadata::Param::Curve::kExponential;
                d.valueFormatter = sdk::createTimeFormatter();
            }
            return d;
        };
        (helper.addParam(static_cast<int>(MacroParamId::kEnv2Attack) + Is, def(Is), Env2Handler<Is>{}), ...);
    }

    static Patch::Metadata::Param lfoParamDef(int lfoIdx, int which)
    {
        static constexpr const char* kWhat[kLfoParamsPer] = { "Wave", "Rate", "Warp X", "Warp Y", "Polarity", "Retrig" };
        Patch::Metadata::Param d{
            .displayName = fmt::format("LFO {} {}", lfoIdx + 1, kWhat[which]),
            .isEnum = true,
        };
        switch (which)
        {
            case 0:
                d.defaultValue = 17;
                d.minValue = 0;
                d.maxValue = tracker_wt::kCount - 1;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) {
                    const int i = std::clamp(static_cast<int>(std::lround(v)), 0, tracker_wt::kCount - 1);
                    return i < tracker_wt::kFactoryCount ? fmt::format("F {:03d}", i + 1)
                                                         : fmt::format("U {:03d}", i - tracker_wt::kFactoryCount + 1);
                };
                break;
            case 1:
                d.defaultValue = lfoIdx == 0 ? 6 : 10; // 16 steps / 4 steps
                d.minValue = 0;
                d.maxValue = tracker_wt::kRateCount - 1;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) {
                    return std::string(tracker_wt::kRateLabels[std::clamp(static_cast<int>(std::lround(v)), 0, tracker_wt::kRateCount - 1)]);
                };
                break;
            case 2:
            case 3:
                d.defaultValue = 0;
                d.minValue = -7;
                d.maxValue = 7;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) {
                    const int i = static_cast<int>(std::lround(v));
                    return i > 0 ? fmt::format("+{:d}", i) : fmt::format("{:d}", i);
                };
                break;
            case 4:
                d.defaultValue = 1;
                d.minValue = 0;
                d.maxValue = 1;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) { return std::string(std::lround(v) != 0 ? "Bi" : "Uni"); };
                break;
            default:
                d.defaultValue = 0;
                d.minValue = 0;
                d.maxValue = 1;
                d.valueFormatter = [](const Patch&, Patch::paramvalue_t v) { return std::string(std::lround(v) != 0 ? "Note" : "Free"); };
                break;
        }
        return d;
    }

    template<int... Is>
    static void addLfoParams(sdk::ParamHelper<MacroOscVoice>& helper, std::integer_sequence<int, Is...>)
    {
        (helper.addParam(lfoParam(Is / kLfoParamsPer, Is % kLfoParamsPer),
                         lfoParamDef(Is / kLfoParamsPer, Is % kLfoParamsPer),
                         LfoHandler<Is / kLfoParamsPer, Is % kLfoParamsPer>{}),
         ...);
    }

    static Patch::Metadata::Param modParamDef(int src, int slot, bool isDest)
    {
        const bool env2Default = (src == 1 && slot == 0); // Env 2 -> Timbre, like a filter envelope
        const char* slotName = slot == 0 ? "A" : "B"; // a char would format as its code (65)
        if (isDest)
        {
            return Patch::Metadata::Param{
                .displayName = fmt::format("{} Dest {}", kModSourceNames[src], slotName),
                .defaultValue = env2Default ? static_cast<float>(ModDest::kTimbre) : 0.0f,
                .minValue = 0,
                .maxValue = static_cast<int>(ModDest::kCount) - 1,
                .isEnum = true,
                .valueFormatter = [](const Patch&, Patch::paramvalue_t v) {
                    return std::string(kModDestNames[std::clamp(static_cast<int>(std::lround(v)), 0, static_cast<int>(ModDest::kCount) - 1)]);
                },
            };
        }
        return Patch::Metadata::Param{
            .displayName = fmt::format("{} Amount {}", kModSourceNames[src], slotName),
            .defaultValue = env2Default ? 0.3f : 0.0f,
            .minValue = -1,
            .maxValue = 1,
            .valueFormatter = sdk::createPercentFormatter(),
        };
    }

    template<int... Is>
    static void addModParams(sdk::ParamHelper<MacroOscVoice>& helper, std::integer_sequence<int, Is...>)
    {
        // Is = src * 4 + slot * 2 + (0 = dest, 1 = amount)
        (helper.addParam(static_cast<int>(MacroParamId::kModFirst) + Is,
                         modParamDef(Is / 4, (Is / 2) % 2, (Is % 2) == 0),
                         ModHandler<Is / 4, (Is / 2) % 2, (Is % 2) == 0>{}),
         ...);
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

        // The loader builds metadata outside the audio interrupt: the place for the one-time
        // shape generation and the /System/Envelopes scan for user slots U 001 - U 128.
        if (!tracker_wt::g_factoryReady)
        {
            tracker_wt::initFactory();
        }
        tracker_wt::scanUserSlots(psyn_bridge::g_host);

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
                          .displayName = "Plaits Env > Pitch",
                          .defaultValue = 0.0f,
                          .minValue = -1,
                          .maxValue = 1,
                          .midiCC = *MidiCCs::kOscParam0 + 4,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.fmAmount = *val; });

        helper.addParam(*MacroParamId::kTimbreModAmount,
                        {
                          .displayName = "Plaits Env > Timbre",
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
                          .displayName = "Plaits Env > Morph",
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
                          .displayName = "Env 1 Attack",
                          .defaultValue = 0.005f,
                          .minValue = 0.0f,
                          .maxValue = 5.0f,
                          .editCurve = Patch::Metadata::Param::Curve::kExponential,
                          .midiCC = *MidiCCs::kAmpEnvAttack,
                          .valueFormatter = createTimeFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.env[0].attack = *val; });

        helper.addParam(*MacroParamId::kDecay,
                        {
                          .displayName = "Env 1 Decay",
                          .defaultValue = 0.3f,
                          .minValue = 0.01f,
                          .maxValue = 5.0f,
                          .editCurve = Patch::Metadata::Param::Curve::kExponential,
                          .midiCC = *MidiCCs::kAmpEnvDecay,
                          .valueFormatter = createTimeFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.env[0].decay = *val; });

        helper.addParam(*MacroParamId::kSustain,
                        {
                          .displayName = "Env 1 Sustain",
                          .defaultValue = 0.8f,
                          .minValue = 0.0f,
                          .maxValue = 1.0f,
                          .midiCC = *MidiCCs::kAmpEnvSustain,
                          .valueFormatter = createPercentFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.env[0].sustain = *val; });

        helper.addParam(*MacroParamId::kRelease,
                        {
                          .displayName = "Env 1 Release",
                          .defaultValue = 0.3f,
                          .minValue = 0.01f,
                          .maxValue = 5.0f,
                          .editCurve = Patch::Metadata::Param::Curve::kExponential,
                          .midiCC = *MidiCCs::kAmpEnvRelease,
                          .valueFormatter = createTimeFormatter(),
                        },
                        [](auto& voice, Patch::optional_paramvalue_t val) { voice.env[0].release = *val; });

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

        addEnv2Params(helper, std::make_integer_sequence<int, 4>{});
        addLfoParams(helper, std::make_integer_sequence<int, 2 * kLfoParamsPer>{});
        addModParams(helper, std::make_integer_sequence<int, kModSources * kModSlots * 2>{});
        addEnvExtParams(helper, std::make_integer_sequence<int, 2 * kEnvExtParamsPer>{});

        using EE = EditorElement;
        using Section = Patch::Metadata::EditorLayout::EditorSection;
        using Subsection = Patch::Metadata::EditorLayout::EditorSubsection;
        auto ids = [](std::initializer_list<int> list) {
            std::vector<EE> out;
            for (int id : list) out.push_back(EE{ .type = EE::Type::kParam, .id = id });
            return out;
        };
        auto range = [](int first, int count) {
            std::vector<EE> out;
            for (int i = 0; i < count; ++i) out.push_back(EE{ .type = EE::Type::kParam, .id = first + i });
            return out;
        };
        auto concat = [](std::vector<std::vector<EE>> parts) {
            std::vector<EE> out;
            for (auto& part : parts) out.insert(out.end(), part.begin(), part.end());
            return out;
        };
        using P = MacroParamId;
        const auto osc = ids({ *P::kModel, *P::kHarmonics, *P::kTimbre, *P::kMorph, *P::kTune, *P::kFine });
        // Env 1 is the regular envelope; Env 2 is the wavetable envelope. Env 1's WT params and
        // Env 2's ADSR and Type params keep their IDs (patches load by position) but are not shown.
        const auto env1 = ids({ envExtParam(0, 0), *P::kAttack, *P::kDecay, *P::kSustain, *P::kRelease });
        const auto env2 = ids({ envExtParam(1, 1), envExtParam(1, 2), envExtParam(1, 3), envExtParam(1, 4), envExtParam(1, 5) });
        const auto lfo1 = range(lfoParam(0, 0), kLfoParamsPer);
        const auto lfo2 = range(lfoParam(1, 0), kLfoParamsPer);
        const auto plaitsEnv = ids({ *P::kFmAmount, *P::kTimbreModAmount, *P::kMorphModAmount });
        std::vector<EE> modBySource[kModSources];
        for (int src = 0; src < kModSources; ++src) modBySource[src] = range(modDestParam(src, 0), 4);
        const auto lpg = ids({ *P::kAmpMode, *P::kLpgDecay, *P::kLpgColour });
        const auto voiceIds = ids({ *P::kOutputMode, *P::kVolume });

        // The Tracker's patch editor shows the flat layout on a 4x4 tile grid: the sections,
        // then macro tiles M1-M7, so at most 9 sections; at most 30 params per section (the
        // firmware's list arrays do not bounds-check). Tile icons and labels come from
        // substrings in the names: each "Envelope" section is numbered (Env 1, Env 2), and so
        // is each "LFO" section. "Voice" must be exact: the loader appends Voice Sleep there.
        // Grid order (4 per row): Osc, Voice, Filter, Mod / Env 1, Env 2 (WT), LFO 1, LFO 2 / M1-M7.
        metadata.layoutFlat = Patch::Metadata::EditorLayout{ .sections = {
            Section{ .name = "Oscillator", .shortName = "Osc", .elements = osc },
            Section{ .name = "Voice", .shortName = "Voice", .elements = voiceIds },
            Section{ .name = "LPG Filter", .shortName = "LPG", .elements = lpg },
            Section{ .name = "Modulation", .shortName = "Mod",
                     .elements = concat({ plaitsEnv, modBySource[0], modBySource[1], modBySource[2], modBySource[3] }) },
            Section{ .name = "Envelope 1", .shortName = "Env 1", .elements = env1 },
            Section{ .name = "WT Envelope", .shortName = "Env 2", .elements = env2 }, // tile: "Env 2"
            Section{ .name = "LFO 1", .shortName = "LFO 1", .elements = lfo1 },
            Section{ .name = "LFO 2", .shortName = "LFO 2", .elements = lfo2 },
        } };

        // 3x3 knob pages (other Polyend devices): same sections, one page per source.
        metadata.layout33 = Patch::Metadata::EditorLayout{ .sections = {
            Section{ .name = "Oscillator", .shortName = "Osc", .subsections = { Subsection{ .elements = osc } } },
            Section{ .name = "Voice", .shortName = "Voice", .subsections = { Subsection{ .elements = voiceIds } } },
            Section{ .name = "LPG Filter", .shortName = "LPG", .subsections = { Subsection{ .elements = lpg } } },
            Section{ .name = "Modulation", .shortName = "Mod",
                     .subsections = { Subsection{ .name = "Plaits Env", .elements = plaitsEnv },
                                      Subsection{ .name = "Env 1", .elements = modBySource[0] },
                                      Subsection{ .name = "Env 2", .elements = modBySource[1] },
                                      Subsection{ .name = "LFO 1", .elements = modBySource[2] },
                                      Subsection{ .name = "LFO 2", .elements = modBySource[3] } } },
            Section{ .name = "Envelope 1", .shortName = "Env 1", .subsections = { Subsection{ .elements = env1 } } },
            Section{ .name = "WT Envelope", .shortName = "Env 2", .subsections = { Subsection{ .elements = env2 } } },
            Section{ .name = "LFO 1", .shortName = "LFO 1", .subsections = { Subsection{ .elements = lfo1 } } },
            Section{ .name = "LFO 2", .shortName = "LFO 2", .subsections = { Subsection{ .elements = lfo2 } } },
        } };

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
                .displayName = "Plaits Env > Timbre",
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
    struct Adsr
    {
        enum class Stage : uint8_t
        {
            kIdle = 0,
            kAttack,
            kDecay,
            kSustain,
            kRelease,
        };
        EnvType type = EnvType::kAdsr;
        Stage stage = Stage::kIdle;
        float level = 0.0f;
        float attack = 0.005f;
        float decay = 0.3f;
        float sustain = 0.8f;
        float release = 0.3f;
        // Wavetable type (the Tracker's WT Env): shape, time across it, warps, sustain point.
        int wtWave = 0;
        float wtDuration = 1.0f;
        int wtWarpX = 0;
        int wtWarpY = 0;
        float wtSustain = 0.0f; // 0 = off (one-shot); else the held point, 0.01-0.99
        float phase = 0.0f;
        bool started = false;

        // One-shot types run to their end regardless of the gate.
        bool oneShot() const { return type == EnvType::kAd || type == EnvType::kWavetable; }
        bool finished() const
        {
            return type == EnvType::kWavetable ? (started && phase >= 1.0f) : stage == Stage::kIdle;
        }
        void gateOn()
        {
            phase = 0.0f;
            started = true;
            stage = Stage::kAttack;
        }
        void gateOff()
        {
            if (!oneShot() && stage != Stage::kIdle)
            {
                stage = Stage::kRelease;
            }
        }
        void clear()
        {
            stage = Stage::kIdle;
            level = 0.0f;
            phase = 0.0f;
            started = false;
        }
        // Linear attack; exponential decay and release, about 99% settled after their time.
        void tick(float dt, bool gate)
        {
            if (type == EnvType::kWavetable)
            {
                if (!started)
                {
                    level = 0.0f;
                    return;
                }
                if (phase < 1.0f)
                {
                    float next = phase + dt / std::max(wtDuration, 0.001f);
                    if (gate && wtSustain > 0.0f && phase <= wtSustain && next > wtSustain)
                    {
                        next = wtSustain; // hold at the sustain point while the key is down
                    }
                    phase = std::min(next, 1.0f);
                }
                level = tracker_wt::eval(phase, wtWave, wtWarpX, wtWarpY);
                return;
            }
            const bool decaysToZero = type == EnvType::kAd || type == EnvType::kAdLoop;
            switch (stage)
            {
                case Stage::kIdle:
                    level = 0.0f;
                    break;
                case Stage::kAttack:
                    level += (attack <= 0.0005f) ? 1.0f : dt / attack;
                    if (level >= 1.0f)
                    {
                        level = 1.0f;
                        stage = (type == EnvType::kAr) ? Stage::kSustain : Stage::kDecay;
                    }
                    break;
                case Stage::kDecay:
                {
                    const float target = decaysToZero ? 0.0f : sustain;
                    level += (target - level) * onePole(dt, decay);
                    if (std::fabs(level - target) < (decaysToZero ? 1e-3f : 1e-4f))
                    {
                        level = target;
                        if (type == EnvType::kAdLoop && gate)
                        {
                            stage = Stage::kAttack; // loop while held
                        }
                        else
                        {
                            stage = decaysToZero ? Stage::kIdle : Stage::kSustain;
                        }
                    }
                    break;
                }
                case Stage::kSustain:
                    level = (type == EnvType::kAr) ? 1.0f : sustain;
                    break;
                case Stage::kRelease:
                    level -= level * onePole(dt, release);
                    if (level < 1e-4f)
                    {
                        level = 0.0f;
                        stage = Stage::kIdle;
                    }
                    break;
            }
        }
    };

    struct Lfo
    {
        int wave = 17; // F 018: a smooth half-sine bump
        int rate = 6;  // 16 steps
        int warpX = 0;
        int warpY = 0;
        bool bipolar = true;
        bool retrig = false;
        float phase = 0.0f;

        float advance(float dt, float tempoBpm)
        {
            const float stepSeconds = 15.0f / std::max(tempoBpm, 1.0f);
            const float period = tracker_wt::kRateSteps[std::clamp(rate, 0, tracker_wt::kRateCount - 1)] * stepSeconds;
            phase += dt / std::max(period, 1e-4f);
            phase -= std::floor(phase);
            const float y = tracker_wt::eval(phase, wave, warpX, warpY);
            return bipolar ? 2.0f * y - 1.0f : y;
        }
    };

    // ~99% of the way after `seconds`: the per-block coefficient of an exponential approach.
    static float onePole(float dt, float seconds) { return 1.0f - std::exp(-4.6f * dt / std::max(seconds, 0.001f)); }

    bool routed(ModDest dest) const
    {
        for (int src = 0; src < kModSources; ++src)
        {
            for (int slot = 0; slot < kModSlots; ++slot)
            {
                if (modDest[src][slot] == dest && modAmount[src][slot] != 0.0f)
                {
                    return true;
                }
            }
        }
        return false;
    }

    // Plaits compresses LEVEL as 1.3x / (0.3 + x). Invert it so the LPG opens linearly in e.
    static float levelForLpg(float e)
    {
        e = std::clamp(e, 0.0f, 1.0f);
        return 0.3f * e / (1.3f - e);
    }

    void renderPlaitsBlock()
    {
        const float dt = kPlaitsBlockSeconds;
        env[0].tick(dt, gate);
        env[1].tick(dt, gate);
        const float sources[kModSources] = {
            env[0].level,
            env[1].level,
            lfo[0].advance(dt, tempoBpm),
            lfo[1].advance(dt, tempoBpm),
        };
        float sum[static_cast<int>(ModDest::kCount)] = {};
        for (int src = 0; src < kModSources; ++src)
        {
            for (int slot = 0; slot < kModSlots; ++slot)
            {
                sum[static_cast<int>(modDest[src][slot])] += modAmount[src][slot] * sources[src];
            }
        }
        auto cv = [&](ModDest d) { return sum[static_cast<int>(d)]; };

        plaitsPatch.engine = plaitsEngine;
        plaitsPatch.note = currentNote + tuneSemitones + fineCents * 0.01f + pitchBendSemitones +
                           cv(ModDest::kPitch) * kPitchModSemitones;
        plaitsPatch.harmonics = harmonics;
        plaitsPatch.timbre = timbre + cv(ModDest::kTimbre); // Plaits clamps after its own env
        plaitsPatch.morph = morph + cv(ModDest::kMorph);
        plaitsPatch.frequency_modulation_amount = fmAmount;
        plaitsPatch.timbre_modulation_amount = timbreModAmount;
        plaitsPatch.morph_modulation_amount = morphModAmount;
        plaitsPatch.decay = lpgDecay;
        plaitsPatch.lpg_colour = lpgColour;
        plaitsMods.harmonics = cv(ModDest::kHarmonics);
        plaitsMods.engine = cv(ModDest::kModel);

        // TRIGGER input: the key gate, plus any CV routed to Trigger (Schmitt 0.5 / 0.3).
        const bool trigRouted = routed(ModDest::kTrigger);
        const float trigCv = cv(ModDest::kTrigger);
        const bool trigCvNow = trigRouted && (trigCvHigh ? trigCv > 0.3f : trigCv > 0.5f);
        if (trigCvNow && !trigCvHigh && gate)
        {
            forceTriggerLowBlocks = std::max(forceTriggerLowBlocks, 1); // re-arm under a held key
        }
        trigCvHigh = trigCvNow;
        triggerHigh = (gate || trigCvHigh) && forceTriggerLowBlocks == 0;
        if (forceTriggerLowBlocks > 0)
        {
            --forceTriggerLowBlocks;
        }
        plaitsMods.trigger = triggerHigh ? 1.0f : 0.0f;
        plaitsMods.trigger_patched = true;

        // LEVEL input: Env 1 in Gate mode, plus anything routed to Level. In Ping mode,
        // routing Level patches the input, which (as on the module) replaces the strike.
        const bool levelRouted = routed(ModDest::kLevel);
        if (ampMode == AmpMode::kGate)
        {
            plaitsMods.level = levelForLpg(env[0].level + cv(ModDest::kLevel));
            plaitsMods.level_patched = true;
        }
        else if (levelRouted)
        {
            plaitsMods.level = levelForLpg(cv(ModDest::kLevel));
            plaitsMods.level_patched = true;
        }
        else
        {
            plaitsMods.level = 0.0f;
            plaitsMods.level_patched = false;
        }

        plaitsVoice.Render(plaitsPatch, plaitsMods, frames.data(), plaits::kBlockSize);

        // Release fade (Gate mode): 1 while sounding, then follows Env 1 Release. It starts at
        // note-off for gated types, and when a one-shot Env 1 (AD, Wavetable) has finished.
        const bool ampReleasing = env[0].oneShot() ? env[0].finished() : !gate;
        const float fadeStart = releaseFade;
        if (ampMode == AmpMode::kGate && ampReleasing)
        {
            releaseFade -= releaseFade * onePole(dt, env[0].release);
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
            finished = ampReleasing && releaseFade == 0.0f; // output is exactly zero from here
        }
        else if (gate && (trigRouted || levelRouted))
        {
            finished = false; // a CV can still strike or open the gate while the key is held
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
    float tuneSemitones = 0.0f;
    float fineCents = 0.0f;
    OutputMode outputMode = OutputMode::kMain;
    float volume = 1.0f;
    std::array<Adsr, 2> env{};
    std::array<Lfo, 2> lfo{};
    ModDest modDest[kModSources][kModSlots] = {};
    float modAmount[kModSources][kModSlots] = {};

    // Note and voice state.
    float currentNote = 60.0f;
    float tempoBpm = 120.0f;
    bool gate = false;
    bool triggerHigh = false;
    bool trigCvHigh = false;
    int forceTriggerLowBlocks = 0;
    bool active = false;
    int silentBlocks = 0;
    int noteAgeBlocks = 0;

    std::array<float, kAudioBufferSize> lastGraphSamples{};
};

} // namespace polysynth

PSYN_REGISTER_CPP_VOICE(polysynth::MacroOscVoice)
