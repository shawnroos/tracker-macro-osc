#!/usr/bin/env python3
"""Mutation check: break the engine one way at a time and confirm the host tests notice.

Run with `make mutate`. Each mutant is one exact text replacement in a copy of engines/.
A mutant is "caught" when the test run fails with the expected message. A mutant that
still passes means the tests cannot see that behaviour, so the run exits non-zero.

Not covered here, because they need Plaits itself rebuilt:
  * the 44.1 kHz sample rate (macro_osc.cpp refuses to compile at any other rate), and
  * ResetLPG() clearing the gate's ramp and filter (measured directly: 12.1% -> 2.4% wake onset).
"""
import concurrent.futures, os, shlex, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(ROOT, 'build', 'mutants')

OSC, MOD, PARAMS = 'macro_osc.cpp', 'macro_modulators.h', 'macro_params.h'

# (what is broken, file, original text, replacement, text expected in a FAIL line)
MUTANTS = [
    ('a repeated note does not re-arm the trigger', OSC,
     'if (gateWasHigh || high)\n        {\n            lowBlocks = 1;', 'if (gateWasHigh || high)\n        {\n            lowBlocks = 0;',
     're-strike'),
    ('a CV strike under a held key does not re-arm', OSC,
     'lowBlocks = std::max(lowBlocks, 1); // a CV strike under a held key', '',
     'LFO -> Trigger gave'),
    ('no release fade', OSC,
     'fade -= fade * onePole(dt, releaseChip ? 0.015f : in.releaseSeconds);', '(void)dt;',
     'never went idle after release'),
    ('Ping sleeps on a short silence, not on the LPG', OSC,
     'return voice.lpg_bypassed() ? silentBlocks >= kSilentBlocksSelfEnveloped && !voice.speech_word_playing()\n'
     '                                    : voice.lpg_gain() < kLpgClosedGain;',
     'return silentBlocks >= 64;',
     'sparse Particle slept'),
    ('Ping sleep ignores an unfinished Speech word', OSC,
     ' && !voice.speech_word_playing()', '',
     'slow Speech word never sounded'),
    ('the LPG is not reset when the voice wakes', OSC,
     '            plaitsVoice.ResetLPG();\n            env1.clear();', '            env1.clear();',
     'wake onset'),
    ('reset() does nothing', OSC,
     'void reset() final', 'void resetDisabled()',
     'still sounding after reset'),
    ('LEVEL is not corrected for Plaits\' compression', OSC,
     'return 0.3f * e / (1.3f - e);', 'return e;',
     'Sustain 0.4 gave RMS ratio'),
    ('a one-shot Env 1 does not end the note', OSC,
     '.releasing = env1.releasing,', '.releasing = !gate,',
     'AD did not finish and sleep'),
    ('CV routed to Level is dropped', OSC,
     '(in.gateMode ? in.env1Level : 0.0f) + in.level.value', '(in.gateMode ? in.env1Level : 0.0f)',
     'routes had no measurable effect'),
    ('CV routed to Morph is dropped', OSC,
     'value(Id::kMorph) + cv[ModDest::kMorph].value', 'value(Id::kMorph)',
     'routes had no measurable effect'),
    ('Model CV is not latched at the strike', OSC,
     'plaitsMods.trigger_patched = true;', 'plaitsMods.trigger_patched = !cv[ModDest::kModel].routed;',
     'model changed when the Model CV dropped'),
    ('Env 2 never runs', OSC,
     'env2.tick(dt, gate,', 'if (false) env2.tick(dt, gate,',
     'Env 2 -> Pitch did not raise'),
    ('the tempo is ignored', OSC,
     'tempoBpm = ctx.tempo;', 'tempoBpm = 90.0f;',
     'LFO high segments'),
    ('user wavetables are not loaded', OSC,
     'tracker_wt::scanUserSlots(psyn_bridge::g_host);', '',
     'U 001 did not follow'),
    ('AD does not decay to zero', MOD,
     'const bool decaysToZero = type == EnvType::kAd;',
     'const bool decaysToZero = false;',
     'AD did not finish and sleep'),
    ('AR runs a decay stage', MOD,
     'stage = (type == EnvType::kAr) ? (mode.loop ? Stage::kRelease : Stage::kSustain) : Stage::kDecay;', 'stage = Stage::kDecay;',
     'AR dipped after the attack'),
    ('Env 1 does not release when the key is let go', MOD,
     'if (gated && !gate && stage != Stage::kIdle)', 'if (false)',
     'Env 1 did not release'),
    ('the WT envelope does not hold at its sustain point', MOD,
     'next = hold;', '',
     'WT sustain point did not hold'),
    ('LFO polarity is ignored', MOD,
     'return s.bipolar ? 2.0f * y - 1.0f : y;', 'return y;',
     'LFO low segments'),
    ('the Voice section is renamed', PARAMS,
     '{ "Voice", "Voice" },', '{ "Output", "Out" },',
     'wrong section order'),
    ('the default Env 2 -> Timbre route is removed', PARAMS,
     'DEPTHS("Timbre", kTimbre, 0.3f)', 'DEPTHS("Timbre", kTimbre, 0.0f)',
     'default Env 2 -> Timbre'),
    ('envelopes ignore the independent Loop switch', MOD,
     'const auto mode = s.mode;', 'auto mode = s.mode; mode.loop = false;',
     'loop'),
    ('Level disconnected on note-off', OSC,
     'in.gateMode || in.level.connected', 'in.gateMode || in.level.routed',
     'silent Level cable'),
    ('completed waves hold Level open', MOD,
     'pending = !cursor.finished();', 'pending = true;',
     'final value held Pluck open'),
    ('Pluck sleeps between pending strikes', OSC,
     'if (in.triggerRouted || in.level.routed)', 'if (in.level.routed)',
     'missed a late strike'),
    ('sustained Chiptune bass never releases', OSC,
     'const bool releaseChip = releasedPluck', 'const bool releaseChip = false',
     'Chiptune bass did not release'),
    ('changing to AD never leaves sustain', MOD,
     'if (decaysToZero && stage == Stage::kSustain) stage = Stage::kDecay;', '',
     'stuck switching'),
    ('512 steps is only 256 steps', MOD,
     '512, 384, 256, 192', '256, 384, 256, 192',
     '512-step clock drifted'),
    ('the matrix loses LFO 2', OSC,
     'src < kModSources; ++src', 'src < kModSources - 1; ++src',
     'routes had no measurable effect'),
    ('a modulation control leaks onto Voice', PARAMS,
     '"Hit > Pitch", S::kPitch', '"Hit > Pitch", S::kVoice',
     'Voice must contain only Output and Volume'),
    ('Hit Time is always linked to Tail', OSC,
     'time == 0 ? plaitsPatch.decay : hitSetting(time)', 'plaitsPatch.decay',
     'independent Hit Time did not change sweep'),
    ('Hit Time also changes the amp', OSC,
     'plaitsPatch.lpg_colour = value(Id::kBrightness);',
     'plaitsPatch.decay = plaitsPatch.hit_time; plaitsPatch.lpg_colour = value(Id::kBrightness);',
     'Hit Time changed the amp at zero depth'),
    ('envelope loops show Hold as active', PARAMS,
     'case Id::kEnv1Hold: return wave() && !loop;', 'case Id::kEnv1Hold: return wave();',
     'loop fields'),
    ('wave frames are off by one', PARAMS,
     'fmt::format("{} / 16", static_cast<int>(std::lround(v)) + 1)', 'fmt::format("{} / 16", static_cast<int>(std::lround(v)))',
     'is shown as'),
]


