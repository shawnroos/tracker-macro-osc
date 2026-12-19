#!/usr/bin/env python3
"""TRASH factory presets: 16 presets per oscillator model (384 total).

Pipeline (run via `make presets`):
  1. read the plugin's own parameter table (macro_tool dump-params),
  2. encode every preset as a Polyend synth .patch (protobuf, polysynth.Patch),
  3. decode each file with the firmware's own nanopb decoder (tools/patch_decode.c),
     and render the DECODED values through the engine (macro_tool render),
  4. set Volume so every preset sits at the same loudness, re-encode, re-verify,
  5. write build/presets/TRASH/<NN Model>/<Name>.patch plus audition WAVs and an index.

Each preset starts from its oscillator (Model, Harmonics, Timbre, Morph), then adds the
envelopes, LFOs, mod routes and macros that make that oscillator move.
"""
import filecmp, html, os, struct, subprocess, sys, zipfile

from preset_spec import (CLASSIC, MODELS, SRC, F, HUMP, P, SAW_DN, SH, SQUARE, TRI,
                         VIB, chord, dx, lfo, wt)
from performance import TARGETS, performance_macro
from showcase import showcase

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')
TOOL = os.path.join(BUILD, 'host', 'macro_tool')
DECODER = os.path.join(BUILD, 'host', 'patch_decode')
OUT = os.path.join(BUILD, 'presets', 'TRASH')
AUDITION = os.path.join(BUILD, 'presets', 'audition')
TYPE_ID = 700
VOICE_SLEEP = 1.0  # the loader appends "Voice Sleep" after the plugin's params; firmware saves it too

