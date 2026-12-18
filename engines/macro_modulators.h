// Macro Osc modulation sources: Env 1 (regular envelope), Env 2 (the Tracker's wavetable
// envelope) and the two wavetable LFOs. Each holds only its running state; the settings come
// in with every tick, read from the parameter values, so there is nothing to keep in sync.
// All tick once per Plaits block (12 samples).

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../third_party/polyend/wt_envelopes.h"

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
    kAdLoop, // attack and decay repeating while gated, then release
};

// Env 1. Linear attack; exponential decay and release.
struct Envelope
{
    struct Shape
    {
        EnvType type;
        float attack, decay, sustain, release;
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
        const bool gated = s.type != EnvType::kAd;
        if (gated && !gate && stage != Stage::kIdle)
        {
            stage = Stage::kRelease;
        }
        const bool decaysToZero = s.type == EnvType::kAd || s.type == EnvType::kAdLoop;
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
                    stage = (s.type == EnvType::kAr) ? Stage::kSustain : Stage::kDecay;
                }
                break;
            case Stage::kDecay:
            {
                const float target = decaysToZero ? 0.0f : s.sustain;
                level += (target - level) * onePole(dt, s.decay);
                if (std::fabs(level - target) < (decaysToZero ? 1e-3f : 1e-4f))
                {
                    level = target;
                    if (s.type == EnvType::kAdLoop && gate)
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
                level = (s.type == EnvType::kAr) ? 1.0f : s.sustain;
                break;
            case Stage::kRelease:
                level -= level * onePole(dt, s.release);
                if (level < 1e-4f)
                {
                    level = 0.0f;
                    stage = Stage::kIdle;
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

// Env 2: the Tracker's WT Env. Runs once through a wavetable shape over `duration`, then
// holds the shape's last point. With a sustain point it waits there while the key is held.
struct WtEnvelope
{
    struct Shape
    {
        int wave;        // 0-127 factory (F 001...), 128-255 user (U 001...)
        float duration;  // seconds across the whole shape
        int warpX, warpY;
        float sustain;   // 0 = off (one-shot); else the held point, 0.01-0.99
    };

    float level = 0.0f;

    void trigger()
    {
        phase = 0.0f;
        started = true;
    }
    void clear()
    {
        phase = 0.0f;
        started = false;
        level = 0.0f;
    }

    void tick(float dt, bool gate, const Shape& s)
    {
        if (!started)
        {
            level = 0.0f;
            return;
        }
        if (phase < 1.0f)
        {
            float next = phase + dt / std::max(s.duration, 0.001f);
            if (gate && s.sustain > 0.0f && phase <= s.sustain && next > s.sustain)
            {
                next = s.sustain; // hold at the sustain point while the key is down
            }
            phase = std::min(next, 1.0f);
        }
        level = tracker_wt::eval(phase, s.wave, s.warpX, s.warpY);
    }

  private:
    float phase = 0.0f;
    bool started = false;
};

// A wavetable LFO at one of the Tracker's tempo-synced rates. One pattern step is 15 / BPM
// seconds. The plugin API has no song position, so the phase free-runs, or restarts per note.
struct Lfo
{
    struct Shape
    {
        int wave;
        int rate; // index into tracker_wt::kRateSteps
        int warpX, warpY;
        bool bipolar;
    };

    void restart() { phase = 0.0f; }

    float tick(float dt, float tempoBpm, const Shape& s)
    {
        const float stepSeconds = 15.0f / std::max(tempoBpm, 1.0f);
        const float period = tracker_wt::kRateSteps[s.rate] * stepSeconds;
        phase += dt / std::max(period, 1e-4f);
        phase -= std::floor(phase);
        const float y = tracker_wt::eval(phase, s.wave, s.warpX, s.warpY);
        return s.bipolar ? 2.0f * y - 1.0f : y;
    }

  private:
    float phase = 0.0f;
};

} // namespace polysynth::macroosc
