// TRASH synth engine for Polyend Tracker Community Edition (.psyn).
//
// A port of the Plaits macro-oscillator DSP by Emilie Gillet (MIT License; see
// third_party/mi/NOTICE.md). Each Tracker voice owns one complete Plaits voice with all 24
// models and its own 16 KB engine RAM.
//
//   macro_params.h      the parameter table: IDs, ranges, defaults, formats, editor pages
//   macro_modulators.h  the four modulation sources
//   this file           the voice: notes, modulation routing, the Plaits bridge, amp and sleep
//
// How the voice drives Plaits:
//  * Plaits renders fixed 12-sample blocks (its envelope rates are per block). The Tracker asks
//    for 128-sample blocks, so renderVoiceAudio() pulls from a 12-frame FIFO and refills it one
//    Plaits block at a time (at most 11 samples, 0.25 ms, of added latency). Modulators and
//    parameter values are read once per Plaits block.
//  * Notes drive Plaits' TRIGGER input, so its internal decay envelope modulates FM, Timbre and
//    Morph by their amounts, as on the module with a trigger patched.
//  * Env 1, Env 2 and the LFOs reach every input the module takes as CV, with a depth per destination.
//  * The DSP runs at exactly 44.1 kHz (PLAITS_SAMPLE_RATE). See third_party/mi/PATCHES.md.

#include "macro_params.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "plaits/dsp/voice.h"

#include "macro_modulators.h"

#if !defined(PLAITS_SAMPLE_RATE_IS_EXACT)
#error "Build with PLAITS_SAMPLE_RATE_IS_EXACT: the Tracker clock is exact, unlike the module's"
#endif
static_assert(PLAITS_SAMPLE_RATE == 44100.0f, "Tracker CE renders at 44.1 kHz");

namespace polysynth
{

namespace macroosc
{

static_assert(enumutil::EnumMax<Id>::value == kNumParams - 1, "EnumMax must see every Id");

constexpr float kInt16ToFloat = 1.0f / 32768.0f;
constexpr float kPitchModSemitones = 24.0f;
// plaits::kSampleRate is `static const`, not constexpr.
const float kPlaitsBlockSeconds = static_cast<float>(plaits::kBlockSize) / plaits::kSampleRate;
// Ping mode sleeps when the LPG has closed to -80 dB. Self-enveloped models (drums, strings,
// modal, word-bank speech) bypass the LPG. For those, require 250 ms of output below -80 dBFS,
// so gaps between particles or words do not cut them off.
constexpr float kLpgClosedGain = 1e-4f;
const int kSilentBlocksSelfEnveloped = static_cast<int>(0.25f / kPlaitsBlockSeconds);
constexpr float kSilenceThreshold = 3.0f; // int16 LSBs, about -80 dBFS
// Plaits delays TRIGGER by 5 blocks; do not judge the LPG before the strike lands.
constexpr int kTriggerSettleBlocks = 16;
// A re-trigger during the release fade ramps back to full over 5 ms instead of jumping.
const float kFadeInPerBlock = kPlaitsBlockSeconds / 0.005f;

// Plaits' TRIGGER input: the key gate, or any CV routed to Trigger (Schmitt, 0.5 up / 0.3 down).
// Plaits strikes on a rising edge, so a new strike under an input that is already high needs
// one low block first.
struct TriggerInput
{
    // Called at note-on, before the gate goes high.
    void noteOn(bool gateWasHigh)
    {
        if (gateWasHigh || high)
        {
            lowBlocks = 1;
        }
    }

    // `high` is deliberately kept: Plaits' trigger delay line still holds the old gate after a
    // reset, so the next note-on must still force a low block to re-arm it.
    void reset()
    {
        cvHigh = false;
        lowBlocks = 0;
    }

    // The level to give Plaits for the next block.
    bool next(bool gate, bool cvRouted, float cv)
    {
        const bool cvNow = cvRouted && (cvHigh ? cv > 0.3f : cv > 0.5f);
        if (cvNow && !cvHigh && gate)
        {
            lowBlocks = std::max(lowBlocks, 1); // a CV strike under a held key
        }
        cvHigh = cvNow;
        high = (gate || cvHigh) && lowBlocks == 0;
        if (lowBlocks > 0)
        {
            --lowBlocks;
        }
        return high;
    }

