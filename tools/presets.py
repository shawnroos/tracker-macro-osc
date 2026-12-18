#!/usr/bin/env python3
"""Macro Osc factory presets: 5 classics per oscillator model (120 total).

Pipeline (run via `make presets`):
  1. read the plugin's own parameter table (harness MACRO_DUMP_PARAMS),
  2. encode every preset as a Polyend synth .patch (protobuf, polysynth.Patch),
  3. decode each file with the firmware's own nanopb decoder (tools/patch_decode.c),
     and render the DECODED values through the engine (harness MACRO_RENDER),
  4. set Volume so every preset sits at the same loudness, re-encode, re-verify,
  5. write build/presets/MACRO/<NN Model>/<Name>.patch plus audition WAVs and an index.

Each preset starts from its oscillator (Model, Harmonics, Timbre, Morph), then adds the
envelopes, LFOs, mod routes and macros that make that oscillator move.
"""
import math, os, struct, subprocess, sys, html

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')
HARNESS = os.path.join(BUILD, 'host', 'macro_host_test')
DECODER = os.path.join(BUILD, 'host', 'patch_decode')
OUT = os.path.join(BUILD, 'presets', 'MACRO')
AUDITION = os.path.join(BUILD, 'presets', 'audition')
TYPE_ID = 700
VOICE_SLEEP = 1.0  # the loader appends "Voice Sleep" after the plugin's params; firmware saves it too

MODELS = ['Virtual Analog', 'Waveshaper', '2-Op FM', 'Formant', 'Additive', 'Wavetable', 'Chords',
          'Speech', 'Swarm', 'Filtered Noise', 'Particle', 'Inharm String', 'Modal', 'Bass Drum',
          'Snare Drum', 'Hi-Hat', 'VA + Filter', 'Phase Dist', '6-Op FM 1', '6-Op FM 2', '6-Op FM 3',
          'Wave Terrain', 'String Machine', 'Chiptune']

# Plaits quantises some Harmonics settings; aim at the centre of each step.
CHORDS = ['OCT', '5', 'sus4', 'm', 'm7', 'm9', 'm11', '69', 'M9', 'M7', 'M']
def chord(name): return (CHORDS.index(name) + 0.5) / 11 / 1.02
def dx(i): return (i + 0.5) / 32 / 1.02  # 6-op patch index in its bank (32 patches)

def F(n): return n - 1      # factory wave F 001..F 128
def U(n): return 127 + n    # user wave U 001..U 128
TRI, HUMP, SAW_DN, RAMP_UP, SQUARE, SH = F(72), F(18), F(65), F(80), F(49), U(97)
RATES = ['128', '96', '64', '48', '32', '24', '16', '12', '8', '6', '4', '3', '2', '3/2', '1', '3/4',
         '1/2', '3/8', '1/3', '1/4', '3/16', '1/6', '1/8', '1/12', '1/16', '1/24', '1/32', '1/48', '1/64']
def R(steps): return RATES.index(steps)
DESTS = ['Off', 'Pitch', 'Harmonics', 'Timbre', 'Morph', 'Model', 'Level', 'Trigger']
SRC = {'e1': 'Env 1', 'e2': 'Env 2', 'l1': 'LFO 1', 'l2': 'LFO 2'}
VIB = 0.15 / 24  # +/-0.15 semitone vibrato as a Pitch amount (full amount = 24 st)

def lfo(wave=HUMP, rate='16', x=0, y=0, bi=True, retrig=False):
    return dict(wave=wave, rate=R(rate), x=x, y=y, bi=bi, retrig=retrig)

def P(name, model, harm, timbre, morph, phrase='hold', note=48, **kw):
    d = dict(name=name, model=MODELS.index(model), harm=harm, timbre=timbre, morph=morph,
             phrase=phrase, note=note)
    d.update(kw)
    return d