# ---------------------------------------------------------------------------------------
# The presets. Per model: what the oscillator itself does well, then modulation.
#   env1 = (A, D, S, R), env1type = adsr | ad | ar, env1loop = True/False   env2 = wt(shape, seconds, sus=%)
#   pe = Plaits internal env (> Pitch, > Timbre, > Morph)
#   routes = [(source, dest, amount)]  lpg = (decay, colour)  amp = 'gate' | 'ping'
#   macros = [(name, bipolar, [(param name, amount), ...])]  (default set when omitted)
# ---------------------------------------------------------------------------------------
PRESETS = [
    # Virtual Analog: Harmonics = detune between the two waves, Timbre = variable square
    # (pulse -> square -> hard-sync formants), Morph = variable saw (triangle -> notched saw).
    P('Saw Pad', 'Virtual Analog', 0.13, 0.45, 0.85, env1=(1.2, 1.0, 0.85, 2.0), lpg=(0.6, 0.8),
      lfo1=lfo(TRI, '24'), lfo2=lfo(HUMP, '32'),
      routes=[('l1', 'Harmonics', 0.06), ('l2', 'Morph', 0.10), ('e2', 'Timbre', 0.10)],
      env2=wt(F(18), 4, sus=50)),
    P('Detuned Lead', 'Virtual Analog', 0.22, 0.30, 0.90, note=60, env1=(0.005, 0.3, 0.9, 0.25),
      env2=wt(F(4), 0.25, sus=58), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'Timbre', 0.25), ('l1', 'Pitch', VIB)]),
    P('Sync Brass', 'Virtual Analog', 0.05, 0.80, 0.70, env1=(0.04, 0.5, 0.8, 0.25),
      env2=wt(F(4), 0.6, sus=53), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'Timbre', 0.18), ('e2', 'Pitch', 0.012), ('l1', 'Pitch', VIB * 0.7)]),
    P('PWM Strings', 'Virtual Analog', 0.08, 0.35, 0.20, env1=(0.4, 1.0, 0.85, 1.4), lpg=(0.6, 0.7),
      lfo1=lfo('triangle', '12'), lfo2=lfo(TRI, '32'),
      routes=[('l1', 'Timbre', 0.14), ('l2', 'Harmonics', 0.05)]),
    P('Square Bass', 'Virtual Analog', 0.0, 0.50, 0.0, phrase='pluck', note=36,
      env1=(0.002, 0.3, 0.55, 0.08), env2=wt(F(4), 0.15), pe=(0, 0, 0.3),
      routes=[('e2', 'Timbre', 0.2), ('e2', 'Morph', 0.3)]),

    # Waveshaper: Harmonics = shaper curve, Timbre = wavefolding, Morph = waveform asymmetry.
    P('Wavefold Pluck', 'Waveshaper', 0.30, 0.15, 0.40, phrase='pluck', amp='ping', lpg=(0.45, 0.6),
      pe=(0, 0.6, 0)),
    P('Fold Bass', 'Waveshaper', 0.30, 0.12, 0.50, phrase='pluck', note=36,
      env1=(0.002, 0.35, 0.6, 0.1), env2=wt(F(4), 0.3, sus=80), routes=[('e2', 'Timbre', 0.35)]),
    P('West Coast Bell', 'Waveshaper', 0.70, 0.50, 0.30, phrase='pluck', amp='ping', lpg=(0.6, 1.0),
      lfo1=lfo(SH, '1', bi=True, retrig=True), routes=[('l1', 'Timbre', 0.15)], pe=(0, 0.3, 0)),
    P('Asym Drone', 'Waveshaper', 0.55, 0.30, 0.20, note=36, env1=(1.5, 1.0, 1.0, 2.5),
      lfo1=lfo('triangle', '256'), lfo2=lfo(HUMP, '24'),
      routes=[('l1', 'Morph', 0.30), ('l2', 'Timbre', 0.22)]),
    P('Folded Lead', 'Waveshaper', 0.20, 0.25, 0.60, note=60, env1=(0.01, 0.4, 0.85, 0.3),
      env2=wt(F(4), 0.5, sus=53), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'Timbre', 0.30), ('l1', 'Pitch', VIB)]),

    # 2-Op FM: Harmonics = frequency ratio, Timbre = modulation index, Morph = feedback.
    P('FM E-Piano', '2-Op FM', 0.52, 0.25, 0.10, phrase='pluck', env1=(0.001, 1.6, 0.2, 0.5),
      env2=wt(F(4), 0.7), routes=[('e2', 'Timbre', 0.30)], lfo1=lfo(TRI, '3'),
      lfo2=lfo(HUMP, '3/2')),
    P('FM Bass', '2-Op FM', 0.50, 0.35, 0.25, phrase='pluck', note=36, env1=(0.001, 0.4, 0.6, 0.08),
      env2=wt(F(4), 0.25, sus=80), routes=[('e2', 'Timbre', 0.35)]),
    P('FM Bell', '2-Op FM', 0.73, 0.45, 0.05, phrase='pluck', amp='ping', lpg=(0.7, 0.9), pe=(0, 0.3, 0)),
    P('Feedback Growl', '2-Op FM', 0.50, 0.40, 0.55, note=36, env1=(0.01, 0.4, 0.9, 0.2),
      lfo1=lfo(HUMP, '2', retrig=True), routes=[('l1', 'Morph', 0.20), ('l1', 'Timbre', 0.12)]),
    P('Metal Pad', '2-Op FM', 0.80, 0.25, 0.20, env1=(1.0, 1.0, 0.85, 2.0), lfo1=lfo(TRI, '32'),
      lfo2=lfo(HUMP, '12'), routes=[('l1', 'Timbre', 0.15), ('l2', 'Harmonics', 0.02)]),

    # Formant: Harmonics = formant ratio, Timbre = formant frequency, Morph = formant width.
    P('Vowel Pad', 'Formant', 0.40, 0.40, 0.55, env1=(0.8, 1.0, 0.9, 1.8), lfo1=lfo(TRI, '32'),
      lfo2=lfo('sine', '3/2'), env2=wt(F(27), sync='24'),
      routes=[('l1', 'Timbre', 0.25), ('l2', 'Pitch', VIB * 0.6), ('e2', 'Morph', 0.25)]),
    P('Talk Bass', 'Formant', 0.35, 0.30, 0.50, phrase='pluck', note=36, env1=(0.002, 0.35, 0.6, 0.1),
      env2=wt(F(4), 0.3), routes=[('e2', 'Timbre', 0.35)]),
    P('Choir Ah', 'Formant', 0.45, 0.45, 0.65, env1=(0.5, 1.0, 0.9, 1.5), lfo1=lfo('sine', '3/2'),
      lfo2=lfo(TRI, '48'), routes=[('l1', 'Pitch', VIB), ('l2', 'Timbre', 0.06)]),
    P('Formant Pluck', 'Formant', 0.30, 0.50, 0.40, phrase='pluck', amp='ping', lpg=(0.5, 0.7),
      pe=(0, 0.4, 0)),
    P('Wah Lead', 'Formant', 0.50, 0.40, 0.45, note=60, env1=(0.01, 0.4, 0.85, 0.3),
      lfo1=lfo(HUMP, '4'), lfo2=lfo('sine', '3/2'), env2type='ad', env2=(.04, .28, 0, .06),
      routes=[('l1', 'Timbre', 0.24), ('l2', 'Pitch', VIB), ('e2', 'Morph', -.25)]),

    # Additive: Harmonics = number of spectral bumps, Timbre = loudest harmonic, Morph = bump shape.
    P('Additive Organ', 'Additive', 0.30, 0.20, 0.20, env1=(0.005, 0.2, 1.0, 0.08), lfo1=lfo(HUMP, '1'),
      routes=[('l1', 'Pitch', VIB * 0.4), ('l1', 'Timbre', 0.03)]),
    P('Glass Pad', 'Additive', 0.55, 0.70, 0.60, env1=(1.5, 1.0, 0.85, 2.5), lfo1=lfo(TRI, '24'),
      env2type='ar', env2=(2.1, .3, 1, 1.6),
      routes=[('l1', 'Timbre', 0.18), ('e2', 'Harmonics', .14)]),
    P('Harmonic Sweep', 'Additive', 0.40, 0.30, 0.50, env1=(0.05, 1.0, 1.0, 1.0),
      lfo1=lfo(TRI, '32', retrig=True), routes=[('l1', 'Timbre', 0.45)]),
    P('Additive Bell', 'Additive', 0.60, 0.80, 0.90, phrase='pluck', amp='ping', lpg=(0.7, 0.8)),
    P('Hollow Lead', 'Additive', 0.15, 0.45, 0.30, note=60, env1=(0.02, 0.4, 0.85, 0.3),
      env2=wt(F(4), 0.6, sus=48), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'Timbre', 0.15), ('l1', 'Pitch', VIB)]),

    # Wavetable: Harmonics = bank, Timbre = row, Morph = column.
    P('Table Scan Pad', 'Wavetable', 0.20, 0.40, 0.30, env1=(1.0, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      lfo2=lfo(HUMP, '48'), env2=wt(F(35), 3),
      routes=[('l1', 'Morph', 0.30), ('l2', 'Timbre', 0.18), ('e2', 'Morph', 0.2)]),
    P('Digital Bass', 'Wavetable', 0.60, 0.30, 0.20, phrase='pluck', note=36, env1=(0.002, 0.35, 0.6, 0.1),
      env2=wt(F(4), 0.3), routes=[('e2', 'Morph', 0.35)]),
    P('PPG Sweep', 'Wavetable', 0.35, 0.25, 0.50, env1=(0.01, 1.5, 0.8, 1.0), env2=wt(F(4), 2.5, sus=71),
      routes=[('e2', 'Timbre', 0.45)]),
    P('Wavetable Pluck', 'Wavetable', 0.80, 0.50, 0.30, phrase='pluck', amp='ping', lpg=(0.5, 0.7),
      pe=(0, 0, 0.5)),
    P('Stepped Table', 'Wavetable', 0.45, 0.50, 0.50, env1=(0.01, 0.5, 0.9, 0.5), lfo1=lfo('s&h', '8', retrig=True),
      routes=[('l1', 'Morph', 0.30)]),

    # Chords: Harmonics = chord, Timbre = inversion/transposition, Morph = waveform.
    P('Minor 7 Pad', 'Chords', chord('m7'), 0.35, 0.30, env1=(0.8, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '48'),
      routes=[('l1', 'Morph', 0.12)]),
    P('Stab Chords', 'Chords', chord('M'), 0.40, 0.55, phrase='pluck', env1=(0.001, 0.3, 0.0, 0.2), env1type='ad',
      env2=wt(F(4), 0.2), routes=[('e2', 'Morph', 0.3)]),
    P('Organ Chords', 'Chords', chord('M7'), 0.30, 0.80, env1=(0.01, 0.2, 1.0, 0.1), lfo1=lfo(HUMP, '1'),
      routes=[('l1', 'Pitch', VIB * 0.4)]),
    P('Inversion Walk', 'Chords', chord('m9'), 0.40, 0.40, env1=(0.05, 0.5, 0.9, 0.8),
      lfo1=lfo(SH, '2'), routes=[('l1', 'Timbre', 0.25)]),
    P('Dub Chord', 'Chords', chord('m9'), 0.30, 0.25, phrase='pluck', amp='ping', lpg=(0.55, 0.4),
      pe=(0, 0, 0.3)),

    # Speech: Harmonics = formant synth -> SAM -> LPC words, Timbre = species, Morph = phoneme/word.
    P('Robot Vowels', 'Speech', 0.10, 0.45, 0.50, env1=(0.05, 0.5, 0.9, 0.5), lfo1=lfo(TRI, '8'),
      routes=[('l1', 'Morph', 0.40)]),
    P('SAM Talk', 'Speech', 0.32, 0.50, 0.40, env1=(0.01, 0.5, 0.9, 0.4), lfo1=lfo(SH, '1'),
      routes=[('l1', 'Morph', 0.30)]),
    P('Word Bank', 'Speech', 0.60, 0.50, 0.30, phrase='pluck', amp='ping', lpg=(0.6, 0.5)),
    P('Synth Choir', 'Speech', 0.15, 0.35, 0.60, env1=(0.6, 1.0, 0.9, 1.5), lfo1=lfo(HUMP, '3/2'),
      lfo2=lfo(TRI, '32'), routes=[('l1', 'Pitch', VIB), ('l2', 'Morph', 0.1)]),
    P('Speak Sequence', 'Speech', 0.85, 0.50, 0.20, env1=(0, 0.22, 0.9, 0.34), lpg=(0.6, 0.5),
      lfo1=lfo(F(117), '8', bi=False, retrig=True), lfo2=lfo(SQUARE, '4', bi=False, retrig=True),
      routes=[('l1', 'Morph', 0.5), ('l2', 'Trigger', 1.0)]),

    # Swarm: Harmonics = pitch spread, Timbre = grain density, Morph = grain length.
    P('Swarm Pad', 'Swarm', 0.30, 0.70, 0.60, env1=(1.2, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'Harmonics', 0.1)]),
    P('Super Swarm Lead', 'Swarm', 0.15, 0.90, 0.90, note=60, env1=(0.01, 0.3, 0.9, 0.3),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'Pitch', VIB)]),
    P('Grain Cloud', 'Swarm', 0.60, 0.30, 0.20, env1=(0.5, 1.0, 0.9, 1.5), lfo1=lfo(HUMP, '16'),
      routes=[('l1', 'Timbre', 0.25)]),
    P('Swarm Bass', 'Swarm', 0.05, 0.85, 0.85, phrase='pluck', note=36, env1=(0.002, 0.4, 0.6, 0.12)),
    P('Chorus Drone', 'Swarm', 0.20, 0.80, 0.70, note=36, env1=(2.0, 1.0, 1.0, 3.0),
      lfo1=lfo(TRI, '48'), lfo2=lfo(HUMP, '24'),
      routes=[('l1', 'Harmonics', 0.15), ('l2', 'Morph', 0.1)]),

    # Filtered Noise: Harmonics = LP -> BP -> HP, Timbre = clock frequency, Morph = resonance.
    P('Wind', 'Filtered Noise', 0.35, 0.50, 0.60, lfo1=lfo(HUMP, '32'),
      lfo2=lfo(TRI, '24'), env1type='ad', env1loop=True, env1=(1.5, 2.0, 0.0, 2.5),
      routes=[('l1', 'Timbre', 0.3), ('l2', 'Morph', 0.15)]),
    P('Surf', 'Filtered Noise', 0.20, 0.45, 0.40, env1=(1.0, 1.0, 1.0, 2.0), lpg=(0.0, 0.5),
      lfo1=lfo(HUMP, '48', retrig=True), routes=[('l1', 'Timbre', 0.3), ('l1', 'Level', 0.4)]),
    P('Resonant Ping', 'Filtered Noise', 0.45, 0.50, 0.95, phrase='pluck', amp='ping', lpg=(0.5, 0.6)),
    P('Breath Lead', 'Filtered Noise', 0.50, 0.50, 0.85, note=60, env1=(0.08, 0.5, 0.85, 0.4),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'Pitch', VIB)]),
    P('Noise Sweep', 'Filtered Noise', 0.10, 0.60, 0.70, env1=(0.01, 2.0, 0.8, 1.0),
      env2=wt(F(4), 2.5), routes=[('e2', 'Harmonics', 0.7)]),

    # Particle: Harmonics = frequency randomness, Timbre = density, Morph = filter type.
    P('Rain', 'Particle', 0.60, 0.30, 0.30, env1=(0.5, 1.0, 1.0, 2.0), lfo1=lfo(HUMP, '24'),
      routes=[('l1', 'Timbre', 0.12)]),
    P('Crackle Pad', 'Particle', 0.30, 0.50, 0.80, env1=(1.0, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'Morph', 0.12)]),
    P('Dust Bells', 'Particle', 0.20, 0.25, 0.90, env1=(0, 0.22, 0.9, 0.34), lpg=(0.7, 0.8), lfo1=lfo(SH, '2'),
      lfo2=lfo(SQUARE, '2', bi=False), routes=[('l1', 'Pitch', 7 / 24 * 0.5), ('l2', 'Trigger', 1.0)]),
    P('Geiger', 'Particle', 0.80, 0.10, 0.20, env1=(0.01, 0.5, 1.0, 0.5)),
    P('Particle Swell', 'Particle', 0.40, 0.05, 0.60, env1=(0.05, 1.0, 1.0, 1.5),
      env2=wt(F(18), 6, sus=50), routes=[('e2', 'Timbre', 0.6)]),

    # Inharmonic String: Harmonics = inharmonicity, Timbre = excitation brightness, Morph = decay.
    P('Plucked Steel', 'Inharm String', 0.10, 0.60, 0.60, phrase='pluck', amp='ping'),
    P('Koto', 'Inharm String', 0.31, 0.68, 0.45, phrase='pluck', amp='ping', lfo1=lfo(HUMP, '3/2'),
      routes=[('l1', 'Pitch', VIB * 0.8)]),
    P('Sitar Drone', 'Inharm String', 0.50, 0.55, 0.85, note=36, env1=(0, 0.22, 0.9, 0.34), lfo1=lfo(SQUARE, '4', bi=False),
      routes=[('l1', 'Trigger', 1.0)]),
    P('Bowed Metal', 'Inharm String', 0.70, 0.30, 0.95, env1=(0, 0.22, 0.9, 0.34), lfo1=lfo(SQUARE, '1/2', bi=False),
      lfo2=lfo(TRI, '16'), routes=[('l1', 'Trigger', 1.0), ('l2', 'Timbre', 0.15)]),
    P('Dulcimer Seq', 'Inharm String', 0.25, 0.50, 0.55, env1=(0, 0.22, 0.9, 0.34), lfo1=lfo(SQUARE, '2', bi=False),
      lfo2=lfo(SH, '1'), routes=[('l1', 'Trigger', 1.0), ('l2', 'Pitch', 5 / 24)]),

    # Modal: Harmonics = material, Timbre = brightness, Morph = decay.
    P('Marimba', 'Modal', 0.30, 0.45, 0.40, phrase='pluck', amp='ping'),
    P('Bell Tree', 'Modal', 0.80, 0.70, 0.70, phrase='pluck', amp='ping', lfo1=lfo(SH, '1', retrig=True),
      routes=[('l1', 'Timbre', 0.12)]),
    P('Glass Bowl', 'Modal', 0.60, 0.30, 0.95, amp='ping'),
    P('Kalimba', 'Modal', 0.40, 0.60, 0.30, phrase='pluck', amp='ping'),
    P('Struck Pad', 'Modal', 0.50, 0.40, 0.90, env1=(0, 0.22, 0.9, 0.34), lfo1=lfo(SQUARE, '2', bi=False),
      lfo2=lfo(SH, '2'), routes=[('l1', 'Trigger', 1.0), ('l2', 'Timbre', 0.2)]),

    # Bass Drum: Harmonics = attack/overdrive, Timbre = brightness, Morph = decay.
    P('808 Kick', 'Bass Drum', 0.30, 0.30, 0.70, phrase='drum', note=36, amp='ping'),
    P('Punch Kick', 'Bass Drum', 0.70, 0.60, 0.30, phrase='drum', note=36, amp='ping'),
    P('Sub Boom', 'Bass Drum', 0.20, 0.10, 0.95, phrase='drum', note=33, amp='ping'),
    P('Tom Kick', 'Bass Drum', 0.45, 0.50, 0.50, phrase='drum', note=43, amp='ping'),
    P('Click Kick', 'Bass Drum', 0.90, 0.90, 0.20, phrase='drum', note=36, amp='ping',
      lfo1=lfo(SH, '1/2'), routes=[('l1', 'Timbre', 0.08)]),

    # Snare: Harmonics = tone vs noise, Timbre = drum modes, Morph = decay.
    P('Tight Snare', 'Snare Drum', 0.50, 0.50, 0.30, phrase='drum', amp='ping'),
    P('Fat Snare', 'Snare Drum', 0.40, 0.30, 0.60, phrase='drum', note=45, amp='ping'),
    P('Rim', 'Snare Drum', 0.10, 0.80, 0.10, phrase='drum', note=60, amp='ping'),
    P('Noisy Clap', 'Snare Drum', 0.98, 0.51, 0.42, phrase='drum', amp='ping', out='aux',
      env2=wt(F(50), 0.048), routes=[('e2', 'Trigger', 1)]),
    P('Brush', 'Snare Drum', 0.95, 0.40, 0.70, phrase='drum', amp='ping', lfo1=lfo(SH, '1/2'),
      routes=[('l1', 'Timbre', 0.15), ('l1', 'Morph', 0.1)]),

    # Hi-Hat: Harmonics = metallic vs noise, Timbre = high-pass, Morph = decay.
    P('Closed Hat', 'Hi-Hat', 0.50, 0.60, 0.10, phrase='drum', note=60, amp='ping'),
    P('Open Hat', 'Hi-Hat', 0.50, 0.55, 0.60, phrase='drum', note=60, amp='ping'),
    # Rush raises the depth above Trigger's 50% threshold. A one-shot WT stops even in Ping.
    P('Metal Hat', 'Hi-Hat', 0.06, 0.53, 0.33, phrase='drum', note=60, amp='ping', out='aux',
      env2=wt(F(56), .43), routes=[('e2', 'Trigger', 0)]),
    P('Shaker', 'Hi-Hat', 0.96, 0.72, 0.25, phrase='drum', note=60, amp='ping',
      env2=wt(F(18), 0.09), routes=[('e2', 'Timbre', 0.23)]),
    P('Hat Groove', 'Hi-Hat', 0.50, 0.60, 0.24, note=60, env1=(0, 0.1, 0.9, 0.09),
      lfo1=lfo(F(54), '8', bi=False, retrig=True), lfo2=lfo(F(50), '8', retrig=True),
      routes=[('l1', 'Trigger', 1), ('l2', 'Morph', 0.18), ('l2', 'Timbre', 0.13)]),

    # VA + Filter: Harmonics = resonance/character, Timbre = cutoff, Morph = waveform + sub.
    P('Acid Bass', 'VA + Filter', 0.80, 0.20, 0.60, phrase='pluck', note=36, env1=(0.001, 0.3, 0.7, 0.08),
      env2=wt(F(4), 0.2), routes=[('e2', 'Timbre', 0.45)]),
    P('Fat Analog Bass', 'VA + Filter', 0.30, 0.30, 0.85, phrase='pluck', note=36,
      env1=(0.002, 0.4, 0.7, 0.1), env2=wt(F(4), 0.35, sus=71), routes=[('e2', 'Timbre', 0.35)]),
    P('Filter Sweep Pad', 'VA + Filter', 0.50, 0.30, 0.50, env1=(0.8, 1.0, 0.9, 2.0), lfo1=lfo(TRI, '32'),
      lfo2=lfo(TRI, '24'), routes=[('l1', 'Timbre', 0.30), ('l2', 'Morph', 0.05)]),
    P('Squelch Lead', 'VA + Filter', 0.65, 0.40, 0.70, note=60, env1=(0.005, 0.4, 0.85, 0.3),
      env2=wt(F(4), 0.4, sus=58), lfo1=lfo(HUMP, '3/2'),
      routes=[('e2', 'Timbre', 0.35), ('l1', 'Pitch', VIB)]),
    P('Random Filter', 'VA + Filter', 0.70, 0.40, 0.60, env1=(0.01, 0.5, 0.9, 0.4), lfo1=lfo('s&h', '4'),
      routes=[('l1', 'Timbre', 0.25)]),

    # Phase Distortion: Harmonics = distortion frequency, Timbre = amount, Morph = asymmetry.
    P('CZ Bass', 'Phase Dist', 0.30, 0.40, 0.30, phrase='pluck', note=36, env1=(0.001, 0.35, 0.6, 0.1),
      env2=wt(F(4), 0.3), routes=[('e2', 'Timbre', 0.4)]),
    P('CZ Strings', 'Phase Dist', 0.20, 0.30, 0.60, env1=(0.5, 1.0, 0.85, 1.5), lfo1=lfo(HUMP, '3/2'),
      lfo2=lfo(TRI, '24'), routes=[('l1', 'Pitch', VIB), ('l2', 'Timbre', 0.1)]),
    P('Reso Sweep', 'Phase Dist', 0.60, 0.20, 0.50, env1=(0.01, 2.0, 0.7, 1.0), env2=wt(F(4), 2, sus=71),
      routes=[('e2', 'Harmonics', 0.4)]),
    P('PD Brass', 'Phase Dist', 0.35, 0.50, 0.40, env1=(0.05, 0.5, 0.8, 0.3), env2=wt(F(4), 0.5, sus=48),
      lfo1=lfo(HUMP, '3/2'), routes=[('e2', 'Timbre', 0.25), ('l1', 'Pitch', VIB * 0.7)]),
    P('PD Bell', 'Phase Dist', 0.75, 0.60, 0.20, phrase='pluck', amp='ping', lpg=(0.7, 0.9)),

    # 6-Op FM banks: Harmonics picks one of 32 DX7 patches, Timbre = modulator level,
    # Morph = envelope stretch.
    P('Solid Bass', '6-Op FM 1', dx(0), 0.50, 0.45, phrase='pluck', note=36, env1=(0.001, 0.5, 1.0, 0.1)),
    P('Analog A', '6-Op FM 1', dx(14), 0.50, 0.50, env1=(0.01, 0.5, 1.0, 0.5), lfo1=lfo(TRI, '24'),
      routes=[('l1', 'Timbre', 0.1)]),
    P('CS 80', '6-Op FM 1', dx(16), 0.50, 0.50, env1=(0.05, 0.5, 1.0, 1.0), lfo1=lfo('sine', '3/2'),
      routes=[('l1', 'Pitch', VIB)]),
    P('Wineglass', '6-Op FM 1', dx(23), 0.50, 0.60, env1=(0.01, 0.5, 1.0, 1.5), lfo1=lfo(TRI, '32'),
      routes=[('l1', 'Timbre', 0.1)]),
    P('PPG Vol 1', '6-Op FM 1', dx(26), 0.55, 0.50, env1=(0.01, 0.5, 1.0, 0.8), env2=wt(F(4), 1.5, sus=58),
      routes=[('e2', 'Timbre', 0.2)]),
    P('DX E-Piano', '6-Op FM 2', dx(0), 0.50, 0.50, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.6),
      lfo1=lfo(TRI, '3'), routes=[('l1', 'Pitch', VIB * 0.3)]),
    P('Clavinet', '6-Op FM 2', dx(7), 0.50, 0.45, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.1)),
    P('DX Marimba', '6-Op FM 2', dx(17), 0.50, 0.50, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.5)),
    P('Tubular Bells', '6-Op FM 2', dx(22), 0.50, 0.55, phrase='pluck', env1=(0.001, 0.5, 1.0, 1.5)),
    P('DX Koto', '6-Op FM 2', dx(13), 0.50, 0.50, phrase='pluck', env1=(0.001, 0.5, 1.0, 0.5),
      lfo1=lfo(HUMP, '3/2'), routes=[('l1', 'Pitch', VIB * 0.6)]),
    P('Drawbar Organ', '6-Op FM 3', dx(1), 0.50, 0.50, env1=(0.005, 0.2, 1.0, 0.1), lfo1=lfo(HUMP, '1'),
      routes=[('l1', 'Pitch', VIB * 0.4)]),
    P('Ice Pad', '6-Op FM 3', dx(10), 0.50, 0.55, env1=(0.5, 1.0, 1.0, 2.0), lfo1=lfo('sine', '192'),
      routes=[('l1', 'Timbre', 0.1)]),
    P('DX Strings', '6-Op FM 3', dx(24), 0.50, 0.50, env1=(0.3, 1.0, 1.0, 1.5), lfo1=lfo(HUMP, '3/2'),
      routes=[('l1', 'Pitch', VIB)]),
    P('DX Brass', '6-Op FM 3', dx(29), 0.50, 0.50, env1=(0.05, 0.5, 1.0, 0.3), env2=wt(F(4), 0.6, sus=58),
      routes=[('e2', 'Timbre', 0.15)]),
    P('Vangelis Pad', '6-Op FM 3', dx(22), 0.50, 0.55, env1=(0.4, 1.0, 1.0, 2.5), lfo1=lfo('sine', '3/2'),
      lfo2=lfo(TRI, '48'), routes=[('l1', 'Pitch', VIB), ('l2', 'Timbre', 0.12)]),

    # Wave Terrain: Harmonics = terrain, Timbre = path radius, Morph = path offset.
    P('Terrain Pad', 'Wave Terrain', 0.30, 0.40, 0.50, env1=(1.0, 1.0, 0.9, 2.0), lfo1=lfo('sine', '512'),
      lfo2=lfo(HUMP, '32'), routes=[('l1', 'Morph', 0.3), ('l2', 'Timbre', 0.15)]),
    P('Orbit Lead', 'Wave Terrain', 0.60, 0.50, 0.40, note=60, env1=(0.01, 0.4, 0.85, 0.3),
      lfo1=lfo(HUMP, '4'), lfo2=lfo(HUMP, '3/2'),
      routes=[('l1', 'Timbre', 0.25), ('l2', 'Pitch', VIB)]),
    P('Terrain Bass', 'Wave Terrain', 0.20, 0.30, 0.30, phrase='pluck', note=36, env1=(0.002, 0.4, 0.6, 0.1),
      env2=wt(F(4), 0.3), routes=[('e2', 'Timbre', 0.35)]),
    P('Glitch Path', 'Wave Terrain', 0.50, 0.50, 0.50, env1=(0.01, 0.5, 0.9, 0.4), lfo1=lfo('s&h', '2'),
      lfo2=lfo('s&h', '3'), routes=[('l1', 'Harmonics', 0.3), ('l2', 'Morph', 0.25)]),
    P('Terrain Pluck', 'Wave Terrain', 0.70, 0.60, 0.40, phrase='pluck', amp='ping', lpg=(0.5, 0.7),
      pe=(0, 0.4, 0)),

    # String Machine: Harmonics = chord, Timbre = chorus/filter, Morph = registration.
    P('Solina Strings', 'String Machine', chord('OCT'), 0.60, 0.50, env1=(0.3, 1.0, 1.0, 1.5)),
    P('String Chords m7', 'String Machine', chord('m7'), 0.55, 0.45, env1=(0.4, 1.0, 1.0, 1.8)),
    P('Organ Ensemble', 'String Machine', chord('M'), 0.40, 0.85, env1=(0.01, 0.2, 1.0, 0.2), env1type='ar'),
    P('Swell Strings', 'String Machine', chord('5'), 0.30, 0.50, env1=(0.8, 1.0, 1.0, 2.0),
      env2=wt(F(18), 4, loop=True), routes=[('e2', 'Timbre', 0.4)]),
    P('Vibrato Strings', 'String Machine', chord('OCT'), 0.47, 0.26, out='split',
      env1=(0.18, 1.0, 1.0, 1.2), env2=wt(F(4), 0.86), lfo1=lfo('sine', '3/2'),
      routes=[('e2', 'Morph', 0.41), ('l1', 'Pitch', VIB * 1.3)]),

    # Chiptune needs a trigger for each arp step. Its own decay is Hit > Timbre.
    P('Chip Lead', 'Chiptune', chord('OCT'), 0.0, 0.30, note=60, env1=(0.002, 0.3, 0.8, 0.2),
      lfo1=lfo(HUMP, '1'), routes=[('l1', 'Pitch', VIB * 1.5)]),
    P('Major Arp', 'Chiptune', chord('M'), 0.09, 0.40, pe=(0, 0.6, 0),
      lfo1=lfo(F(54), '8', bi=False, retrig=True), routes=[('l1', 'Trigger', 1)]),
    P('Chip Bass', 'Chiptune', chord('OCT'), 0.0, 0.50, phrase='pluck', note=36, env1=(0.001, 0.25, 0.5, 0.05)),
    P('Chip Bell', 'Chiptune', chord('5'), 0.30, 0.20, phrase='pluck', amp='ping',
      pe=(0, 0.72, 0), env2=wt(F(7), 0.12), routes=[('e2', 'Morph', 0.51)]),
    P('Minor Arp PWM', 'Chiptune', chord('m'), 0.46, 0.30, pe=(0, 0.55, 0),
      lfo1=lfo(TRI, '8'), lfo2=lfo(F(56), '8', bi=False, retrig=True),
      routes=[('l1', 'Morph', 0.2), ('l2', 'Trigger', 1)]),
    # Second session: one more voice per model.
    P('Rubber Octave', 'Virtual Analog', 0.04, 0.22, 0.14, phrase='pluck', note=36,
      env1=(0.002, 0.19, 0.42, 0.09), env2=wt(SAW_DN, 0.055),
      routes=[('e2', 'Pitch', 0.5), ('e2', 'Timbre', 0.42)]),
    P('Folded Reeds', 'Waveshaper', 0.16, 0.12, 0.74, note=55, out='split',
      env1=(0.12, 0.3, 0.78, 0.24), lfo1=lfo(TRI, '6'), lfo2=lfo(HUMP, '3/2'),
      routes=[('l1', 'Timbre', 0.11), ('l2', 'Pitch', VIB * 0.6)]),
    P('Wire Tap', '2-Op FM', 0.27, 0.08, 0.02, phrase='pluck', note=60,
      env1type='ad', env1=(0.001, 0.22, 0, 0.04), env2=wt(SAW_DN, 0.048),
      routes=[('e2', 'Timbre', 0.78), ('e2', 'Morph', 0.37)]),
    P('Mouth Harp', 'Formant', 0.19, 0.21, 0.68, note=41,
      env1=(0.004, 0.18, 0.65, 0.09), lfo1=lfo(TRI, '3', retrig=True),
      routes=[('l1', 'Morph', -0.26), ('l1', 'Timbre', 0.19)]),
    P('Drawbar Pulse', 'Additive', 0.21, 0.34, 0.15, out='split',
      env1type='ad', env1loop=True, env1=(0.018, 0.215, 0, 0.08), lfo1=lfo(TRI, '12'),
      routes=[('e1', 'Timbre', 0.28), ('l1', 'Morph', 0.14)]),
    P('Tape Choir', 'Wavetable', 0.09, 0.24, 0.61, out='split',
      env1=(0.35, 0.9, 0.74, 1.2), lfo1=lfo(TRI, '24', x=3), lfo2=lfo('sine', '6'),
      env2=wt('triangle', sync='12'),
      routes=[('l1', 'Morph', 0.23), ('l2', 'Pitch', VIB * 0.4), ('e2', 'Timbre', .12)]),
    P('Six Nine Keys', 'Chords', chord('69'), 0.17, 0.66, phrase='pluck', note=45,
      env1=(0.006, 0.64, 0.24, 0.34), env2=wt(SAW_DN, 0.28),
      routes=[('e2', 'Morph', -0.48)]),
    P('Vowel Triplet', 'Speech', 0.22, 0.41, 0.49, lfo1=lfo(SQUARE, '3', retrig=True),
      lfo2=lfo(TRI, '8'), routes=[('l1', 'Morph', 0.24), ('l2', 'Timbre', -0.21)]),
    P('Bee Sting', 'Swarm', 0.08, 0.68, 0.32, phrase='pluck', note=55,
      env1=(0.003, 0.23, 0.15, 0.1), env2=wt(SAW_DN, 0.18),
      routes=[('e2', 'Harmonics', 0.51), ('e2', 'Morph', 0.59)]),
    P('Steam Brake', 'Filtered Noise', 0.62, 0.16, 0.74, phrase='drum', note=55,
      env1type='ad', env1=(0.035, 0.42, 0, 0.06), env2=wt(SAW_DN, 0.37),
      routes=[('e2', 'Timbre', 0.72), ('e2', 'Morph', -0.34)]),
    P('Loose Change', 'Particle', 0.72, 0.09, 0.76, phrase='pluck', note=67,
      env1=(0.002, 0.46, 0.06, 0.13), env2=wt(SAW_DN, 0.21),
      routes=[('e2', 'Timbre', 0.63)]),
    P('Palm Mute', 'Inharm String', 0.22, 0.78, 0.34, phrase='pluck', note=40,
      env1=(0, 0.12, 0.8, 0.055), env2=wt(SAW_DN, 0.038), routes=[('e2', 'Pitch', 0.024)]),
    P('Clay Pot', 'Modal', 0.12, 0.27, 0.42, phrase='drum', note=52, amp='ping',
      env2=wt(SAW_DN, 0.06), routes=[('e2', 'Pitch', 0.065)]),
    P('Dust Kick', 'Bass Drum', 0.06, 0.12, 0.21, phrase='drum', note=34, amp='ping',
      out='aux', env2=wt(SAW_DN, 0.035), routes=[('e2', 'Pitch', 0.29)]),
    P('Disco Zap', 'Snare Drum', 0.19, 0.64, 0.52, phrase='drum', note=50, amp='ping',
      out='aux', env2=wt(SAW_DN, 0.16), routes=[('e2', 'Pitch', 0.86)]),
    P('Ride Bell', 'Hi-Hat', 0.04, 0.38, 0.83, phrase='drum', note=65, amp='ping',
      out='aux', env2=wt(SAW_DN, 0.085), routes=[('e2', 'Timbre', 0.52)]),
    P('Offbeat Dub', 'VA + Filter', 0.64, 0.29, 0.28, note=36,
      env1=(0.01, 0.3, 0.87, 0.17), lfo1=lfo('triangle', '4', bi=False, retrig=True),
      lfo2=lfo(TRI, '12'), env2=wt(F(18), sync='4'),
      routes=[('l1', 'Timbre', 0.37), ('l2', 'Morph', 0.16), ('e2', 'Level', .28)]),
    P('Phase Clav', 'Phase Dist', 0.12, 0.09, 0.81, phrase='pluck', note=55,
      env1=(0.001, 0.15, 0.08, 0.07), env2=wt(SAW_DN, 0.095),
      routes=[('e2', 'Timbre', 0.69), ('e2', 'Morph', -0.44)]),
    P('Spiral Lead', '6-Op FM 1', dx(18), 0.58, 0.44, note=60,
      env1=(0.014, 0.38, 0.86, 0.23), lfo1=lfo(HUMP, '3/2'), lfo2=lfo(TRI, '12'),
      routes=[('l1', 'Pitch', VIB), ('l2', 'Timbre', 0.11)]),
    P('Velvet Vibes', '6-Op FM 2', dx(18), 0.42, 0.61, phrase='pluck', note=60,
      env1=(0.002, 1.3, 0.44, 0.8), lfo1=lfo(TRI, '2'),
      routes=[('l1', 'Timbre', 0.11), ('l1', 'Pitch', VIB * 0.44)]),
    P('Pipe Loft', '6-Op FM 3', dx(5), 0.36, 0.57, note=43,
      env1=(0.18, 0.45, 0.94, 1.1), env2=wt(SAW_DN, 0.24),
      routes=[('e2', 'Timbre', 0.22)]),
    P('Tidal Lock', 'Wave Terrain', 0.84, 0.49, 0.46, out='split',
      env1=(0.12, 0.7, 0.81, 0.9), lfo1=lfo(TRI, '6'), lfo2=lfo(HUMP, '8'),
      env2=wt('sine', sync='12'),
      routes=[('l1', 'Timbre', 0.32), ('l2', 'Morph', 0.29), ('e2', 'Harmonics', -.15)]),
    P('Disco Sus4', 'String Machine', chord('sus4'), 0.78, 0.21, phrase='pluck', note=53,
      env1=(0.014, 0.22, 0.14, 0.12), env2=wt(SAW_DN, 0.17),
      routes=[('e2', 'Morph', 0.44)]),
    P('Coin Toss', 'Chiptune', chord('5'), 0.0, 0.18, phrase='pluck', note=72,
      pe=(0, 0.68, 0), env2=wt(F(113), 0.16),
      routes=[('e2', 'Pitch', 0.5), ('e2', 'Morph', 0.43)]),
]

