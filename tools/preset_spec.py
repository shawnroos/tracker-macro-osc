"""Model names, musical units and patch constructors shared by the TRASH banks."""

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
CLASSIC = ('sine', 'triangle', 'saw up', 'saw down', 'square', 's&h')
RATES = ['512', '384', '256', '192', '128', '96', '64', '48', '32', '24', '16', '12', '8', '6', '4', '3', '2', '3/2', '1', '3/4',
         '1/2', '3/8', '1/3', '1/4', '3/16', '1/6', '1/8', '1/12', '1/16', '1/24', '1/32', '1/48', '1/64']
def R(steps): return RATES.index(steps)
SRC = {'e1': 'Env 1', 'e2': 'Env 2', 'l1': 'LFO 1', 'l2': 'LFO 2'}
VIB = 0.15 / 24  # +/-0.15 semitone vibrato as a Pitch amount (full amount = 24 st)

def wt(wave=F(1), dur=1.0, sus=0, x=0, y=0, *, loop=False, sync=None):
    """A single wave, or a loop timed in seconds or Tracker steps."""
    return dict(wave=wave, dur=dur, sus=sus, x=x, y=y, loop=loop or sync is not None,
                rate=0 if sync is None else R(sync) + 1)

def lfo(wave=HUMP, rate='16', x=0, y=0, bi=True, retrig=False):
    return dict(wave=wave, rate=R(rate), x=x, y=y, bi=bi, retrig=retrig)

def P(name, model, harm, timbre, morph, phrase='hold', note=48, **kw):
    d = dict(name=name, model=MODELS.index(model), harm=harm, timbre=timbre, morph=morph,
             phrase=phrase, note=note)
    d.update(kw)
    return d