# ---------------------------------------------------------------------------------------
# The presets. Per model: what the oscillator itself does well, then modulation.
#   env1/env2 = (A, D, S, R) seconds/level   pe = Plaits internal env (> Pitch, > Timbre, > Morph)
#   routes = [(source, slot, dest, amount)]  lpg = (decay, colour)  amp = 'gate' | 'ping'
#   macros = [(name, bipolar, [(param name, amount), ...])]  (default set when omitted)
# ---------------------------------------------------------------------------------------
PRESETS = [
    # Virtual Analog: Harmonics = detune between the two waves, Timbre = variable square
    # (pulse -> square -> hard-sync formants), Morph = variable saw (triangle -> notched saw).
    P('Saw Pad', 'Virtual Analog', 0.13, 0.45, 0.85, env1=(1.2, 1.0, 0.85, 2.0), lpg=(0.6, 0.8),
      lfo1=lfo(TRI, '24'), lfo2=lfo(HUMP, '32'),
      routes=[('l1', 'A', 'Harmonics', 0.06), ('l2', 'A', 'Morph', 0.10), ('e2', 'A', 'Timbre', 0.10)],
      env2=(2.0, 2.0, 0.4, 2.0)),
    P('Detuned Lead', 'Virtual Analog', 0.22, 0.30, 0.90, note=60, env1=(0.005, 0.3, 0.9, 0.25),
      env2=(0.005, 0.25, 0.2, 0.3), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'A', 'Timbre', 0.25), ('l1', 'A', 'Pitch', VIB)]),
    P('Sync Brass', 'Virtual Analog', 0.05, 0.80, 0.70, env1=(0.04, 0.5, 0.8, 0.25),
      env2=(0.03, 0.6, 0.25, 0.4), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'A', 'Timbre', 0.18), ('e2', 'B', 'Pitch', 0.012), ('l1', 'A', 'Pitch', VIB * 0.7)]),
    P('PWM Strings', 'Virtual Analog', 0.08, 0.35, 0.20, env1=(0.4, 1.0, 0.85, 1.4), lpg=(0.6, 0.7),
      lfo1=lfo(TRI, '12'), lfo2=lfo(TRI, '32'),
      routes=[('l1', 'A', 'Timbre', 0.14), ('l2', 'A', 'Harmonics', 0.05)]),
    P('Square Bass', 'Virtual Analog', 0.0, 0.50, 0.0, phrase='pluck', note=36,
      env1=(0.002, 0.3, 0.55, 0.08), env2=(0.001, 0.15, 0.0, 0.1), pe=(0, 0, 0.3),
      routes=[('e2', 'A', 'Timbre', 0.2), ('e2', 'B', 'Morph', 0.3)]),

    # Waveshaper: Harmonics = shaper curve, Timbre = wavefolding, Morph = waveform asymmetry.
    P('Wavefold Pluck', 'Waveshaper', 0.30, 0.15, 0.40, phrase='pluck', amp='ping', lpg=(0.45, 0.6),
      pe=(0, 0.6, 0)),
    P('Fold Bass', 'Waveshaper', 0.30, 0.12, 0.50, phrase='pluck', note=36,
      env1=(0.002, 0.35, 0.6, 0.1), env2=(0.001, 0.3, 0.05, 0.15), routes=[('e2', 'A', 'Timbre', 0.35)]),
    P('West Coast Bell', 'Waveshaper', 0.70, 0.50, 0.30, phrase='pluck', amp='ping', lpg=(0.6, 1.0),
      lfo1=lfo(SH, '1', bi=True, retrig=True), routes=[('l1', 'A', 'Timbre', 0.15)], pe=(0, 0.3, 0)),
    P('Asym Drone', 'Waveshaper', 0.55, 0.30, 0.20, note=36, env1=(1.5, 1.0, 1.0, 2.5),
      lfo1=lfo(TRI, '48'), lfo2=lfo(HUMP, '24'),
      routes=[('l1', 'A', 'Morph', 0.30), ('l2', 'A', 'Timbre', 0.22)]),
    P('Folded Lead', 'Waveshaper', 0.20, 0.25, 0.60, note=60, env1=(0.01, 0.4, 0.85, 0.3),
      env2=(0.005, 0.5, 0.25, 0.3), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'A', 'Timbre', 0.30), ('l1', 'A', 'Pitch', VIB)]),

    # 2-Op FM: Harmonics = frequency ratio, Timbre = modulation index, Morph = feedback.
    P('FM E-Piano', '2-Op FM', 0.52, 0.25, 0.10, phrase='pluck', env1=(0.001, 1.6, 0.2, 0.5),
      env2=(0.001, 0.7, 0.0, 0.4), routes=[('e2', 'A', 'Timbre', 0.30)], lfo1=lfo(TRI, '3'),
      lfo2=lfo(HUMP, '3/2')),
    P('FM Bass', '2-Op FM', 0.50, 0.35, 0.25, phrase='pluck', note=36, env1=(0.001, 0.4, 0.6, 0.08),
      env2=(0.001, 0.25, 0.05, 0.1), routes=[('e2', 'A', 'Timbre', 0.35)]),
    P('FM Bell', '2-Op FM', 0.73, 0.45, 0.05, phrase='pluck', amp='ping', lpg=(0.7, 0.9), pe=(0, 0.3, 0)),
    P('Feedback Growl', '2-Op FM', 0.50, 0.40, 0.55, note=36, env1=(0.01, 0.4, 0.9, 0.2),
      lfo1=lfo(HUMP, '2', retrig=True), routes=[('l1', 'A', 'Morph', 0.20), ('l1', 'B', 'Timbre', 0.12)]),
    P('Metal Pad', '2-Op FM', 0.80, 0.25, 0.20, env1=(1.0, 1.0, 0.85, 2.0), lfo1=lfo(TRI, '32'),
      lfo2=lfo(HUMP, '12'), routes=[('l1', 'A', 'Timbre', 0.15), ('l2', 'A', 'Harmonics', 0.02)]),

    # Formant: Harmonics = formant ratio, Timbre = formant frequency, Morph = formant width.
    P('Vowel Pad', 'Formant', 0.40, 0.40, 0.55, env1=(0.8, 1.0, 0.9, 1.8), lfo1=lfo(TRI, '32'),
      lfo2=lfo(HUMP, '3/2'), env2wt=dict(wave=F(27), dur=2.5, sus=50),
      routes=[('l1', 'A', 'Timbre', 0.25), ('l2', 'A', 'Pitch', VIB * 0.6), ('e2', 'A', 'Morph', 0.25)]),
    P('Talk Bass', 'Formant', 0.35, 0.30, 0.50, phrase='pluck', note=36, env1=(0.002, 0.35, 0.6, 0.1),
      env2=(0.002, 0.3, 0.0, 0.1), routes=[('e2', 'A', 'Timbre', 0.35)]),
    P('Choir Ah', 'Formant', 0.45, 0.45, 0.65, env1=(0.5, 1.0, 0.9, 1.5), lfo1=lfo(HUMP, '3/2'),
      lfo2=lfo(TRI, '48'), routes=[('l1', 'A', 'Pitch', VIB), ('l2', 'A', 'Timbre', 0.06)]),
    P('Formant Pluck', 'Formant', 0.30, 0.50, 0.40, phrase='pluck', amp='ping', lpg=(0.5, 0.7),
      pe=(0, 0.4, 0)),
    P('Wah Lead', 'Formant', 0.50, 0.40, 0.45, note=60, env1=(0.01, 0.4, 0.85, 0.3),
      lfo1=lfo(HUMP, '4'), lfo2=lfo(HUMP, '3/2'),
      routes=[('l1', 'A', 'Timbre', 0.30), ('l2', 'A', 'Pitch', VIB)]),

    # Additive: Harmonics = number of spectral bumps, Timbre = loudest harmonic, Morph = bump shape.
    P('Additive Organ', 'Additive', 0.30, 0.20, 0.20, env1=(0.005, 0.2, 1.0, 0.08), lfo1=lfo(HUMP, '1'),
      routes=[('l1', 'A', 'Pitch', VIB * 0.4), ('l1', 'B', 'Timbre', 0.03)]),
    P('Glass Pad', 'Additive', 0.55, 0.70, 0.60, env1=(1.5, 1.0, 0.85, 2.5), lfo1=lfo(TRI, '24'),
      routes=[('l1', 'A', 'Timbre', 0.18)]),
    P('Harmonic Sweep', 'Additive', 0.40, 0.30, 0.50, env1=(0.05, 1.0, 1.0, 1.0),
      lfo1=lfo(TRI, '32', retrig=True), routes=[('l1', 'A', 'Timbre', 0.45)]),
    P('Additive Bell', 'Additive', 0.60, 0.80, 0.90, phrase='pluck', amp='ping', lpg=(0.7, 0.8)),
    P('Hollow Lead', 'Additive', 0.15, 0.45, 0.30, note=60, env1=(0.02, 0.4, 0.85, 0.3),
      env2=(0.01, 0.6, 0.3, 0.4), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'A', 'Timbre', 0.15), ('l1', 'A', 'Pitch', VIB)]),

    # Wavetable: Harmonics = bank, Timbre = row, Morph = column.
    P('Table Scan Pad', 'Wavetable', 0.20, 0.40, 0.30, env1=(1.0, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      lfo2=lfo(HUMP, '48'), env2wt=dict(wave=F(35), dur=3.0),
      routes=[('l1', 'A', 'Morph', 0.30), ('l2', 'A', 'Timbre', 0.18), ('e2', 'A', 'Morph', 0.2)]),
    P('Digital Bass', 'Wavetable', 0.60, 0.30, 0.20, phrase='pluck', note=36, env1=(0.002, 0.35, 0.6, 0.1),
      env2=(0.001, 0.3, 0.0, 0.1), routes=[('e2', 'A', 'Morph', 0.35)]),
    P('PPG Sweep', 'Wavetable', 0.35, 0.25, 0.50, env1=(0.01, 1.5, 0.8, 1.0), env2=(0.005, 2.5, 0.1, 1.0),
      routes=[('e2', 'A', 'Timbre', 0.45)]),
    P('Wavetable Pluck', 'Wavetable', 0.80, 0.50, 0.30, phrase='pluck', amp='ping', lpg=(0.5, 0.7),
      pe=(0, 0, 0.5)),
    P('Stepped Table', 'Wavetable', 0.45, 0.50, 0.50, env1=(0.01, 0.5, 0.9, 0.5), lfo1=lfo(SH, '1'),
      routes=[('l1', 'A', 'Morph', 0.30)]),

    # Chords: Harmonics = chord, Timbre = inversion/transposition, Morph = waveform.
    P('Minor 7 Pad', 'Chords', chord('m7'), 0.35, 0.30, env1=(0.8, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '48'),
      routes=[('l1', 'A', 'Morph', 0.12)]),
    P('Stab Chords', 'Chords', chord('M'), 0.40, 0.55, phrase='pluck', env1=(0.001, 0.3, 0.0, 0.2), env1type='ad',
      env2=(0.001, 0.2, 0.0, 0.2), routes=[('e2', 'A', 'Morph', 0.3)]),
    P('Organ Chords', 'Chords', chord('M7'), 0.30, 0.80, env1=(0.01, 0.2, 1.0, 0.1), lfo1=lfo(HUMP, '1'),
      routes=[('l1', 'A', 'Pitch', VIB * 0.4)]),
    P('Inversion Walk', 'Chords', chord('m9'), 0.40, 0.40, env1=(0.05, 0.5, 0.9, 0.8),
      lfo1=lfo(SH, '2'), routes=[('l1', 'A', 'Timbre', 0.25)]),
    P('Dub Chord', 'Chords', chord('m9'), 0.30, 0.25, phrase='pluck', amp='ping', lpg=(0.55, 0.4),
      pe=(0, 0, 0.3)),

    # Speech: Harmonics = formant synth -> SAM -> LPC words, Timbre = species, Morph = phoneme/word.
    P('Robot Vowels', 'Speech', 0.10, 0.45, 0.50, env1=(0.05, 0.5, 0.9, 0.5), lfo1=lfo(TRI, '8'),
      routes=[('l1', 'A', 'Morph', 0.40)]),
    P('SAM Talk', 'Speech', 0.32, 0.50, 0.40, env1=(0.01, 0.5, 0.9, 0.4), lfo1=lfo(SH, '1'),
      routes=[('l1', 'A', 'Morph', 0.30)]),
    P('Word Bank', 'Speech', 0.60, 0.50, 0.30, phrase='pluck', amp='ping', lpg=(0.6, 0.5)),
    P('Synth Choir', 'Speech', 0.15, 0.35, 0.60, env1=(0.6, 1.0, 0.9, 1.5), lfo1=lfo(HUMP, '3/2'),
      lfo2=lfo(TRI, '32'), routes=[('l1', 'A', 'Pitch', VIB), ('l2', 'A', 'Morph', 0.1)]),
    P('Speak Sequence', 'Speech', 0.85, 0.50, 0.20, amp='ping', lpg=(0.6, 0.5),
      lfo1=lfo(F(117), '8', bi=False, retrig=True), lfo2=lfo(SQUARE, '4', bi=False, retrig=True),
      routes=[('l1', 'A', 'Morph', 0.5), ('l2', 'A', 'Trigger', 1.0)]),

    # Swarm: Harmonics = pitch spread, Timbre = grain density, Morph = grain length.
    P('Swarm Pad', 'Swarm', 0.30, 0.70, 0.60, env1=(1.2, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'A', 'Harmonics', 0.1)]),
    P('Super Swarm Lead', 'Swarm', 0.15, 0.90, 0.90, note=60, env1=(0.01, 0.3, 0.9, 0.3),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'A', 'Pitch', VIB)]),
    P('Grain Cloud', 'Swarm', 0.60, 0.30, 0.20, env1=(0.5, 1.0, 0.9, 1.5), lfo1=lfo(HUMP, '16'),
      routes=[('l1', 'A', 'Timbre', 0.25)]),
    P('Swarm Bass', 'Swarm', 0.05, 0.85, 0.85, phrase='pluck', note=36, env1=(0.002, 0.4, 0.6, 0.12)),
    P('Chorus Drone', 'Swarm', 0.20, 0.80, 0.70, note=36, env1=(2.0, 1.0, 1.0, 3.0),
      lfo1=lfo(TRI, '48'), lfo2=lfo(HUMP, '24'),
      routes=[('l1', 'A', 'Harmonics', 0.15), ('l2', 'A', 'Morph', 0.1)]),

    # Filtered Noise: Harmonics = LP -> BP -> HP, Timbre = clock frequency, Morph = resonance.
    P('Wind', 'Filtered Noise', 0.35, 0.50, 0.60, lfo1=lfo(HUMP, '32'),
      lfo2=lfo(TRI, '24'), env1type='adloop', env1=(1.5, 2.0, 0.0, 2.5),
      routes=[('l1', 'A', 'Timbre', 0.3), ('l2', 'A', 'Morph', 0.15)]),
    P('Surf', 'Filtered Noise', 0.20, 0.45, 0.40, env1=(1.0, 1.0, 1.0, 2.0), lpg=(0.0, 0.5),
      lfo1=lfo(HUMP, '48', retrig=True), routes=[('l1', 'A', 'Timbre', 0.3), ('l1', 'B', 'Level', 0.4)]),
    P('Resonant Ping', 'Filtered Noise', 0.45, 0.50, 0.95, phrase='pluck', amp='ping', lpg=(0.5, 0.6)),
    P('Breath Lead', 'Filtered Noise', 0.50, 0.50, 0.85, note=60, env1=(0.08, 0.5, 0.85, 0.4),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'A', 'Pitch', VIB)]),
    P('Noise Sweep', 'Filtered Noise', 0.10, 0.60, 0.70, env1=(0.01, 2.0, 0.8, 1.0),
      env2=(0.01, 2.5, 0.0, 1.0), routes=[('e2', 'A', 'Harmonics', 0.7)]),

    # Particle: Harmonics = frequency randomness, Timbre = density, Morph = filter type.
    P('Rain', 'Particle', 0.60, 0.30, 0.30, env1=(0.5, 1.0, 1.0, 2.0), lfo1=lfo(HUMP, '24'),
      routes=[('l1', 'A', 'Timbre', 0.12)]),
    P('Crackle Pad', 'Particle', 0.30, 0.50, 0.80, env1=(1.0, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'A', 'Morph', 0.12)]),
    P('Dust Bells', 'Particle', 0.20, 0.25, 0.90, amp='ping', lpg=(0.7, 0.8), lfo1=lfo(SH, '2'),
      lfo2=lfo(SQUARE, '2', bi=False), routes=[('l1', 'A', 'Pitch', 7 / 24 * 0.5), ('l2', 'A', 'Trigger', 1.0)]),
    P('Geiger', 'Particle', 0.80, 0.10, 0.20, env1=(0.01, 0.5, 1.0, 0.5)),
    P('Particle Swell', 'Particle', 0.40, 0.05, 0.60, env1=(0.05, 1.0, 1.0, 1.5),
      env2=(3.0, 1.0, 1.0, 1.5), routes=[('e2', 'A', 'Timbre', 0.6)]),

    # Inharmonic String: Harmonics = inharmonicity, Timbre = excitation brightness, Morph = decay.
    P('Plucked Steel', 'Inharm String', 0.10, 0.60, 0.60, phrase='pluck', amp='ping'),
    P('Koto', 'Inharm String', 0.30, 0.40, 0.40, phrase='pluck', amp='ping', lfo1=lfo(HUMP, '3/2'),
      routes=[('l1', 'A', 'Pitch', VIB * 0.8)]),
    P('Sitar Drone', 'Inharm String', 0.50, 0.55, 0.85, note=36, amp='ping', lfo1=lfo(SQUARE, '4', bi=False),
      routes=[('l1', 'A', 'Trigger', 1.0)]),
    P('Bowed Metal', 'Inharm String', 0.70, 0.30, 0.95, amp='ping', lfo1=lfo(SQUARE, '1/2', bi=False),
      lfo2=lfo(TRI, '16'), routes=[('l1', 'A', 'Trigger', 1.0), ('l2', 'A', 'Timbre', 0.15)]),
    P('Dulcimer Seq', 'Inharm String', 0.25, 0.50, 0.55, amp='ping', lfo1=lfo(SQUARE, '2', bi=False),
      lfo2=lfo(SH, '1'), routes=[('l1', 'A', 'Trigger', 1.0), ('l2', 'A', 'Pitch', 5 / 24)]),

    # Modal: Harmonics = material, Timbre = brightness, Morph = decay.
    P('Marimba', 'Modal', 0.30, 0.45, 0.40, phrase='pluck', amp='ping'),
    P('Bell Tree', 'Modal', 0.80, 0.70, 0.70, phrase='pluck', amp='ping', lfo1=lfo(SH, '1', retrig=True),
      routes=[('l1', 'A', 'Timbre', 0.12)]),
    P('Glass Bowl', 'Modal', 0.60, 0.30, 0.95, amp='ping'),
    P('Kalimba', 'Modal', 0.40, 0.60, 0.30, phrase='pluck', amp='ping'),
    P('Struck Pad', 'Modal', 0.50, 0.40, 0.90, amp='ping', lfo1=lfo(SQUARE, '2', bi=False),
      lfo2=lfo(SH, '2'), routes=[('l1', 'A', 'Trigger', 1.0), ('l2', 'A', 'Timbre', 0.2)]),

    # Bass Drum: Harmonics = attack/overdrive, Timbre = brightness, Morph = decay.
    P('808 Kick', 'Bass Drum', 0.30, 0.30, 0.70, phrase='drum', note=36, amp='ping'),
    P('Punch Kick', 'Bass Drum', 0.70, 0.60, 0.30, phrase='drum', note=36, amp='ping'),
    P('Sub Boom', 'Bass Drum', 0.20, 0.10, 0.95, phrase='drum', note=33, amp='ping'),
    P('Tom Kick', 'Bass Drum', 0.45, 0.50, 0.50, phrase='drum', note=43, amp='ping'),
    P('Click Kick', 'Bass Drum', 0.90, 0.90, 0.20, phrase='drum', note=36, amp='ping',
      lfo1=lfo(SH, '1/2'), routes=[('l1', 'A', 'Timbre', 0.08)]),

    # Snare: Harmonics = tone vs noise, Timbre = drum modes, Morph = decay.
    P('Tight Snare', 'Snare Drum', 0.50, 0.50, 0.30, phrase='drum', amp='ping'),
    P('Fat Snare', 'Snare Drum', 0.40, 0.30, 0.60, phrase='drum', note=45, amp='ping'),
    P('Rim', 'Snare Drum', 0.10, 0.80, 0.10, phrase='drum', note=60, amp='ping'),
    P('Noisy Clap', 'Snare Drum', 0.90, 0.60, 0.40, phrase='drum', amp='ping'),
    P('Brush', 'Snare Drum', 0.95, 0.40, 0.70, phrase='drum', amp='ping', lfo1=lfo(SH, '1/2'),
      routes=[('l1', 'A', 'Timbre', 0.15), ('l1', 'B', 'Morph', 0.1)]),

    # Hi-Hat: Harmonics = metallic vs noise, Timbre = high-pass, Morph = decay.
    P('Closed Hat', 'Hi-Hat', 0.50, 0.60, 0.10, phrase='drum', note=60, amp='ping'),
    P('Open Hat', 'Hi-Hat', 0.50, 0.55, 0.60, phrase='drum', note=60, amp='ping'),
    P('Metal Hat', 'Hi-Hat', 0.90, 0.50, 0.30, phrase='drum', note=60, amp='ping'),
    P('Shaker', 'Hi-Hat', 0.10, 0.80, 0.20, phrase='drum', note=60, amp='ping'),
    P('Hat Groove', 'Hi-Hat', 0.50, 0.60, 0.20, phrase='drum', note=60, amp='ping',
      lfo1=lfo(F(52), '8', bi=False, retrig=True), lfo2=lfo(SH, '1/2'),
      routes=[('l1', 'A', 'Morph', 0.3), ('l2', 'A', 'Timbre', 0.1)]),

    # VA + Filter: Harmonics = resonance/character, Timbre = cutoff, Morph = waveform + sub.
    P('Acid Bass', 'VA + Filter', 0.80, 0.20, 0.60, phrase='pluck', note=36, env1=(0.001, 0.3, 0.7, 0.08),
      env2=(0.001, 0.2, 0.0, 0.1), routes=[('e2', 'A', 'Timbre', 0.45)]),
    P('Fat Analog Bass', 'VA + Filter', 0.30, 0.30, 0.85, phrase='pluck', note=36,
      env1=(0.002, 0.4, 0.7, 0.1), env2=(0.001, 0.35, 0.1, 0.15), routes=[('e2', 'A', 'Timbre', 0.35)]),
    P('Filter Sweep Pad', 'VA + Filter', 0.50, 0.30, 0.50, env1=(0.8, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      lfo2=lfo(TRI, '24'), routes=[('l1', 'A', 'Timbre', 0.30), ('l2', 'A', 'Morph', 0.05)]),
    P('Squelch Lead', 'VA + Filter', 0.65, 0.40, 0.70, note=60, env1=(0.005, 0.4, 0.85, 0.3),
      env2=(0.005, 0.4, 0.2, 0.3), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'A', 'Timbre', 0.35), ('l1', 'A', 'Pitch', VIB)]),
    P('Random Filter', 'VA + Filter', 0.70, 0.40, 0.60, env1=(0.01, 0.5, 0.9, 0.4), lfo1=lfo(SH, '1'),
      routes=[('l1', 'A', 'Timbre', 0.25)]),

    # Phase Distortion: Harmonics = distortion frequency, Timbre = amount, Morph = asymmetry.
    P('CZ Bass', 'Phase Dist', 0.30, 0.40, 0.30, phrase='pluck', note=36, env1=(0.001, 0.35, 0.6, 0.1),
      env2=(0.001, 0.3, 0.0, 0.1), routes=[('e2', 'A', 'Timbre', 0.4)]),
    P('CZ Strings', 'Phase Dist', 0.20, 0.30, 0.60, env1=(0.5, 1.0, 0.85, 1.5), lfo1=lfo(HUMP, '3/2'),
      lfo2=lfo(TRI, '24'), routes=[('l1', 'A', 'Pitch', VIB), ('l2', 'A', 'Timbre', 0.1)]),
    P('Reso Sweep', 'Phase Dist', 0.60, 0.20, 0.50, env1=(0.01, 2.0, 0.7, 1.0), env2=(0.01, 2.0, 0.1, 1.0),
      routes=[('e2', 'A', 'Harmonics', 0.4)]),
    P('PD Brass', 'Phase Dist', 0.35, 0.50, 0.40, env1=(0.05, 0.5, 0.8, 0.3), env2=(0.04, 0.5, 0.3, 0.3),
      lfo1=lfo(HUMP, '3/2'), routes=[('e2', 'A', 'Timbre', 0.25), ('l1', 'A', 'Pitch', VIB * 0.7)]),
    P('PD Bell', 'Phase Dist', 0.75, 0.60, 0.20, phrase='pluck', amp='ping', lpg=(0.7, 0.9)),

    # 6-Op FM banks: Harmonics picks one of 32 DX7 patches, Timbre = modulator level,
    # Morph = envelope stretch.
    P('Solid Bass', '6-Op FM 1', dx(0), 0.50, 0.45, phrase='pluck', note=36, env1=(0.001, 0.5, 1.0, 0.1)),
    P('Analog A', '6-Op FM 1', dx(14), 0.50, 0.50, env1=(0.01, 0.5, 1.0, 0.5), lfo1=lfo(TRI, '24'),
      routes=[('l1', 'A', 'Timbre', 0.1)]),
    P('CS 80', '6-Op FM 1', dx(16), 0.50, 0.50, env1=(0.05, 0.5, 1.0, 1.0), lfo1=lfo(HUMP, '3/2'),
      routes=[('l1', 'A', 'Pitch', VIB)]),
    P('Wineglass', '6-Op FM 1', dx(23), 0.50, 0.60, env1=(0.01, 0.5, 1.0, 1.5), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'A', 'Timbre', 0.1)]),
    P('PPG Vol 1', '6-Op FM 1', dx(26), 0.55, 0.50, env1=(0.01, 0.5, 1.0, 0.8), env2=(0.01, 1.5, 0.2, 0.8),
      routes=[('e2', 'A', 'Timbre', 0.2)]),
    P('DX E-Piano', '6-Op FM 2', dx(0), 0.50, 0.50, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.6),
      lfo1=lfo(TRI, '3'), routes=[('l1', 'A', 'Pitch', VIB * 0.3)]),
    P('Clavinet', '6-Op FM 2', dx(7), 0.50, 0.45, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.1)),
    P('DX Marimba', '6-Op FM 2', dx(17), 0.50, 0.50, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.5)),
    P('Tubular Bells', '6-Op FM 2', dx(22), 0.50, 0.55, phrase='pluck', env1=(0.001, 0.5, 1.0, 1.5)),
    P('DX Koto', '6-Op FM 2', dx(13), 0.50, 0.50, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.5),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'A', 'Pitch', VIB * 0.6)]),
    P('Drawbar Organ', '6-Op FM 3', dx(1), 0.50, 0.50, env1=(0.005, 0.2, 1.0, 0.1), lfo1=lfo(HUMP, '1'),
      routes=[('l1', 'A', 'Pitch', VIB * 0.4)]),
    P('Ice Pad', '6-Op FM 3', dx(10), 0.50, 0.55, env1=(0.5, 1.0, 1.0, 2.0), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'A', 'Timbre', 0.1)]),
    P('DX Strings', '6-Op FM 3', dx(24), 0.50, 0.50, env1=(0.3, 1.0, 1.0, 1.5), lfo1=lfo(HUMP, '3/2'),
      routes=[('l1', 'A', 'Pitch', VIB)]),
    P('DX Brass', '6-Op FM 3', dx(29), 0.50, 0.50, env1=(0.05, 0.5, 1.0, 0.3), env2=(0.05, 0.6, 0.2, 0.3),
      routes=[('e2', 'A', 'Timbre', 0.15)]),
    P('Vangelis Pad', '6-Op FM 3', dx(22), 0.50, 0.55, env1=(0.4, 1.0, 1.0, 2.5), lfo1=lfo(HUMP, '3/2'),
      lfo2=lfo(TRI, '48'), routes=[('l1', 'A', 'Pitch', VIB), ('l2', 'A', 'Timbre', 0.12)]),

    # Wave Terrain: Harmonics = terrain, Timbre = path radius, Morph = path offset.
    P('Terrain Pad', 'Wave Terrain', 0.30, 0.40, 0.50, env1=(1.0, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '48'),
      lfo2=lfo(HUMP, '32'), routes=[('l1', 'A', 'Morph', 0.3), ('l2', 'A', 'Timbre', 0.15)]),
    P('Orbit Lead', 'Wave Terrain', 0.60, 0.50, 0.40, note=60, env1=(0.01, 0.4, 0.85, 0.3),
      lfo1=lfo(HUMP, '4'), lfo2=lfo(HUMP, '3/2'),
      routes=[('l1', 'A', 'Timbre', 0.25), ('l2', 'A', 'Pitch', VIB)]),
    P('Terrain Bass', 'Wave Terrain', 0.20, 0.30, 0.30, phrase='pluck', note=36, env1=(0.002, 0.4, 0.6, 0.1),
      env2=(0.001, 0.3, 0.0, 0.1), routes=[('e2', 'A', 'Timbre', 0.35)]),
    P('Glitch Path', 'Wave Terrain', 0.50, 0.50, 0.50, env1=(0.01, 0.5, 0.9, 0.4), lfo1=lfo(SH, '1/2'),
      lfo2=lfo(SH, '1'), routes=[('l1', 'A', 'Harmonics', 0.3), ('l2', 'A', 'Morph', 0.25)]),
    P('Terrain Pluck', 'Wave Terrain', 0.70, 0.60, 0.40, phrase='pluck', amp='ping', lpg=(0.5, 0.7),
      pe=(0, 0.4, 0)),

    # String Machine: Harmonics = chord, Timbre = chorus/filter, Morph = registration.
    P('Solina Strings', 'String Machine', chord('OCT'), 0.60, 0.50, env1=(0.3, 1.0, 1.0, 1.5)),
    P('String Chords m7', 'String Machine', chord('m7'), 0.55, 0.45, env1=(0.4, 1.0, 1.0, 1.8)),
    P('Organ Ensemble', 'String Machine', chord('M'), 0.40, 0.85, env1=(0.01, 0.2, 1.0, 0.2), env1type='ar'),
    P('Swell Strings', 'String Machine', chord('5'), 0.30, 0.50, env1=(0.8, 1.0, 1.0, 2.0),
      env2=(2.0, 1.0, 1.0, 2.0), routes=[('e2', 'A', 'Timbre', 0.4)]),
    P('Vibrato Strings', 'String Machine', chord('OCT'), 0.65, 0.40, env1=(0.3, 1.0, 1.0, 1.5),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'A', 'Pitch', VIB * 1.3)]),

    # Chiptune: Harmonics = chord, Timbre = arpeggio / inversion, Morph = pulse width.
    P('Chip Lead', 'Chiptune', chord('OCT'), 0.0, 0.30, note=60, env1=(0.002, 0.3, 0.8, 0.2),
      lfo1=lfo(HUMP, '1'), routes=[('l1', 'A', 'Pitch', VIB * 1.5)]),
    P('Major Arp', 'Chiptune', chord('M'), 0.80, 0.40, env1=(0.002, 0.3, 0.9, 0.2)),
    P('Chip Bass', 'Chiptune', chord('OCT'), 0.0, 0.50, phrase='pluck', note=36, env1=(0.001, 0.25, 0.5, 0.05)),
    P('Chip Bell', 'Chiptune', chord('5'), 0.30, 0.20, phrase='pluck', amp='ping', lpg=(0.5, 0.8)),
    P('Minor Arp PWM', 'Chiptune', chord('m'), 0.85, 0.30, env1=(0.002, 0.3, 0.9, 0.2), lfo1=lfo(TRI, '8'),
      routes=[('l1', 'A', 'Morph', 0.2)]),
]