def run_mutant(index, mutant, flags, plugin_objects, test_object):
    what, file, old, new, expect = mutant
    work = os.path.join(WORK, f'{index:02d}')
    shutil.copytree(os.path.join(ROOT, 'engines'), os.path.join(work, 'engines'))
    os.symlink(os.path.join(ROOT, 'third_party'), os.path.join(work, 'third_party'))
    path = os.path.join(work, 'engines', file)
    source = open(path).read()
    if source.count(old) != 1:
        return what, 'STALE', f'the original text occurs {source.count(old)} times in {file}'
    open(path, 'w').write(source.replace(old, new))
    obj, exe = os.path.join(work, 'macro_osc.o'), os.path.join(work, 'test')
    build = subprocess.run(['clang++', *flags, '-w', '-c', os.path.join(work, 'engines', OSC), '-o', obj], capture_output=True, text=True)
    if build.returncode == 0:
        build = subprocess.run(['clang++', test_object, obj, *plugin_objects, '-o', exe], capture_output=True, text=True)
    if build.returncode != 0:
        return what, 'NO BUILD', (build.stderr.strip().splitlines() or ['?'])[0]
    run = subprocess.run([exe], capture_output=True, text=True, cwd=work)
    fails = [line.strip() for line in run.stdout.splitlines() if 'FAIL:' in line]
    if run.returncode == 0:
        return what, 'SURVIVED', 'all checks passed'
    hit = [f for f in fails if expect in f]
    if not hit:
        return what, 'WRONG FAILURE', f'expected "{expect}", got: {fails[0] if fails else run.stdout[-200:]}'
    return what, 'caught', f'{hit[0][6:90]} ({len(fails)} failing)'


def main():
    flags = shlex.split(os.environ['MUTATE_FLAGS'])  # the host compiler flags, from the Makefile
    test_object, plugin_objects = sys.argv[1], sys.argv[2:]  # host_test.o, then the Plaits objects
    shutil.rmtree(WORK, ignore_errors=True)
    os.makedirs(WORK)
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        results = list(pool.map(lambda im: run_mutant(im[0], im[1], flags, plugin_objects, test_object), enumerate(MUTANTS)))
    bad = 0
    for what, verdict, detail in results:
        bad += verdict != 'caught'
        print(f'{verdict:>13}  {what}: {detail}')
    print(f'\n{len(results) - bad} of {len(results)} mutants caught')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