# ---------------------------------------------------------------------------------------
def default_macros(p):
    """Core M1–5. Both banks get a patch-specific M6 at encoding time."""
    lfo_amounts = [(f"{SRC[s]} > {d}", 0.3) for s, d, a in p.get('routes', [])
                   if s in ('l1', 'l2') and d != 'Trigger']
    env2_amounts = [(f"Env 2 > {d}", 0.3) for s, d, a in p.get('routes', []) if s == 'e2' and a != 0][:2]
    macros = [
        ('Harmonics', True, [('Harmonics', 1.0)]),
        ('Timbre', True, [('Timbre', 1.0)]),
        ('Morph', True, [('Morph', 1.0)]),
        ('Mod Depth', True, lfo_amounts or [('Hit > Timbre', 0.5)]),
        ('Envelope', True, [('Env 1 Attack', 0.3), ('Env 1 Release', 0.3)] + env2_amounts),
    ]
    # These models generate their own amplitude contours and bypass the LPG.
    model = MODELS[p['model']]
    if model in ('Inharm String', 'Modal', 'Bass Drum', 'Snare Drum', 'Hi-Hat', 'Chiptune') or model.startswith('6-Op'):
        macros[4] = ('Contour', True, [('Hit > Morph', .36)])
    for source, dest, _ in p.get('routes', []):
        if dest == 'Trigger' and source.startswith('l'):
            macros[4] = ('Clock', True, [(f'{SRC[source]} Rate', .1225)])
    return macros

