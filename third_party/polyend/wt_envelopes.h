// Polyend Tracker CE wavetable envelope shapes (WT Env / WT LFO), ported for a .psyn plugin.
//
// Source: polyend/tracker-ce v1.1.1, core/source/mtWavetableEnvelopes.cpp
//   Copyright (c) 2020-2026 Polyend Sp. z o.o. and Polyend Tracker Community Edition Contributors
//   MIT License, subject to the Wholesale Commercial Clone Restriction in Part 2 of that
//   repository's LICENSE (see LICENSE.tracker-ce beside this file).
//
// Plugins cannot read the firmware's g_wtEnvelopeBank, so this rebuilds the same 256 shapes:
// the generator and the Warp X/Y evaluation are copied without changes, and user slots
// U 001 - U 128 load from /System/Envelopes/*.wav with the firmware's naming,
// resampling and bipolar rules, through the plugin host's WAV loader.
// The one difference: the host's WAV loader downmixes stereo, where the firmware reads
// the left channel.

#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "psyn/psyn_plugin.h"

namespace tracker_wt
{

constexpr int kCount = 256;
constexpr int kFactoryCount = 128;
constexpr int kLength = 128;

inline int16_t g_bank[kCount][kLength];
inline bool g_factoryReady = false;
inline bool g_userScanned = false;

inline float clampF(float val, float minV, float maxV)
{
    if (val < minV) return minV;
    if (val > maxV) return maxV;
    return val;
}

// Verbatim from initWavetableEnvelopes().
inline void initFactory()
{
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kTwoPi = 6.28318530717958647692f;
    for (int shape = 0; shape < kCount; ++shape)
    {
        int bank = shape / 16;
        int sub = shape % 16;
        for (int i = 0; i < kLength; ++i)
        {
            float t = (float)i / (float)(kLength - 1);
            float y = 0.0f;
            switch (bank)
            {
                case 0: { float p = 0.5f + sub * 0.45f; y = powf(1.0f - t, p); break; }
                case 1:
                {
                    if (sub < 8) { float p = 0.5f + sub * 0.5f; y = powf(sinf(t * kPi), p); }
                    else
                    {
                        float center = 0.1f + (sub - 8) * 0.1f;
                        float sigma = 0.22f;
                        float diff = (t - center) / sigma;
                        y = expf(-0.5f * diff * diff);
                    }
                    break;
                }
                case 2:
                {
                    int bounces = 2 + (sub % 5);
                    float scaledT = t * bounces;
                    int bIdx = (int)scaledT;
                    if (bIdx >= bounces) bIdx = bounces - 1;
                    float localT = scaledT - bIdx;
                    float arc = 4.0f * localT * (1.0f - localT);
                    float damp = powf(0.55f, (float)bIdx);
                    y = arc * damp;
                    break;
                }
                case 3:
                {
                    static const uint8_t pulseCounts[16] = { 2, 2, 3, 3, 4, 4, 6, 6, 8, 8, 12, 12, 16, 16, 8, 16 };
                    int pulses = pulseCounts[sub];
                    float duty = (sub % 2 == 0) ? 0.5f : 0.25f;
                    float cycle = t * pulses;
                    float frac = cycle - floorf(cycle);
                    y = (frac < duty) ? 1.0f : 0.0f;
                    break;
                }
                case 4:
                {
                    float peak = 0.05f + sub * 0.06f;
                    if (t < peak) y = t / peak;
                    else y = 1.0f - (t - peak) / (1.0f - peak);
                    break;
                }
                case 5:
                {
                    float freq = 2.0f + sub * 1.0f;
                    float decay = expf(-3.5f * t);
                    y = decay * (0.5f + 0.5f * cosf(kTwoPi * freq * t));
                    break;
                }
                case 6:
                {
                    float chirp = (sub < 8) ? (t * t) : sqrtf(t);
                    int n = 3 + (sub % 8);
                    float modT = chirp * n;
                    float frac = modT - floorf(modT);
                    y = (1.0f - t * 0.6f) * ((frac < 0.4f) ? 1.0f : 0.0f);
                    break;
                }
                case 7:
                {
                    int steps = 2 + sub;
                    int curStep = (int)(t * steps);
                    if (curStep >= steps) curStep = steps - 1;
                    if (sub < 8) y = (float)curStep / (float)(steps - 1);
                    else y = 1.0f - ((float)curStep / (float)(steps - 1));
                    break;
                }
                case 8:
                {
                    float w = sinf(t * kTwoPi * (1.0f + sub * 0.3f));
                    y = fabsf(w);
                    if (y > 0.6f) y = 1.2f - y;
                    y *= 1.4f;
                    break;
                }
                case 9:
                {
                    uint16_t pat = 0xAA55 ^ (sub * 0x1111);
                    int bit = (int)(t * 16.0f);
                    if (bit > 15) bit = 15;
                    y = ((pat >> bit) & 1) ? 1.0f : 0.0f;
                    break;
                }
                case 10:
                {
                    float p = 1.2f + sub * 0.3f;
                    if (t < 0.92f) y = powf(t / 0.92f, p);
                    else y = (1.0f - t) / 0.08f;
                    break;
                }
                case 11:
                {
                    float p1 = 0.25f;
                    float p2 = 0.75f;
                    float d1 = (t - p1) / 0.15f;
                    float d2 = (t - p2) / (0.15f + sub * 0.01f);
                    y = 0.7f * expf(-d1 * d1) + (0.5f + sub * 0.03f) * expf(-d2 * d2);
                    break;
                }
                case 12:
                {
                    float wobble = 0.5f + 0.5f * sinf(kTwoPi * (1.0f + sub * 1.5f) * t * t);
                    y = t * wobble;
                    break;
                }
                case 13:
                {
                    float decay = expf(-5.0f * t);
                    float ripple = 0.8f + 0.2f * sinf(kTwoPi * (10.0f + sub * 2.0f) * t);
                    y = decay * ripple;
                    break;
                }
                case 14:
                {
                    uint32_t seed = (uint32_t)(shape * 12345 + (int)(t * 16.0f) * 6789);
                    seed = (seed * 1103515245U + 12345U) & 0x7FFFFFFFU;
                    y = (float)(seed % 1000) / 1000.0f;
                    break;
                }
                case 15:
                default:
                {
                    float s = sinf(t * kPi * 0.5f);
                    float ramp = powf(t, 2.0f + sub * 0.2f);
                    y = 0.5f * s + 0.5f * ramp;
                    break;
                }
            }
            y = clampF(y, 0.0f, 1.0f);
            g_bank[shape][i] = (int16_t)(y * 32767.0f);
        }
    }
    g_factoryReady = true;
}

// Builds the shapes on first use (cheap to call again).
inline void ensureFactory()
{
    if (!g_factoryReady)
    {
        initFactory();
    }
}

// Loads one .wav into user slot `slot` (0..127) with the firmware's rules. Returns true if loaded.
inline bool loadUserSlot(const PsynHostApi* host, const char* path, int slot)
{
    int16_t* pcm = nullptr;
    uint32_t frames = 0, rate = 0;
    uint8_t channels = 0;
    if (host == nullptr || host->load_wav_file == nullptr ||
        !host->load_wav_file(path, &pcm, &frames, &channels, &rate) || pcm == nullptr)
    {
        return false;
    }
    bool ok = false;
    if (frames > 0)
    {
        int16_t raw[kLength];
        int16_t minSample = 32767;
        for (int pt = 0; pt < kLength; ++pt)
        {
            const uint32_t frameIdx = (uint32_t)(((uint64_t)pt * frames) / kLength);
            raw[pt] = pcm[frameIdx];
            if (raw[pt] < minSample) minSample = raw[pt];
        }
        const bool isBipolar = (minSample < -256);
        for (int pt = 0; pt < kLength; ++pt)
        {
            int32_t unipolar = isBipolar ? (((int32_t)raw[pt] + 32768) >> 1) : (int32_t)raw[pt];
            if (unipolar > 32767) unipolar = 32767;
            else if (unipolar < 0) unipolar = 0;
            g_bank[kFactoryCount + slot][pt] = (int16_t)unipolar;
        }
        ok = true;
    }
    if (host->free_wav_file != nullptr)
    {
        host->free_wav_file(pcm);
    }
    return ok;
}

// Scans <root>/Envelopes once, like loadUserWavetablesFromSD(). Must run outside the audio
// path (the plugin calls it from create_metadata). The firmware uses /.system when it exists,
// else /System; the plugin finds the active root by reading one byte of its own .psyn there,
// so it probes only one folder. Worst case is 2 + 128 + 99 probes when no files exist
// (3-digit names, plus unpadded names for 1-99; from 100 up the two spellings coincide).
inline int scanUserSlots(const PsynHostApi* host, const char* selfFileName = "TRASH.psyn")
{
    if (g_userScanned || host == nullptr) return 0;
    g_userScanned = true;
    char path[64];
    const char* root = "/System";
    if (host->read_file != nullptr)
    {
        uint8_t probe = 0;
        snprintf(path, sizeof(path), "/.system/Synths/%s", selfFileName);
        if (host->read_file(path, &probe, 1) > 0) root = "/.system";
    }
    char dir[32];
    snprintf(dir, sizeof(dir), "%s/Envelopes", root);

    // 0-based numbering when 000.wav or 0.wav exists (that file is U 001).
    snprintf(path, sizeof(path), "%s/000.wav", dir);
    bool zeroBased = loadUserSlot(host, path, 0);
    if (!zeroBased)
    {
        snprintf(path, sizeof(path), "%s/0.wav", dir);
        zeroBased = loadUserSlot(host, path, 0);
    }
    int loaded = zeroBased ? 1 : 0;
    for (int i = zeroBased ? 1 : 0; i < 128; ++i)
    {
        const int fileNum = zeroBased ? i : (i + 1);
        snprintf(path, sizeof(path), "%s/%03d.wav", dir, fileNum);
        bool ok = loadUserSlot(host, path, i);
        if (!ok && fileNum < 100)
        {
            snprintf(path, sizeof(path), "%s/%d.wav", dir, fileNum);
            ok = loadUserSlot(host, path, i);
        }
        if (ok) ++loaded;
    }
    return loaded;
}

// Verbatim math from evalWavetableEnvelopeFloat(), with warps as signed -7..+7.
inline float eval(float phase01, int shapeIdx, int warpX, int warpY)
{
    float p = clampF(phase01, 0.0f, 1.0f);
    if (warpX != 0)
    {
        float k = (float)warpX * (1.0f / 9.0f);
        float denom = p * 2.0f * k + 1.0f - k;
        if (denom != 0.0f) p = (p * (1.0f + k)) / denom;
        p = clampF(p, 0.0f, 1.0f);
    }
    float idxF = p * (float)(kLength - 1);
    int idx = (int)idxF;
    if (idx < 0) idx = 0;
    if (idx >= kLength - 1) idx = kLength - 2;
    float frac = idxF - (float)idx;
    const int16_t* tbl = g_bank[shapeIdx < 0 ? 0 : (shapeIdx >= kCount ? kCount - 1 : shapeIdx)];
    float y0 = (float)tbl[idx];
    float y1 = (float)tbl[idx + 1];
    float y = (y0 + frac * (y1 - y0)) * (1.0f / 32767.0f);
    if (warpY == -7) return clampF(1.0f - y, 0.0f, 1.0f);
    if (warpY != 0)
    {
        float ky = (float)warpY * (1.0f / 9.0f);
        float denom = y * 2.0f * ky + 1.0f - ky;
        if (denom != 0.0f) y = (y * (1.0f + ky)) / denom;
        return clampF(y, 0.0f, 1.0f);
    }
    return y;
}

// The Tracker's WT LFO speeds (tempoSyncRatesOthers), in pattern steps per cycle.
// One step is 15 / BPM seconds (four steps per beat).
constexpr int kRateCount = 29;
inline constexpr float kRateSteps[kRateCount] = {
    128,    96,       64,    48,       32,     24,       16,      12,       8,        6,
    4,      3,        2,     1.5,      1,      0.75,     0.5,     0.375,    0.333333, 0.25,
    0.1875, 0.166667, 0.125, 0.083333, 0.0625, 0.041667, 0.03125, 0.020833, 0.015625
};
inline constexpr const char* kRateLabels[kRateCount] = {
    "128 steps", "96 steps",  "64 steps",  "48 steps",  "32 steps", "24 steps",
    "16 steps",  "12 steps",  "8 steps",   "6 steps",   "4 steps",  "3 steps",
    "2 steps",   "3/2 step",  "1 step",    "3/4 step",  "1/2 step", "3/8 step",
    "1/3 step",  "1/4 step",  "3/16 step", "1/6 step",  "1/8 step", "1/12 step",
    "1/16 step", "1/24 step", "1/32 step", "1/48 step", "1/64 step"
};

} // namespace tracker_wt