# ---------------------------------------------------------------------------------------
def default_macros(p):
    """Six performance macros: the oscillator's three controls, mod depth, envelope, LPG."""
    lfo_amounts = [(f"{SRC[s]} Amount {sl}", 0.3) for s, sl, d, a in p.get('routes', []) if s in ('l1', 'l2')][:6]
    env2_amounts = [(f"Env 2 Amount {sl}", 0.3) for s, sl, d, a in p.get('routes', []) if s == 'e2'][:2]
    return [
        ('Harmonics', True, [('Harmonics', 1.0)]),
        ('Timbre', True, [('Timbre', 1.0)]),
        ('Morph', True, [('Morph', 1.0)]),
        ('Mod Depth', True, lfo_amounts or [('Plaits Env > Timbre', 0.5)]),
        ('Envelope', True, [('Env 1 Attack', 0.3), ('Env 1 Release', 0.3)] + env2_amounts),
        ('LPG', True, [('LPG Decay', 0.6), ('LPG Colour', 0.6)]),
    ]

def env2_as_wavetable(a, d, s, r):
    """An ADSR-style Env 2 expressed as the Tracker wavetable envelope (Env 2's only type).
    Fast attacks become the F 004 decay ((1-t)^1.85) over the old Decay, holding at the old
    Sustain level when there was one; slow attacks become the F 018 rise-and-fall over twice
    the Attack, holding at the peak when the old envelope sustained."""
    if a < 0.1:
        sus = 0
        if s > 0.02:
            sus = min(99, max(1, round(100 * (1 - s ** (1 / 1.85)))))
        return dict(wave=F(4), dur=max(0.05, d), sus=sus)
    return dict(wave=F(18), dur=2 * a, sus=50 if s > 0.3 else 0)