def preset_values(p, ids, defaults):
    v = defaults.copy()
    def s(name, value):
        assert name in ids, name
        v[ids[name]] = float(value)
    s('Model', p['model']); s('Harmonics', p['harm']); s('Timbre', p['timbre']); s('Morph', p['morph'])
    pe = p.get('pe', (0, 0, 0))
    s('Hit > Pitch', pe[0]); s('Hit > Timbre', pe[1]); s('Hit > Morph', pe[2])
    s('Mode', 1 if p.get('amp') == 'ping' else 0)
    lpg = p.get('lpg', (0.5, 0.5)); s('Tail', lpg[0]); s('Brightness', lpg[1])
    def wave(source, shape):
        offset = 3 if source.startswith('Env') else 0
        if isinstance(shape, str):
            s(source + ' Wave', offset + CLASSIC.index(shape))
        else:
            assert 0 <= shape < 256
            s(source + ' Wave', offset + len(CLASSIC) + shape // 16)
            s(source + ' Frame', shape % 16)

    for n in (1, 2):
        env = f'Env {n}'
        key = f'env{n}'
        stage = p.get(key + 'type', 'adsr' if n == 1 else None)
        if stage:
            s(env + ' Wave', ['adsr', 'ad', 'ar'].index(stage))
            s(env + ' Loop', p.get(key + 'loop', False))
            for what, val in zip(('Attack', 'Decay', 'Sustain', 'Release'), p.get(key, (.005, .3, .8, .3))):
                s(env + ' ' + what, val)
        else:
            shape = p.get(key + 'wave', p.get(key, wt()))
            wave(env, shape['wave'])
            s(env + ' Loop', shape['loop']); s(env + ' Rate', shape['rate'])
            s(env + ' Duration', shape['dur'])
            s(env + ' Warp X', shape['x']); s(env + ' Warp Y', shape['y'])
            s(env + ' Hold', shape['sus'])
        l = p.get(f'lfo{n}', lfo())
        wave(f'LFO {n}', l['wave'])
        s(f'LFO {n} Rate', l['rate'])
        s(f'LFO {n} Warp X', l['x']); s(f'LFO {n} Warp Y', l['y'])
        s(f'LFO {n} Polarity', l['bi']); s(f'LFO {n} Retrig', l['retrig'])
    s('Env 2 > Timbre', 0)  # init patch only
    routed = set()
    for src, dest, amt in p.get('routes', []):
        assert -1 <= amt <= 1 and (src, dest) not in routed, (p['name'], src, dest)
        routed.add((src, dest))
        s(f'{SRC[src]} > {dest}', amt)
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

def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def apply_m6(base, modifiers, bounds, knob):
    """Mirror the unipolar kAdd path in PatchImpl_perf.cpp, including float clock boundaries."""
    turned = base.copy()
    for i, amount in modifiers:
        lo, hi, _ = bounds[i]
        delta = f32(f32(f32(knob * f32(amount)) * (hi - lo)) / 100)
        turned[i] = min(hi, max(lo, f32(f32(base[i]) + delta)))
    return turned


def decode_check(path, m6, ids):
    r = subprocess.run([DECODER, path], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f'firmware decoder rejected {path}: {r.stderr}')
    params, macros, typ = {}, {}, None
    modifiers = []
    for line in r.stdout.splitlines():
        f = line.split()
        if f[0] == 'type': typ = int(f[1])
        elif f[0] == 'param': params[int(f[1])] = float(f[3])
        elif f[0] == 'macro': macros[int(f[1])] = line
        elif f[0:2] == ['mod', '5']:
            modifiers.append((int(f[3]), float(f[4])))
    label, bipolar, mods = m6
    assert not bipolar and macros[5] == f'macro 5 "{label}" 0 {len(mods)}', path
    assert len(modifiers) == len(mods), path
    for (i, amount), (param, expected) in zip(modifiers, mods):
        assert i == ids[param] and -1 <= amount <= 1, (path, i, amount)
        assert f32(amount) == f32(expected), path
    return typ, params, macros, modifiers

def main():
    if not __debug__:
        sys.exit('Preset verification requires Python assertions. Disable -O and PYTHONOPTIMIZE.')
    os.makedirs(OUT, exist_ok=True); os.makedirs(AUDITION, exist_ok=True)
    tsv = os.path.join(BUILD, 'presets', 'params.tsv')
    subprocess.run([TOOL, 'dump-params', tsv], check=True, capture_output=True)
    ids, bounds, defaults = {}, {}, {}
    for line in open(tsv):
        i, name, default, low, high, stepped = line.rstrip('\n').split('\t')
        ids[name] = int(i)
        defaults[int(i)] = float(default)
        bounds[int(i)] = (float(low), float(high), int(stepped))
    nparams = len(ids)

    presets = PRESETS + showcase()
    names = [p['name'] for p in presets]
    assert len(names) == len(set(names)), 'duplicate preset names'
    assert set(names) == TARGETS.keys(), set(names) ^ TARGETS.keys()
    per_model = {}
    for p in presets: per_model[p['model']] = per_model.get(p['model'], 0) + 1
    assert all(per_model.get(m, 0) == 16 for m in range(len(MODELS))), per_model

    def build(p):
        folder = os.path.join(OUT, f"{p['model'] + 1:02d} {MODELS[p['model']]}")
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, p['name'] + '.patch')
        values = preset_values(p, ids, defaults)
        macros = p.get('macros') or default_macros(p)
        assert len(macros) == 5, path
        m6 = performance_macro(p['name'], values, ids, bounds)
        open(path, 'wb').write(encode_patch(values, nparams, macros + [m6], ids))
        typ, decoded, dmacros, modifiers = decode_check(path, m6, ids)
        assert typ == TYPE_ID and len(decoded) == nparams + 1, (path, typ, len(decoded))
        assert decoded[nparams] == VOICE_SLEEP and len(dmacros) == 8, path
        for i in range(nparams):
            lo, hi, stepped = bounds[i]
            assert lo <= decoded[i] <= hi and (not stepped or decoded[i].is_integer()), (path, i, decoded[i])
            assert f32(decoded[i]) == f32(values[i]), (path, i, decoded[i], values[i])
        return path, decoded, modifiers

    trigger_ids = [ids[f'{name} > Trigger'] for name in SRC.values()]

    def render(entries, transpose=0, manifest='render.txt'):
        lst = os.path.join(BUILD, 'presets', manifest)
        with open(lst, 'w') as f:
            for p, decoded, wav in entries:
                kv = ';'.join(f'{i}={decoded[i]!r}' for i in range(nparams))
                f.write(f"{wav}\t{p['phrase']}\t{p['note'] + transpose}\t{kv}\n")
        r = subprocess.run([TOOL, 'render', lst], capture_output=True, text=True, check=True)
        stats = {}
        for line in r.stdout.splitlines():
            if line.startswith('STAT'):
                _, wav, peak, rms, finite, asleep, dur = line.split('\t')
                stats[wav] = dict(peak=float(peak), rms=float(rms), finite=finite == '1', asleep=asleep == '1', dur=float(dur))
        for p, decoded, wav in entries:
            st = stats[wav]
            assert st['finite'] and st['peak'] > 0.005, (p['name'], transpose, st)
            if any(decoded[i] for i in trigger_ids) and not st['asleep']:
                raise ValueError((p['name'], manifest, transpose, 'Trigger still active'))
        return stats

    # Pass 1: Volume 1, measure. Pass 2: Volume set for an even level, re-encode and re-render.
    TARGET_RMS, PEAK_CAP = 0.12, 0.7
    entries = []
    for p in presets:
        path, decoded, _ = build(p)
        entries.append((p, decoded, os.path.join(AUDITION, os.path.basename(path)[:-6] + '.wav')))
    # Resonators and noise transients can peak much higher off the preview note.
    # Keep the centre phrase for loudness, but reserve headroom either side of it.
    lower = render(entries, -12)
    upper = render(entries, 12)
    s1 = render(entries)
    final = []
    patches = []
    turns = {50: [], 100: []}
    for knob in turns:
        os.makedirs(os.path.join(AUDITION, str(knob)), exist_ok=True)
    for p, decoded, wav in entries:
        st = s1[wav]
        outer_peak = max(lower[wav]['peak'], upper[wav]['peak'])
        vol = min(TARGET_RMS / max(st['rms'], 1e-4), PEAK_CAP / st['peak'], 0.85 / outer_peak, 2.0)
        p['volume'] = round(max(vol, 0.1), 3)
        path, decoded, modifiers = build(p)
        patches.append(path)
        final.append((p, decoded, wav))
        for knob, previews in turns.items():
            turned = apply_m6(decoded, modifiers, bounds, knob)
            previews.append((p, turned, os.path.join(AUDITION, str(knob), os.path.basename(wav))))
    s2 = render(final)
    rows, problems = [], []
    for p, decoded, wav in final:
        st = s2[wav]
        if not 0.02 <= st['peak'] <= 0.95:
            problems.append((p['name'], st))
        rows.append((p, st, wav))
    for knob, previews in turns.items():
        stats = render(previews, manifest=f'm6-{knob}.txt')
        for p, _, wav in previews:
            st = stats[wav]
            if not .015 <= st['peak'] <= .95 or not .012 <= st['rms'] <= .22:
                problems.append((p['name'], knob, st))
    for base, half, full in zip(final, *turns.values()):
        for a, b in ((base, half), (base, full), (half, full)):
            if filecmp.cmp(a[2], b[2], shallow=False):
                problems.append((a[0]['name'], 'identical M6 renders', a[2], b[2]))
    # Listening page.
    with open(os.path.join(BUILD, 'presets', 'index.html'), 'w') as h:
        h.write('<!doctype html><html lang=en><meta charset=utf-8><title>TRASH presets</title>'
                '<style>body{font:14px system-ui;margin:2em;max-width:1100px}h2{margin-top:1.5em}'
                'td{padding:3px 6px}button{min-width:52px;padding:6px;cursor:pointer}'
                'header{position:sticky;top:0;background:white;padding:8px 0;display:flex;gap:1em;align-items:center}'
                'audio{height:36px}</style><h1>TRASH presets</h1>'
                '<p>Choose a percentage to compare the same phrase at different M6 settings.</p>'
                '<header><audio controls aria-label="Preset preview"></audio>'
                '<output>Choose a preset</output></header>')
        cur = None
        core_names = {p['name'] for p in PRESETS}
        for p, st, wav in sorted(rows, key=lambda row: row[0]['model']):
            if p['model'] != cur:
                if cur is not None: h.write('</table>')
                cur = p['model']; h.write(f"<h2>{cur + 1:02d} {html.escape(MODELS[cur])}</h2><table>")
                h.write('<tr><th>Bank</th><th>Preset</th><th>M6</th><th>0%</th><th>50%</th><th>100%</th><th>Base</th><th>Routing</th></tr>')
            routes = ', '.join(f"{SRC[s]}&rarr;{d} {a:+.2f}" for s, d, a in p.get('routes', [])) or '&ndash;'
            bank = 'Core' if p['name'] in core_names else 'Showcase'
            name = html.escape(p['name'])
            players = ''.join(f"<td><button aria-label='{name} M6 {k}%' "
                              f"data-src='audition/{str(k) + '/' if k else ''}{name}.wav'>{k}%</button></td>"
                              for k in (0, *turns))
            h.write(f"<tr><td>{bank}</td><td><b>{name}</b></td><td>{TARGETS[p['name']][0]}</td>{players}"
                    f"<td>vol {p['volume']:.2f}, peak {st['peak']:.2f}</td><td>{routes}</td></tr>")
        h.write("""</table><script>
const player = document.querySelector('audio');
const statusLine = document.querySelector('output');
document.addEventListener('click', event => {
    const button = event.target.closest('button[data-src]');
    if (!button) return;
    player.src = button.dataset.src;
    statusLine.textContent = button.getAttribute('aria-label');
    player.play().catch(error => {
        if (error.name !== 'AbortError') statusLine.textContent = 'Could not play ' + button.dataset.src;
    });
});
</script></html>""")
    print(f"{len(rows)} presets in {OUT}")
    print(f"level: rms {min(r[1]['rms'] for r in rows):.3f}-{max(r[1]['rms'] for r in rows):.3f}, "
          f"peak {min(r[1]['peak'] for r in rows):.3f}-{max(r[1]['peak'] for r in rows):.3f}")
    if problems:
        for problem in problems: print('PROBLEM', *problem)
        sys.exit(1)
    archive = os.path.join(BUILD, 'presets', f'TRASH-{len(rows)}.zip')
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as bank:
        for path in sorted(patches):
            bank.write(path, os.path.relpath(path, os.path.dirname(OUT)))

if __name__ == '__main__':
    main()
