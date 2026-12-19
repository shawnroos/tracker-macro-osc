// Two independent envelopes and two LFOs. Settings are read once per 12-sample block.
#pragma once

#include "macro_params.h"

namespace polysynth::macroosc
{

// The per-tick coefficient of an exponential approach that is about 99% there after `seconds`.
inline float onePole(float dt, float seconds)
{
    return 1.0f - std::exp(-4.6f * dt / std::max(seconds, 0.001f));
}

enum class EnvType : int
{
    kAdsr = 0,
    kAd,     // one-shot attack and decay; note length ignored
    kAr,     // attack to full, hold while gated, release
};

// Stage envelope. Linear attack; exponential decay and release.
struct Envelope
{
    struct Shape
    {
        EnvType type;
        float attack, decay, sustain, release;
        bool loop;
    };

    float level = 0.0f;

    bool idle() const { return stage == Stage::kIdle; }
    void trigger() { stage = Stage::kAttack; }
    void clear()
    {
        stage = Stage::kIdle;
        level = 0.0f;
    }

    void tick(float dt, bool gate, const Shape& s)
    {
        const bool gated = s.type != EnvType::kAd || s.loop;
        if (gated && !gate && stage != Stage::kIdle)
        {
            stage = Stage::kRelease;
        }
        const bool decaysToZero = s.type == EnvType::kAd;
        switch (stage)
        {
            case Stage::kIdle:
                level = 0.0f;
                break;
            case Stage::kAttack:
                level += (s.attack <= 0.0005f) ? 1.0f : dt / s.attack;
                if (level >= 1.0f)
                {
                    level = 1.0f;
                    stage = (s.type == EnvType::kAr) ? (s.loop ? Stage::kRelease : Stage::kSustain) : Stage::kDecay;
                }
                break;
            case Stage::kDecay:
            {
                const float target = decaysToZero ? 0.0f : s.sustain;
                level += (target - level) * onePole(dt, s.decay);
                if (std::fabs(level - target) < (decaysToZero ? 1e-3f : 1e-4f))
                {
                    level = target;
                    if (decaysToZero && s.loop && gate)
                    {
                        stage = Stage::kAttack; // loop while held
                    }
                    else
                    {
                        stage = decaysToZero ? Stage::kIdle : (s.loop ? Stage::kRelease : Stage::kSustain);
                    }
                }
                break;
            }
            case Stage::kSustain:
                if (s.loop) stage = Stage::kRelease;
                level = (s.type == EnvType::kAr) ? 1.0f : s.sustain;
                break;
            case Stage::kRelease:
                level -= level * onePole(dt, s.release);
                if (level < 1e-4f)
                {
                    level = 0.0f;
                    stage = s.loop && gate ? Stage::kAttack : Stage::kIdle;
                }
                break;
        }
    }

  private:
    enum class Stage : uint8_t
    {
        kIdle = 0,
        kAttack,
        kDecay,
        kSustain,
        kRelease,
    };
    Stage stage = Stage::kIdle;
};

// The extra slow speeds precede the original CE rates in the new menus.
inline float cycleSeconds(int rate, float bpm)
{
    constexpr float slow[] = { 512, 384, 256, 192 };
    const float steps = rate < 4 ? slow[rate] : tracker_wt::kRateSteps[rate - 4];
    return steps * (15.0f / std::max(bpm, 1.0f));
}

// One playback cursor per source. Keep the original WT evaluator and phase math
// for old patches. At 512 steps a cycle spans 235,200 ticks at 120 BPM.
class WaveCursor
{
  public:
    void restart() { phase = error = 0; }
    void clear() { *this = WaveCursor{}; }
    bool finished() const { return phase >= 1; }

    float advance(float dt, float period, bool repeat, float hold, bool precise)
    {
        float increment = dt / std::max(period, 1e-4f);
        if (precise) increment -= error;
        float next = phase + increment;
        error = precise ? (next - phase) - increment : 0.0f;
        if (hold > 0.0f && phase <= hold && next > hold)
        {
            next = hold;
            error = 0;
        }
        if (repeat && next >= 1.0f)
        {
            next -= std::floor(next);
            ++cycle;
        }
        phase = std::min(next, 1.0f);
        return phase;
    }

    float read(int wave, int x, int y) const
    {
        if (wave >= 0) return tracker_wt::eval(phase, wave, x, y);
        const float p = warp(phase, x);
        float v = 0;
        switch (static_cast<Wave>(wave))
        {
            case Wave::kSine: v = 0.5f + 0.5f * std::sin(6.28318530718f * p); break;
            case Wave::kTriangle: v = 1.0f - std::fabs(2.0f * p - 1.0f); break;
            case Wave::kSawUp: v = p; break;
            case Wave::kSawDown: v = 1.0f - p; break;
            case Wave::kSquare: v = p < 0.5f ? 1.0f : 0.0f; break;
            case Wave::kRandom:
            {
                // Eight held steps per cycle, independent of Plaits' noise generator.
                uint32_t n = cycle * 8u + std::min(7u, static_cast<unsigned>(p * 8)) + 1u;
                n *= 0x9e3779b9u;
                n ^= n >> 16;
                n *= 0x85ebca6bu;
                n ^= n >> 13;
                v = static_cast<float>(n >> 8) * (1.0f / 16777216.0f);
                break;
            }
        }
        return y == -7 ? 1.0f - v : warp(v, y);
    }

  private:
    static float warp(float p, int amount)
    {
        return amount ? p * (9 + amount) / (9 - amount + 2 * p * amount) : p;
    }
    float phase = 0, error = 0;
    uint32_t cycle = 0;
};

struct EnvelopeSource
{
    struct Shape
    {
        bool useWave;
        Envelope::Shape stages;
        int wave, warpX, warpY;
        float duration, sustain;
        int rate; // 0 = seconds, otherwise index + 1
    };
    float level = 0.0f;
    bool releasing = false;
    void clear() { *this = EnvelopeSource{}; }
    void trigger()
    {
        stages.trigger();
        cursor.restart();
        releasing = false;
    }

    void tick(float dt, bool gate, float bpm, const Shape& s)
    {
        const bool loop = s.stages.loop;
        if (!s.useWave)
        {
            stages.tick(dt, gate, s.stages);
            level = stages.level;
            releasing = s.stages.type == EnvType::kAd && !loop ? stages.idle() : !gate;
            return;
        }
        if (loop && !gate)
        {
            // Never start a new pulse after note-off, even on a Ping trigger route.
            level = 0;
            releasing = true;
            return;
        }
        const bool synced = loop && s.rate > 0;
        const float period = synced ? cycleSeconds(s.rate - 1, bpm) : s.duration;
        cursor.advance(dt, period, loop, !loop && gate ? s.sustain : 0.0f, synced && s.rate <= 4);
        level = cursor.read(s.wave, s.warpX, s.warpY);
        releasing = !gate || (!loop && cursor.finished());
    }

  private:
    Envelope stages;
    WaveCursor cursor;
};

struct Lfo
{
    struct Shape
    {
        int wave, rate, warpX, warpY;
        bool bipolar;
    };
    void restart() { cursor.clear(); }
    float tick(float dt, float tempoBpm, const Shape& s)
    {
        cursor.advance(dt, cycleSeconds(s.rate, tempoBpm), true, 0, s.rate < 4);
        const float y = cursor.read(s.wave, s.warpX, s.warpY);
        return s.bipolar ? 2.0f * y - 1.0f : y;
    }

  private:
    WaveCursor cursor;
};

} // namespace polysynth::macroosc