def preset_values(p, ids):
    v = {}
    def s(name, value):
        assert name in ids, name
        v[ids[name]] = float(value)
    s('Model', p['model']); s('Harmonics', p['harm']); s('Timbre', p['timbre']); s('Morph', p['morph'])
    pe = p.get('pe', (0, 0, 0))
    s('Plaits Env > Pitch', pe[0]); s('Plaits Env > Timbre', pe[1]); s('Plaits Env > Morph', pe[2])
    s('Amp Mode', 1 if p.get('amp') == 'ping' else 0)
    lpg = p.get('lpg', (0.5, 0.5)); s('LPG Decay', lpg[0]); s('LPG Colour', lpg[1])
    for i, (key, default) in enumerate([('env1', (0.005, 0.3, 0.8, 0.3)), ('env2', (0.005, 0.4, 0.3, 0.3))]):
        a, d, su, r = p.get(key, default)
        for what, val in zip(('Attack', 'Decay', 'Sustain', 'Release'), (a, d, su, r)):
            s(f'Env {i + 1} {what}', val)
    # Env 1 is the regular envelope (ADSR, AD, AR, AD Loop); Env 2 is always the wavetable
    # envelope. Its WT settings come from env2wt, or are converted from an ADSR-style env2.
    ENV1_TYPES = ['adsr', 'ad', 'ar', 'adloop']
    s('Env 1 Type', ENV1_TYPES.index(p.get('env1type', 'adsr')))
    s('Env 1 WT Wave', 0); s('Env 1 WT Duration', 1.0); s('Env 1 WT Warp X', 0); s('Env 1 WT Warp Y', 0)
    s('Env 1 WT Sustain', 0)
    wt = p.get('env2wt') or (env2_as_wavetable(*p['env2']) if 'env2' in p else dict(wave=F(1), dur=1.0))
    s('Env 2 Type', 4)
    s('Env 2 WT Wave', wt.get('wave', 0)); s('Env 2 WT Duration', wt.get('dur', 1.0))
    s('Env 2 WT Warp X', wt.get('x', 0)); s('Env 2 WT Warp Y', wt.get('y', 0))
    s('Env 2 WT Sustain', wt.get('sus', 0))
    for i, key in enumerate(('lfo1', 'lfo2')):
        l = p.get(key, lfo())
        s(f'LFO {i + 1} Wave', l['wave']); s(f'LFO {i + 1} Rate', l['rate'])
        s(f'LFO {i + 1} Warp X', l['x']); s(f'LFO {i + 1} Warp Y', l['y'])
        s(f'LFO {i + 1} Polarity', 1 if l['bi'] else 0); s(f'LFO {i + 1} Retrig', 1 if l['retrig'] else 0)
    for src in SRC.values():
        for sl in 'AB':
            s(f'{src} Dest {sl}', 0); s(f'{src} Amount {sl}', 0)
    for src, sl, dest, amt in p.get('routes', []):
        assert -1 <= amt <= 1, (p['name'], amt)
        s(f'{SRC[src]} Dest {sl}', DESTS.index(dest)); s(f'{SRC[src]} Amount {sl}', amt)
    s('Tune', p.get('tune', 0)); s('Fine', p.get('fine', 0))
    s('Output', ['main', 'aux', 'mix', 'split'].index(p.get('out', 'main')))
    s('Volume', p.get('volume', 1.0))
    return v