  private:
    bool high = false;
    bool cvHigh = false;
    int lowBlocks = 0;
};

// A released Pluck may still have a finite burst to play. Continuous sources and
// completed waves keep their tone modulation but cannot hold LEVEL or TRIGGER high.
struct ModulationFrame
{
    struct Source { float value; bool pending; };
    // A Level cable stays patched when its source stops: silence is not an
    // automatic strike, even if a delayed trigger arrives after note-off.
    struct Input { float value = 0; bool connected = false; bool routed = false; };
    const std::array<float, kNumParams>& params;
    bool releasedPluck;
    std::array<Source, kModSources> sources;

    // Resolve each input once at its use site. Only Level and Trigger need
    // connection state; the tone inputs consume just the sum.
    Input operator[](ModDest dest) const
    {
        const bool finiteOnly = releasedPluck && (dest == ModDest::kTrigger || dest == ModDest::kLevel);
        Input input;
        for (int src = 0; src < kModSources; ++src)
        {
            const float amount = params[depthIndex(static_cast<int>(dest), src)];
            if (amount == 0) continue;
            input.connected = true;
            if (finiteOnly && !sources[src].pending) continue;
            input.value += amount * sources[src].value;
            input.routed = true;
        }
        return input;
    }
};

// Amp policy: what drives Plaits' LEVEL input, the fade applied after Plaits, and when the
// voice may sleep.
//   Follow Env 1: Env 1 opens the low-pass gate (plus any CV routed to Level). With LEVEL patched,
//             Plaits' LPG closes like a vactrol, with a tail set by Tail (over 1.5 s at
//             50%), so a fade after Plaits follows Env 1 Release instead. It starts at note-off,
//             or when a one-shot (AD) Env 1 has finished. The voice sleeps when it reaches zero.
//   Pluck: Plaits' own strike. Routing a CV to Level patches the input instead, as on the
//             module. The voice sleeps when the LPG has closed, or, for models that bypass the
//             LPG, when they have gone quiet.
struct AmpStage
{
    struct Input
    {
        bool gateMode;
        bool releasing; // Gate mode: Env 1 is done with this note
        float env1Level;
        float releaseSeconds;
        ModulationFrame::Input level;
        bool triggerRouted;
    };

    // ChiptuneEngine mixes the envelope into the bass at clamp(depth * 20).
    // Below +5% the bass sustains, even if only Main is being monitored.
    static bool needsChipFade(const plaits::Voice& voice, float depth)
    {
        return voice.active_engine() == plaitsEngineForModel(kChiptune) && depth < .05f;
    }

    float fade = 1.0f;

    void noteOn(bool fromSleep)
    {
        if (fromSleep)
        {
            fade = 1.0f; // otherwise a re-trigger mid-release ramps back up in advanceFade()
        }
        silentBlocks = 0;
        ageBlocks = 0;
    }
    void clear() { *this = AmpStage{}; }

    void driveLevel(const Input& in, plaits::Modulations& mods) const
    {
        mods.level_patched = in.gateMode || in.level.connected;
        mods.level = mods.level_patched ? lpgLevel((in.gateMode ? in.env1Level : 0.0f) + in.level.value) : 0.0f;
    }

    // Moves `fade` to its value at the end of the block and returns its value at the start.
    float advanceFade(const Input& in, float dt, bool releaseChip)
    {
        const float start = fade;
        if ((in.gateMode && in.releasing) || releaseChip)
        {
            fade -= fade * onePole(dt, releaseChip ? 0.015f : in.releaseSeconds);
            if (fade < 1e-4f)
            {
                fade = 0.0f;
            }
        }
        else
        {
            fade = std::min(1.0f, fade + kFadeInPerBlock);
        }
        return start;
    }

    bool finished(const Input& in, const plaits::Voice& voice, float blockPeak)
    {
        ++ageBlocks;
        silentBlocks = (blockPeak < kSilenceThreshold) ? silentBlocks + 1 : 0;
        if (in.gateMode)
        {
            return in.releasing && fade == 0.0f; // output is exactly zero from here
        }
        if (in.triggerRouted || in.level.routed)
        {
            ageBlocks = 0; // allow the final edge to pass through Plaits' trigger delay
            return false;
        }
        if (ageBlocks <= kTriggerSettleBlocks)
        {
            return false;
        }
        return voice.lpg_bypassed() ? silentBlocks >= kSilentBlocksSelfEnveloped && !voice.speech_word_playing()
                                    : voice.lpg_gain() < kLpgClosedGain;
    }

  private:
    // Plaits compresses LEVEL as 1.3x / (0.3 + x). Invert it so the LPG opens linearly in e.
    static float lpgLevel(float e)
    {
        e = std::clamp(e, 0.0f, 1.0f);
        return 0.3f * e / (1.3f - e);
    }