# ---- protobuf encoding (polysynth.Patch, see vendor/tracker-ce/synth/source/patch/Patch.proto) ----
def varint(n):
    if n < 0: n += 1 << 64
    out = bytearray()
    while True:
        b = n & 0x7F; n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n: return bytes(out)
def key(field, wire): return varint((field << 3) | wire)
def f_varint(field, n): return key(field, 0) + varint(n) if n else b''
def f_float(field, x): return key(field, 5) + struct.pack('<f', x)
def f_bytes(field, b): return key(field, 2) + varint(len(b)) + b

def encode_patch(values, nparams, macros, ids):
    out = f_varint(1, TYPE_ID)
    for i in range(nparams):
        out += f_bytes(6, f_float(1, values[i]))          # Param{ optional float value = 1 }
    out += f_bytes(6, f_float(1, VOICE_SLEEP))           # loader-injected Voice Sleep (on)
    for _ in range(4):
        out += f_bytes(7, b'')                           # 4 fixed-count Sample slots, unused
    for m in range(8):
        if m < len(macros):
            name, bipolar, mods = macros[m]
        elif m == 6:
            name, bipolar, mods = 'Velocity', False, [('Volume', 1.0)]
        else:
            name, bipolar, mods = ('Pressure' if m == 7 else ''), False, []
        assert len(name.encode()) < 32 and len(mods) <= 6
        body = f_bytes(1, name.encode()) if name else b''
        body += f_varint(2, 1 if bipolar else 0) + f_varint(3, len(mods))
        for j in range(6):                               # 6 fixed-count modifier slots
            if j < len(mods):
                pname, amount = mods[j]
                body += f_bytes(4, f_varint(1, ids[pname]) + f_float(2, amount))
            else:
                body += f_bytes(4, b'')
        out += f_bytes(8, body)
    return out

def decode_check(path):
    r = subprocess.run([DECODER, path], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f'firmware decoder rejected {path}: {r.stderr}')
    params, macros, typ = {}, {}, None
    for line in r.stdout.splitlines():
        f = line.split()
        if f[0] == 'type': typ = int(f[1])
        elif f[0] == 'param': params[int(f[1])] = float(f[3])
        elif f[0] == 'macro': macros[int(f[1])] = line
    return typ, params, macros

def main():
    os.makedirs(OUT, exist_ok=True); os.makedirs(AUDITION, exist_ok=True)
    tsv = os.path.join(BUILD, 'presets', 'params.tsv')
    subprocess.run([HARNESS], env={**os.environ, 'MACRO_DUMP_PARAMS': tsv}, check=True, capture_output=True,
                   cwd=os.path.dirname(HARNESS))
    ids, nparams = {}, 0
    for line in open(tsv):
        i, name, *_ = line.rstrip('\n').split('\t')
        ids[name] = int(i); nparams = max(nparams, int(i) + 1)

    names = [p['name'] for p in PRESETS]
    assert len(names) == len(set(names)), 'duplicate preset names'
    per_model = {}
    for p in PRESETS: per_model[p['model']] = per_model.get(p['model'], 0) + 1
    assert all(per_model.get(m, 0) == 5 for m in range(len(MODELS))), per_model

    def build(p):
        folder = os.path.join(OUT, f"{p['model'] + 1:02d} {MODELS[p['model']]}")
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, p['name'] + '.patch')
        values = preset_values(p, ids)
        macros = p.get('macros') or default_macros(p)
        open(path, 'wb').write(encode_patch(values, nparams, macros, ids))
        typ, decoded, dmacros = decode_check(path)
        assert typ == TYPE_ID and len(decoded) == nparams + 1, (path, typ, len(decoded))
        for i in range(nparams):
            f32 = lambda x: struct.pack('<f', x)  # compare as float32: %.9g round-trips float32 exactly
            assert f32(decoded[i]) == f32(values[i]), (path, i, decoded[i], values[i])
        return path, decoded

    def render(entries):
        lst = os.path.join(BUILD, 'presets', 'render.txt')
        with open(lst, 'w') as f:
            for p, decoded, wav in entries:
                kv = ';'.join(f'{i}={decoded[i]!r}' for i in range(nparams))
                f.write(f"{wav}\t{p['phrase']}\t{p['note']}\t{kv}\n")
        r = subprocess.run([HARNESS], env={**os.environ, 'MACRO_RENDER': lst}, capture_output=True, text=True,
                           cwd=os.path.dirname(HARNESS))
        stats = {}
        for line in r.stdout.splitlines():
            if line.startswith('STAT'):
                _, wav, peak, rms, finite, asleep, dur = line.split('\t')
                stats[wav] = dict(peak=float(peak), rms=float(rms), finite=finite == '1', asleep=asleep == '1', dur=float(dur))
        return stats

    # Pass 1: Volume 1, measure. Pass 2: Volume set for an even level, re-encode and re-render.
    TARGET_RMS, PEAK_CAP = 0.12, 0.7
    entries = []
    for p in PRESETS:
        path, decoded = build(p)
        entries.append((p, decoded, os.path.join(AUDITION, os.path.basename(path)[:-6] + '.wav')))
    s1 = render(entries)
    final = []
    for p, decoded, wav in entries:
        st = s1[wav]
        assert st['finite'] and st['peak'] > 0.005, (p['name'], st)
        vol = TARGET_RMS / max(st['rms'], 1e-4)
        vol = min(vol, PEAK_CAP / max(st['peak'], 1e-4), 2.0)
        p['volume'] = round(max(vol, 0.1), 3)
        path, decoded = build(p)
        final.append((p, decoded, wav))
    s2 = render(final)
    rows, problems = [], []
    for p, decoded, wav in final:
        st = s2[wav]
        if not st['finite'] or st['peak'] > 0.95 or st['peak'] < 0.02: problems.append((p['name'], st))
        rows.append((p, st, wav))
    # Listening page.
    with open(os.path.join(BUILD, 'presets', 'index.html'), 'w') as h:
        h.write('<!doctype html><meta charset=utf-8><title>Macro Osc presets</title>'
                '<style>body{font:14px system-ui;margin:2em;max-width:1100px}h2{margin-top:1.5em}'
                'td{padding:2px 10px}audio{height:28px}</style><h1>Macro Osc presets</h1>')
        cur = None
        for p, st, wav in rows:
            if p['model'] != cur:
                if cur is not None: h.write('</table>')
                cur = p['model']; h.write(f"<h2>{cur + 1:02d} {html.escape(MODELS[cur])}</h2><table>")
            routes = ', '.join(f"{SRC[s]}&rarr;{d} {a:+.2f}" for s, sl, d, a in p.get('routes', [])) or '&ndash;'
            h.write(f"<tr><td><b>{html.escape(p['name'])}</b></td><td><audio controls preload=none src='audition/{html.escape(os.path.basename(wav))}'></audio></td>"
                    f"<td>vol {p['volume']:.2f}, peak {st['peak']:.2f}</td><td>{routes}</td></tr>")
        h.write('</table>')
    print(f"{len(rows)} presets in {OUT}")
    print(f"level: rms {min(r[1]['rms'] for r in rows):.3f}-{max(r[1]['rms'] for r in rows):.3f}, "
          f"peak {min(r[1]['peak'] for r in rows):.3f}-{max(r[1]['peak'] for r in rows):.3f}")
    if problems:
        for n, st in problems: print('PROBLEM', n, st)
        sys.exit(1)

if __name__ == '__main__':
    main()