    int silentBlocks = 0;
    int ageBlocks = 0;
};

} // namespace macroosc

using namespace macroosc;

class MacroOscVoice : public sdk::CustomSynthVoice<MacroOscVoice, Id>
{
  public:
    MacroOscVoice()
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            params[i] = kParams[i].def;
        }
        stmlib::BufferAllocator allocator(engineRam, sizeof(engineRam));
        plaitsVoice.Init(&allocator);
        tracker_wt::ensureFactory(); // normally already done in createMetadata
    }

    bool isActive() override { return active; }

    // Called by the firmware's silencePart (init, patch load, instrument change).
    // Silence at once and forget held notes. The next Render resets the active
    // engine's internal state (Plaits' reload path), so old resonance does not reappear.
    void reset() final
    {
        gate = false;
        active = false;
        trigger.reset();
        amp.clear();
        env1.clear();
        env2.clear();
        lfo[0].restart();
        lfo[1].restart();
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
        trigger.noteOn(gate);
        if (!active)
        {
            // Waking from sleep: the LPG was frozen wherever it was when the voice
            // stopped rendering. Close it so the attack starts from silence.
            plaitsVoice.ResetLPG();
            env1.clear();
            env2.clear();
        }
        amp.noteOn(!active);
        gate = true;
        active = true;
        env1.trigger();
        env2.trigger();
        for (int n = 0; n < 2; ++n)
        {
            if (choice(forLfo(n, Id::kLfo1Retrig)) != 0)
            {
                lfo[n].restart();
            }
        }
    }

    void onNoteOff(const InstrumentVoiceContext& /*ctx*/, note_t /*note*/) final { gate = false; }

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

        const float gain = value(Id::kVolume) * kInt16ToFloat;
        const auto outputMode = static_cast<OutputMode>(choice(Id::kOutput));
        // Parameters are fixed for this callback. The modulators still advance every 12 samples.
        const RenderSettings settings{
            envelopeShape(false), envelopeShape(true), lfoShape(0), lfoShape(1),
            choice(Id::kAmpMode) == static_cast<int>(AmpMode::kGate), choice(Id::kModel), choice(Id::kHitTime),
        };
        // Drain one contiguous run at a time, including leftovers from the previous callback.
        size_t offset = 0;
        while (offset < left.size())
        {
            if (readPos >= plaits::kBlockSize)
            {
                renderPlaitsBlock(settings);
                readPos = 0;
            }
            const size_t count = std::min(left.size() - offset, plaits::kBlockSize - readPos);
            const float* main = mainFifo.data() + readPos;
            const float* aux = auxFifo.data() + readPos;
            if (outputMode == OutputMode::kSplit)
            {
                for (size_t i = 0; i < count; ++i)
                {
                    left[offset + i] = lastGraphSamples[offset + i] = main[i] * gain;
                    right[offset + i] = aux[i] * gain;
                }
            }
            else if (outputMode == OutputMode::kMix)
            {
                for (size_t i = 0; i < count; ++i)
                {
                    // Match the original two rounded multiplies, not a fused multiply-add.
                    const volatile float mainOut = main[i] * gain;
                    const volatile float auxOut = aux[i] * gain;
                    const float mix = 0.5f * (mainOut + auxOut);
                    left[offset + i] = right[offset + i] = lastGraphSamples[offset + i] = mix;
                }
            }
            else
            {
                const float* mono = outputMode == OutputMode::kAux ? aux : main;
                for (size_t i = 0; i < count; ++i)
                {
                    left[offset + i] = right[offset + i] = lastGraphSamples[offset + i] = mono[i] * gain;
                }
            }
            readPos += count;
            offset += count;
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
        auto set = [&](Id id, float val)
        { patch.setParamValue(*id, val, Patch::ParamChangeSource::kPatchAssign); };

        // Tune, Fine, Volume, Output, Mode and the modulators stay as the user set them.
        set(Id::kModel, static_cast<float>(rng.rangeInt(0, static_cast<int>(kModelNames.size()) - 1)));
        set(Id::kHarmonics, rng.range(0.0f, 1.0f));
        set(Id::kTimbre, rng.range(0.1f, 0.9f));
        set(Id::kMorph, rng.range(0.1f, 0.9f));
        set(Id::kHitPitch, rng.chance(0.25f) ? rng.range(-0.4f, 0.4f) : 0.0f);
        set(Id::kHitTimbre, rng.chance(0.5f) ? rng.range(-0.6f, 0.6f) : 0.0f);
        set(Id::kHitMorph, rng.chance(0.4f) ? rng.range(-0.6f, 0.6f) : 0.0f);
        set(Id::kTail, rng.range(0.2f, 0.85f));
        set(Id::kBrightness, rng.range(0.0f, 1.0f));
        set(Id::kEnv1Attack, rng.chance(0.75f) ? rng.range(0.0f, 0.02f) : rng.expRange(0.02f, 0.8f));
        set(Id::kEnv1Decay, rng.expRange(0.08f, 1.5f));
        set(Id::kEnv1Sustain, rng.range(0.3f, 1.0f));
        set(Id::kEnv1Release, rng.expRange(0.05f, 1.2f));
    }

    static void createMetadata(const Patch& /*patch*/, Patch::Metadata& metadata)
    {
        // The loader builds metadata outside the audio interrupt: the place for the one-time
        // shape generation and the /System/Envelopes scan for user slots U 001 - U 128.
        tracker_wt::ensureFactory();
        tracker_wt::scanUserSlots(psyn_bridge::g_host);

        metadata.params.resize(kNumParams);
        metadata.params.shrink_to_fit();
        if (paramHandlers.empty())
        {
            paramHandlers.resize(kNumParams);
        }
        sdk::ParamHelper<MacroOscVoice> helper(metadata, paramHandlers);
        addParams(helper, std::make_integer_sequence<int, kNumParams>{});
        buildLayouts(metadata);

        metadata.initDefaultMacros = [](auto& macros)
        {
            auto macro = [&](int slot, Id target, const char* name)
            {
                macros[slot] = Patch::Metadata::Macro{
                    .displayName = name,
                    .modifiers = { { *target, 1.0f } },
                    .bipolar = true,
                };
            };
            macro(0, Id::kHarmonics, "Harmonics");
            macro(1, Id::kTimbre, "Timbre");
            macro(2, Id::kMorph, "Morph");
            macro(3, Id::kTail, "Tail");
            macro(4, Id::kBrightness, "Bright");
            macro(5, Id::kHitTimbre, "Hit Tone");
            macros[*Patch::SystemMacroId::kVelocity].modifiers = { { *Id::kVolume, 1.0f } };
        };
        metadata.outputChannels = Patch::Metadata::OutputChannels::kStereo;
    }

  private:
    // The SDK wants one stateless handler type per parameter. Every one just stores the value;
    // the voice reads what it needs once per block.
    template<int I>
    struct StoreParam
    {
        void operator()(MacroOscVoice& voice, Patch::optional_paramvalue_t val) const { voice.params[I] = *val; }
    };
    template<int... Is>
    static void addParams(sdk::ParamHelper<MacroOscVoice>& helper, std::integer_sequence<int, Is...>)
    {
        (helper.addParam(Is, toMetadata(static_cast<Id>(Is)), StoreParam<Is>{}), ...);
    }

    float value(Id id) const { return params[static_cast<int>(id)]; }
    // A stepped parameter as an integer inside its table range.
    int choice(Id id) const
    {
        return std::clamp(static_cast<int>(std::lround(value(id))), static_cast<int>(spec(id).min),
                          static_cast<int>(spec(id).max));
    }
    Lfo::Shape lfoShape(int n) const
    {
        auto setting = [&](Id id) { return choice(forLfo(n, id)); };
        return { .wave = waveCode(setting(Id::kLfo1Wave), setting(Id::kLfo1Frame)),
                 .rate = setting(Id::kLfo1Rate),
                 .warpX = setting(Id::kLfo1WarpX),
                 .warpY = setting(Id::kLfo1WarpY),
                 .bipolar = setting(Id::kLfo1Polarity) != 0 };
    }

    EnvelopeSource::Shape envelopeShape(bool second) const
    {
        const auto mode = envelopeMode(second, [this](Id id) { return choice(id); });
        auto setting = [&](Id id) { return choice(forEnv(second, id)); };
        auto continuous = [&](Id id) { return value(forEnv(second, id)); };
        return {
            .mode = mode,
            .stages = { continuous(Id::kEnv1Attack), continuous(Id::kEnv1Decay),
                        continuous(Id::kEnv1Sustain), continuous(Id::kEnv1Release) },
            .wave = mode.wave() ? waveCode(mode.shape - kStageShapes, setting(Id::kEnv1Frame)) : 0,
            .warpX = setting(Id::kEnv1WarpX),
            .warpY = setting(Id::kEnv1WarpY),
            .duration = continuous(Id::kEnv1Duration),
            .sustain = static_cast<float>(setting(Id::kEnv1Hold)) * 0.01f,
        };
    }

    struct RenderSettings
    {
        EnvelopeSource::Shape env1, env2;
        Lfo::Shape lfo1, lfo2;
        bool gateMode;
        int model, hitTime;
    };

    void renderPlaitsBlock(const RenderSettings& settings)
    {
        const float dt = kPlaitsBlockSeconds;
        const bool gateMode = settings.gateMode;
        env1.tick(dt, gate, tempoBpm, settings.env1);
        env2.tick(dt, gate, tempoBpm, settings.env2);
        const bool releasedPluck = !gate && !gateMode;
        const ModulationFrame cv{params, releasedPluck, {{
            {env1.level, env1.pending},
            {env2.level, env2.pending},
            {lfo[0].tick(dt, tempoBpm, settings.lfo1), false},
            {lfo[1].tick(dt, tempoBpm, settings.lfo2), false},
        }}};

        plaitsPatch.engine = plaitsEngineForModel(settings.model);
        plaitsPatch.note = currentNote + std::round(value(Id::kTune)) + value(Id::kFine) * 0.01f + pitchBendSemitones +
                           cv[ModDest::kPitch].value * kPitchModSemitones;
        plaitsPatch.harmonics = value(Id::kHarmonics);
        plaitsPatch.timbre = value(Id::kTimbre) + cv[ModDest::kTimbre].value; // Plaits clamps after its own env
        plaitsPatch.morph = value(Id::kMorph) + cv[ModDest::kMorph].value;
        plaitsPatch.frequency_modulation_amount = value(Id::kHitPitch);
        plaitsPatch.timbre_modulation_amount = value(Id::kHitTimbre);
        plaitsPatch.morph_modulation_amount = value(Id::kHitMorph);
        plaitsPatch.decay = value(Id::kTail);
        const int time = settings.hitTime;
        plaitsPatch.hit_time = time == 0 ? plaitsPatch.decay : hitSetting(time);
        plaitsPatch.lpg_colour = value(Id::kBrightness);
        plaitsMods.harmonics = cv[ModDest::kHarmonics].value;
        plaitsMods.engine = cv[ModDest::kModel].value;
        const auto triggerInput = cv[ModDest::kTrigger];
        plaitsMods.trigger = trigger.next(gate, triggerInput.routed, triggerInput.value) ? 1.0f : 0.0f;
        plaitsMods.trigger_patched = true;

        const AmpStage::Input ampInput{
            .gateMode = gateMode,
            .releasing = env1.releasing,
            .env1Level = env1.level,
            .releaseSeconds = value(Id::kEnv1Release),
            .level = cv[ModDest::kLevel],
            .triggerRouted = triggerInput.routed,
        };
        amp.driveLevel(ampInput, plaitsMods);

        plaitsVoice.Render(plaitsPatch, plaitsMods, frames.data(), plaits::kBlockSize);

        // Into the FIFO with the fade ramped across the block.
        const bool releaseChip = releasedPluck && !ampInput.triggerRouted &&
                                 AmpStage::needsChipFade(plaitsVoice, plaitsPatch.timbre_modulation_amount);
        float fade = amp.advanceFade(ampInput, dt, releaseChip);
        const float fadeStep = (amp.fade - fade) / static_cast<float>(plaits::kBlockSize);
        float peak = 0.0f;
        for (size_t i = 0; i < plaits::kBlockSize; ++i)
        {
            fade += fadeStep;
            mainFifo[i] = static_cast<float>(frames[i].out) * fade;
            auxFifo[i] = static_cast<float>(frames[i].aux) * fade;
            peak = std::max(peak, std::max(std::fabs(mainFifo[i]), std::fabs(auxFifo[i])));
        }
        if (amp.finished(ampInput, plaitsVoice, peak))
        {
            active = false;
        }
    }

    std::array<float, kNumParams> params{};

    // Plaits state (about 11 KB, plus 16 KB engine RAM shared by all 24 models).
    plaits::Voice plaitsVoice;
    alignas(16) char engineRam[16384];
    plaits::Patch plaitsPatch{};
    plaits::Modulations plaitsMods{};
    std::array<plaits::Voice::Frame, plaits::kBlockSize> frames{};
    std::array<float, plaits::kBlockSize> mainFifo{}; // int16 scale, fade applied
    std::array<float, plaits::kBlockSize> auxFifo{};
    size_t readPos = plaits::kBlockSize;

    EnvelopeSource env1, env2;
    std::array<Lfo, 2> lfo{};
    TriggerInput trigger;
    AmpStage amp;

    float currentNote = 60.0f;
    float tempoBpm = 120.0f;
    bool gate = false;
    bool active = false;

    std::array<float, kAudioBufferSize> lastGraphSamples{};
};

} // namespace polysynth

PSYN_REGISTER_CPP_VOICE(polysynth::MacroOscVoice)
