"""Ten performance patches per oscillator. All waves are factory slots, never user WAVs."""
from preset_spec import F, P, SRC, chord, dx, lfo, wt

# Amp and audition articulation. Physical models and drums have their own decays.
BASS = dict(env1=(.002, .24, .63, .09), phrase='pluck', note=36)
KEYS = dict(env1=(.006, .65, .32, .38), phrase='pluck', note=53)
PICK = dict(env1type='ad', env1=(.001, .31, 0, .08), phrase='pluck', note=60)
LEAD = dict(env1=(.015, .32, .84, .23), note=60)
BED = dict(env1=(.52, 1.1, .87, 1.25))
DRONE = dict(env1=(.17, .9, .94, .8), note=36)
RHYTHM = dict(env1=(.004, .23, .78, .14))
STRIKE = dict(amp='ping', phrase='pluck')
RING = dict(amp='ping')
DRUM = dict(amp='ping', phrase='drum')


def env(seconds, wave=4, *, sustain=0, x=0, y=0, **amounts):
    return wt(F(wave), seconds, sustain, x, y), amounts


def cycle(steps, wave=18, *, uni=False, restart=False, x=0, y=0, **amounts):
    return lfo(F(wave), str(steps), x, y, not uni, restart), amounts


def clock(steps, pulses=2):
    # Factory slots 50/52/54/56/58 give 2/3/4/6/8 narrow pulses per cycle.
    return cycle(steps, {2: 50, 3: 52, 4: 54, 6: 56, 8: 58}[pulses],
                 uni=True, restart=True, trigger=1)


def performance(labels, routes, settings):
    """M1–3 name this oscillator's panel. M4 scales motion without disturbing clocks."""
    panel = zip(labels, ('Harmonics', 'Timbre', 'Morph'))
    macros = [(label, True, [(param, .5)]) for label, param in panel]
    depth = [(f'{SRC[src]} Amount {slot}', amount * .65)
             for src, slot, dest, amount in routes if dest not in ('Pitch', 'Trigger')]
    if not depth:
        depth = [(f'{SRC[src]} Amount {slot}', amount * .65)
                 for src, slot, dest, amount in routes if dest == 'Pitch']
    assert depth
    macros.append(('Motion', True, depth))
    if 'env2' in settings:
        # Scale the range to this sound: a 40 ms transient needs much finer control than a pad.
        macros.append(('Contour', True, [('Env 2 WT Duration', settings['env2']['dur'] / 12)]))
    else:
        macros.append(('Rate', True, [('LFO 1 Rate', .14)]))
    return macros


def showcase():
    patches = []

    def bank(model, *labels):
        assert len(labels) == 3
        # Rows start with the three oscillator controls in panel order. Pitch amounts
        # are semitones; other destinations use the plugin's bipolar -1..1 scale.
        def add(name, h, t, m, articulation, *motions, **overrides):
            settings = {**articulation, **overrides}
            routes = []
            lfos = 0
            for shape, amounts in motions:
                if 'dur' in shape:
                    assert 'env2' not in settings, name
                    src = 'e2'
                    settings['env2'] = shape
                else:
                    lfos += 1
                    assert lfos <= 2, name
                    src = f'l{lfos}'
                    settings[f'lfo{lfos}'] = shape
                assert 1 <= len(amounts) <= 2, name
                for slot, (dest, amount) in zip('AB', amounts.items()):
                    routes.append((src, slot, dest.title(), amount / 24 if dest == 'pitch' else amount))
            # A free-running trigger can keep re-striking after note-off in Ping mode.
            # Use Gate for sustained patterns, retaining Ping for one-shot WT bursts.
            if any(src.startswith('l') and dest == 'Trigger' for src, _, dest, _ in routes):
                settings.update(amp='gate', env1=(0, .23, .9, .26))
            patches.append(P(name, model, h, t, m, routes=routes,
                             macros=performance(labels, routes, settings), **settings))
        return add

    add = bank('Virtual Analog', 'Detune', 'Sync', 'Shape')
    add('Twin Engines', .51, .04, .65, DRONE, cycle(24, 72, harmonics=.027), cycle(6, morph=.21), out='split')
    add('Sawtooth Dive', .23, .52, .32, LEAD, env(.42, 2, timbre=.47, pitch=7), cycle('3/2', pitch=.12))
    add('Pulse Relay', .48, .71, .74, RHYTHM, cycle(8, 51, timbre=.17, morph=-.2), out='aux')
    add('Reese Underpass', .56, .08, .46, BASS, env(.4, 18, harmonics=.051, morph=.31), out='mix')
    add('Hard Reset', .02, .54, .8, PICK, env(.21, 8, timbre=.46, morph=-.63))
    add('Rising Fifth', .78, .22, .12, BED, env(3.2, 75, sustain=62, timbre=.53), cycle(16, morph=.11), out='aux')
    add('Pinwheel', .62, .48, .67, RHYTHM, cycle(6, 115, timbre=.38), cycle(8, 72, morph=.27), out='split')
    add('Rust Trumpet', .41, .33, .39, LEAD, env(.16, 18, timbre=.39, pitch=-.7), cycle('3/2', pitch=.19, morph=.05))
    add('Clockwork Sub', .5, .05, .1, RHYTHM, cycle(8, 50, uni=True, pitch=12, morph=.69), note=32)
    add('Broken VHS', .53, .62, .77, KEYS, env(.3, 84, pitch=-.52), cycle(12, 69, morph=.18), out='aux')

    add = bank('Waveshaper', 'Curve', 'Fold', 'Symmetry')
    add('Copper Gong', .93, .14, .69, STRIKE, env(.64, 6, timbre=.83, morph=-.5), lpg=(.83, .84))
    add('Paper Cone', .06, .04, .23, BASS, env(.18, 82, timbre=.69), out='aux')
    add('Mirror Cells', .5, .52, .51, BED, cycle(24, harmonics=.48), cycle(16, 72, morph=.43), out='split')
    add('Fold Ratchet', .29, .09, .76, RHYTHM, cycle(8, 99, uni=True, timbre=.78), cycle(12, morph=.17))
    add('Soft Rectifier', .96, .08, .47, KEYS, env(.52, 3, harmonics=-.46, timbre=.25))
    add('Tin Whistle', .49, .05, .56, LEAD, env(.08, 34, timbre=.26), cycle('3/2', pitch=.13), out='aux', note=72)
    add('Bent Rail', .77, .65, .06, DRONE, cycle(12, 67, timbre=.26, morph=.06), cycle(32, harmonics=.2), out='mix')
    add('Spring Toy', .11, .13, .53, PICK, env(.29, 36, pitch=4, timbre=.8))
    add('Velcro Bow', .68, .42, .88, LEAD, cycle('1/3', timbre=.11), cycle(6, 74, harmonics=.26), out='split')
    add('Neon Steps', .47, .47, .32, RHYTHM, cycle(8, 116, timbre=.43), cycle(12, 52, morph=.28), out='aux')

    add = bank('2-Op FM', 'Ratio', 'Index', 'Feedback')
    add('Hollow Log', .09, .06, .51, PICK, env(.09, 7, timbre=.66, morph=-.34), note=43)
    add('Sub Carrier', .51, .17, .5, BASS, env(.24, 5, timbre=.56), out='aux')
    add('Feedback Tide', .34, .36, .5, DRONE, cycle(32, 72, morph=.49), cycle(12, timbre=.22), out='split')
    add('Telephone Pair', .68, .54, .45, RHYTHM, cycle(8, 49, uni=True, pitch=5, timbre=-.26), note=67)
    add('Nickel Tines', .61, .14, .47, KEYS, env(.37, 9, timbre=.57, morph=.38), cycle(2, level=.09))
    add('Broken Reactor', .21, .69, .78, DRONE, cycle(8, 115, harmonics=.16), cycle(6, 71, morph=.2), out='aux')
    add('Laser Conga', .42, .28, .26, DRUM, env(.12, 3, pitch=19, timbre=.62), lpg=(.28, .88))
    add('Ratio Ladder', .5, .41, .51, RHYTHM, cycle(16, 119, harmonics=.42), cycle(4, timbre=.23), out='split')
    add('Jet Flute', .25, .12, .49, LEAD, env(.13, 19, timbre=.25), cycle('3/2', pitch=.16), note=69)
    add('Black Ice', .91, .19, .14, BED, env(3, 18, sustain=51, timbre=.37), cycle(12, morph=.12), out='mix')

    add = bank('Formant', 'Ratio', 'Formant', 'Shape')
    add('Throat Drum', .74, .17, .26, DRUM, env(.23, 3, timbre=.54, pitch=5), lpg=(.35, .53))
    add('Glass Throat', .93, .64, .71, BED, cycle(24, harmonics=-.06, timbre=.21), out='split')
    add('Didgeridoo', .18, .23, .62, DRONE, cycle(6, 68, timbre=.17), cycle(16, morph=.31), note=31)
    add('Rubber Duck', .61, .27, .24, PICK, env(.18, 19, timbre=.52, morph=.74), out='aux')
    add('Radio Choir', .5, .53, .49, RHYTHM, cycle(12, 115, timbre=.32), cycle(16, 72, harmonics=.26), out='split')
    add('Nasal Bass', .85, .13, .81, BASS, env(.37, 65, timbre=.44, harmonics=-.21), out='aux')
    add('Singing Wire', .31, .76, .17, LEAD, cycle('3/2', pitch=.18, timbre=.025), cycle(8, morph=.14))
    add('Water Mouth', .46, .27, .53, KEYS, env(.5, 35, timbre=.47, morph=-.4))
    add('Crow Call', .51, .44, .89, STRIKE, env(.34, 18, pitch=3.5, timbre=.22), out='mix', lpg=(.4, .7))
    add('Ghost Radio', .08, .67, .42, DRONE, cycle(32, 77, morph=.39), cycle(6, timbre=.12), out='aux')

    add = bank('Additive', 'Bumps', 'Centroid', 'Slope')
    add('Pipe Foot', .04, .08, .13, BASS, env(.11, 6, timbre=.56, morph=.43))
    add('Partial Rain', .86, .45, .67, RHYTHM, cycle(12, 118, timbre=.4), cycle(8, morph=.28), out='split')
    add('Tilted Choir', .41, .35, .32, BED, cycle(32, 72, harmonics=.39, morph=-.3), out='aux')
    add('Spectral Mallet', .78, .16, .49, PICK, env(.23, 6, timbre=.79, harmonics=-.64), out='mix')
    add('Odd Drawbars', .64, .26, .2, LEAD, env(.14, 4, morph=.71), cycle(2, level=.13), out='aux')
    add('Broken Prism', .51, .73, .82, STRIKE, env(.65, 83, harmonics=.48, timbre=-.57), lpg=(.71, .91))
    add('Rotor Cabinet', .22, .21, .3, RHYTHM, cycle('3/2', pitch=.11, level=.15), cycle(12, timbre=.15), out='split')
    add('Silver Thread', .13, .63, .92, LEAD, cycle(6, 73, timbre=.26), cycle('3/2', pitch=.08), note=53)
    add('Low Cathedral', .93, .12, .37, DRONE, env(4, 72, sustain=48, timbre=.43), cycle(24, morph=.25), out='mix')
    add('Celeste Dust', .49, .34, .56, KEYS, env(.43, 9, timbre=.49, morph=.41), out='aux', note=65)

    add = bank('Wavetable', 'Bank', 'Column', 'Row')
    add('Cube Diagonal', .37, .5, .5, BED, cycle(24, 72, timbre=.48, morph=-.48), cycle(32, harmonics=.3), out='split')
    add('Five Bit Funk', .72, .18, .74, BASS, env(.25, 3, timbre=.67, morph=-.54), out='aux')
    add('Row Hopper', .16, .42, .5, RHYTHM, cycle(8, 116, morph=.47), cycle(6, timbre=.33))
    add('Bitten Reed', .53, .83, .09, LEAD, env(.24, 81, morph=.66), cycle('3/2', pitch=.15), out='aux')
    add('Marble Keys', .04, .21, .81, KEYS, env(.48, 34, timbre=.65, harmonics=.35), out='mix')
    add('Diagonal Grain', .86, .5, .5, DRONE, cycle(8, 67, timbre=.49), cycle(12, 78, morph=.48), out='split')
    add('Bank Bounce', .09, .72, .41, STRIKE, env(.78, 36, harmonics=.89), lpg=(.78, .58))
    add('Pixel Crush', .66, .35, .07, PICK, env(.16, 7, morph=.9, timbre=.59), out='aux')
    add('Slow Cartridge', .51, .18, .44, BED, cycle(48, 74, harmonics=.46), cycle(16, morph=.25), out='mix')
    add('Checkerboard', .27, .5, .5, RHYTHM, cycle(8, 49, timbre=.45), cycle(8, 51, morph=.45), out='split')

    add = bank('Chords', 'Chord', 'Voicing', 'Register')
    add('Metro Ninth', chord('M9'), .19, .72, KEYS, env(.27, 4, morph=-.46), out='split')
    add('Suspended Air', chord('sus4'), .53, .4, BED, cycle(24, 72, timbre=.34), cycle(16, morph=.29))
    add('Root Cellar', chord('5'), .31, .29, BASS, env(.19, 4, morph=.56), out='aux')
    add('Minor Eleven', chord('m11'), .14, .61, BED, env(3.6, 76, sustain=72, timbre=.42), out='split', note=41)
    add('Skank Six', chord('69'), .38, .91, STRIKE, env(.09, 5, morph=-.57), lpg=(.22, .34), out='mix')
    add('Chord Stair', chord('m7'), .5, .23, RHYTHM, cycle(16, 115, timbre=.39), cycle(4, morph=.22))
    add('Fifth Lantern', chord('5'), .12, .55, PICK, env(.3, 82, morph=.39), out='split')
    add('Major Mirror', chord('M7'), .52, .42, RHYTHM, cycle(12, 49, timbre=.26), cycle(8, 74, morph=.38))
    add('Dub Return', chord('m'), .22, .12, RING, clock(8), cycle(12, 72, morph=.11), lpg=(.33, .42), out='mix')
    add('Octave Chapel', chord('OCT'), .49, .87, DRONE, cycle(32, 78, timbre=.42, morph=-.1), out='split')

    add = bank('Speech', 'Speaker', 'Vocal tract', 'Syllable')
    add('Baby Steps', .06, .64, .5, RHYTHM, cycle(8, 115, morph=.43), cycle(12, timbre=.16), note=60)
    add('Iron Monk', .23, .2, .38, DRONE, cycle(16, 72, morph=.33), cycle(6, timbre=.08), out='split')
    add('Lip Pop', .08, .27, .1, DRUM, env(.16, 2, morph=.83, pitch=9), lpg=(.22, .63))
    add('Carrier Leak', .29, .54, .71, LEAD, cycle(3, 65, timbre=.29), cycle(2, pitch=.12), out='aux')
    add('Code Reader', .53, .52, .52, RING, clock(16), cycle(32, 116, morph=.39, restart=True), pe=(.26, 0, .14))
    add('Foil Chorus', .16, .71, .58, BED, cycle(24, harmonics=.14), cycle(8, morph=.22), out='mix')
    add('Numbers Game', .69, .38, .35, RING, clock(12), cycle(24, 117, morph=.33), pe=(.54, 0, .32))
    add('Pocket Beatbox', .34, .23, .61, RING, clock(8, 4), cycle(12, 115, morph=.34), out='split', lpg=(.25, .54))
    add('Vocal Fry', .04, .14, .33, BASS, env(.27, 69, timbre=.44, morph=.45))
    add('Air Traffic', .94, .66, .65, STRIKE, cycle(16, 72, morph=.28), pe=(.64, 0, -.24), out='mix')

    add = bank('Swarm', 'Spread', 'Density', 'Grain size')
    add('Frozen Bees', .88, .21, .83, BED, cycle(32, timbre=.14), cycle(12, 75, morph=.13), out='split')
    add('Super Fifth', .13, .72, .96, RHYTHM, cycle(8, 49, uni=True, pitch=7, harmonics=.21), out='aux')
    add('Fireflies', .68, .47, .14, LEAD, cycle(12, 68, timbre=.36), cycle(8, morph=.13), note=67)
    add('Swarm Implode', .03, .88, .73, KEYS, env(.56, 2, harmonics=.86, morph=-.58), out='mix')
    add('Saw Rip', .07, .9, .91, BASS, env(.1, 7, harmonics=.54, pitch=1.2), out='split')
    add('Scatter Kick', .16, .46, .57, DRUM, env(.11, 5, pitch=22, timbre=.47), note=33, lpg=(.43, .42))
    add('Drone Tunnel', .47, .37, .93, DRONE, cycle(32, 72, harmonics=.4), cycle(16, timbre=.26), out='aux')
    add('Pollen Burst', .82, .61, .25, STRIKE, env(.38, 35, morph=.69), lpg=(.55, .88), out='split')
    add('Torn Ensemble', .24, .79, .68, BED, cycle(6, 19, harmonics=.22), cycle(8, 70, morph=.25))
    add('Flock Signal', .44, .56, .46, RHYTHM, cycle(8, 52, timbre=.33), cycle(12, 115, harmonics=.41), out='mix')

    add = bank('Filtered Noise', 'Mode', 'Clock', 'Resonance')
    add('Dust Vinyl', .04, .12, .09, DRONE, cycle(16, 72, timbre=.08), cycle(4, 21, level=-.13))
    add('Split Pipes', .75, .86, .91, LEAD, cycle(6, 72, timbre=.13), cycle(2, pitch=.11), out='aux')
    add('Snorkel', .13, .18, .79, KEYS, env(.46, 35, harmonics=.68, timbre=.58), out='split')
    add('Coded Static', .68, .42, .36, RHYTHM, cycle(8, 54, level=.45), cycle(12, 116, timbre=.37))
    add('Tape Hiss Hat', .97, .89, .04, DRUM, env(.08, 5, timbre=-.36), lpg=(.09, .95), note=72)
    add('Deep Sonar', .49, .91, .98, RING, clock(16), cycle(24, 72, harmonics=.28), out='aux', lpg=(.61, .78))
    add('Blown Bottle', .37, .68, .86, PICK, env(.18, 20, morph=-.21, pitch=-.8), out='mix')
    add('Arctic Chord', .65, .79, .94, BED, cycle(24, 74, harmonics=.18), cycle(12, morph=.04), out='split')
    add('Steam Train', .95, .63, .44, RING, clock(8, 4), cycle(8, 49, timbre=.23), lpg=(.21, .76))
    add('Dustfall', .26, .07, .54, STRIKE, env(.65, 1, timbre=.87, morph=.35), lpg=(.7, .6), out='aux')

    add = bank('Particle', 'Spread', 'Density', 'Diffuse')
    add('Glass Orchard', .76, .55, .96, BED, cycle(32, 72, harmonics=.21), cycle(8, timbre=.27))
    add('Match Strike', .23, .25, .47, DRUM, env(.18, 6, timbre=.7, morph=-.43), lpg=(.32, .87))
    add('Salt Flats', .92, .65, .04, DRONE, cycle(24, 72, timbre=.32), out='split')
    add('Chime Grid', .34, .4, .92, RHYTHM, cycle(8, 54, timbre=.36), cycle(16, 115, harmonics=.31))
    add('Dry Gravel', .69, .66, .52, STRIKE, env(.26, 5, timbre=.32), out='main', lpg=(.39, .72))
    add('Standing Wave', .02, .78, .94, LEAD, cycle(8, 19, morph=.05), cycle(2, pitch=.12))
    add('Loose Rivets', .84, .29, .71, KEYS, env(.5, 83, timbre=.62, harmonics=-.72), out='mix')
    add('Cave Drips', .52, .31, .88, RING, clock(12, 3), cycle(16, 72, harmonics=.31), lpg=(.65, .7))
    add('Disperse', .05, .84, .08, BED, env(3, 72, sustain=51, harmonics=.91, morph=.86), out='split')
    add('Rain Stick', .39, .36, .25, RHYTHM, cycle(8, 76, timbre=.35), cycle(12, morph=.21), out='mix')

    add = bank('Inharm String', 'Structure', 'Exciter', 'Damping')
    add('Gut Bass', .03, .52, .49, STRIKE, env(.095, 6, pitch=.84, timbre=.33), note=36)
    add('Glass Bridge', .86, .81, .82, STRIKE, env(.84, 2, harmonics=-.44), out='mix', note=60)
    add('Banjo Roll', .21, .71, .37, RING, clock(8, 6), cycle(8, 51, uni=True, pitch=7, timbre=.22))
    add('Guzheng Bend', .38, .68, .76, STRIKE, env(.37, 22, pitch=2, morph=.15), note=55)
    add('Scrape Track', .94, .31, .43, RING, clock(4, 6), cycle(12, 67, timbre=.28), out='split')
    add('Nylon Steps', .14, .46, .58, RING, clock(8, 4), cycle(8, 115, uni=True, pitch=12, timbre=.35))
    add('Telephone Wire', .78, .42, .91, RING, env(2.3, 1, harmonics=-.65, pitch=-3), cycle(2, pitch=.12))
    add('Plectrum Mic', .09, .89, .31, STRIKE, env(.19, 8, pitch=-.34, morph=.4), out='split')
    add('Hammer On', .28, .64, .72, STRIKE, env(.16, 113, pitch=5, timbre=-.29))
    add('Frozen Zither', .58, .59, .94, RING, clock(12, 3), cycle(16, 72, harmonics=.33), note=65)

    add = bank('Modal', 'Material', 'Brightness', 'Damping')
    add('Stone Block', .04, .82, .11, DRUM, env(.07, 4, pitch=2, timbre=-.16), note=55)
    add('Ice Cathedral', .91, .49, .98, RING, env(2, 18, harmonics=-.35), cycle(4, pitch=.07))
    add('Mallet Roll', .27, .47, .62, RING, clock(8, 8), cycle(12, 72, timbre=.36), note=60)
    add('Bowed Plate', .73, .32, .86, RING, clock(2, 8), cycle(16, 72, timbre=.28, harmonics=.21))
    add('Copper Pan', .52, .84, .41, STRIKE, env(.15, 6, pitch=1.7, harmonics=.35), out='mix')
    add('Clapper Mic', .19, .91, .27, STRIKE, env(.12, 7, morph=.32), out='split', note=67)
    add('Gamelan Pair', .81, .68, .74, RING, clock(8, 4), cycle(8, 49, uni=True, pitch=7, harmonics=-.4))
    add('Rubber Bowl', .39, .53, .57, STRIKE, env(.47, 35, pitch=-3, timbre=.44))
    add('Temple Floor', .64, .27, .89, RING, env(1.3, 3, harmonics=.28), note=33)
    add('Wind Chime Run', .88, .78, .8, RING, clock(12, 6), cycle(12, 116, uni=True, pitch=12, timbre=-.45), note=60)

    add = bank('Bass Drum', 'Drive', 'Tone', 'Decay')
    add('Warehouse', .98, .56, .65, DRUM, env(.14, 6, pitch=9, timbre=.41), note=32)
    add('Felt Beater', .13, .04, .41, DRUM, env(.032, 8, timbre=.61, pitch=4), note=35, out='aux')
    add('Rubber Floor', .52, .31, .55, DRUM, env(.25, 82, pitch=11, harmonics=-.38), out='mix', note=37)
    add('Gabber Tooth', 1, .92, .48, DRUM, env(.19, 3, pitch=16, timbre=-.28), note=34, out='aux')
    add('Sub Lift', .02, .16, .86, DRUM, env(.31, 2, pitch=-7, timbre=.23), note=36)
    add('Kettle Drum', .37, .43, .68, DRUM, env(.17, 18, pitch=-2.6), out='split', note=46)
    add('Plywood Kick', .66, .82, .08, DRUM, env(.051, 2, pitch=8, morph=.24), note=40)
    add('Disco Octaves', .2, .36, .39, RING, clock(8), cycle(8, 113, uni=True, pitch=12, timbre=.38), note=34, out='aux')
    add('Triplet Toms', .41, .49, .32, RING, clock(8, 3), cycle(8, 115, uni=True, pitch=7, timbre=-.35), note=41)
    add('Quake Tail', .81, .11, .92, DRUM, env(.68, 1, pitch=4, harmonics=-.73), note=31, out='mix')

    add = bank('Snare Drum', 'Snares', 'Tone', 'Decay')
    add('Skin Tight', .02, .2, .22, DRUM, env(.07, 4, pitch=5, timbre=.51), note=54)
    add('Wire Slice', .99, .96, .12, DRUM, env(.082, 2, harmonics=-.48), out='aux', note=60)
    add('Reverse Skin', .24, .33, .75, DRUM, env(.38, 1, pitch=-8, harmonics=.57), note=42)
    add('Arena Tail', .77, .68, .92, DRUM, env(.3, 5, timbre=-.48), out='split')
    add('Tape Snare', .69, .14, .44, DRUM, env(.14, 5, pitch=3, timbre=.6), out='mix', note=40)
    add('March Roll', .55, .77, .19, RING, clock(8, 8), cycle(8, 49, harmonics=.27, timbre=.18), note=52)
    add('Brush Shuffle', .95, .27, .35, RING, clock(8, 6), cycle(8, 115, morph=.24, timbre=.19), out='aux')
    add('Stacked Clap', .9, .78, .48, DRUM, env(.094, 51, trigger=1, timbre=-.36), out='mix')
    add('Electro Tom', .04, .68, .54, DRUM, env(.26, 3, pitch=12, morph=-.34), out='aux', note=41)
    add('Wire Bloom', .93, .54, .66, DRUM, env(.22, 1, harmonics=-.91, pitch=1.8), note=53)

    add = bank('Hi-Hat', 'Noise', 'Colour', 'Decay')
    add('Tea Tin', .01, .16, .26, DRUM, env(.12, 2, pitch=-4, timbre=.56), note=58)
    add('Sand Spray', .98, .68, .49, DRUM, env(.24, 3, timbre=.31), note=66, out='aux')
    add('Choke Chain', .43, .91, .06, DRUM, env(.043, 4, harmonics=-.38), note=72, out='mix')
    add('Trash Can', .12, .26, .92, DRUM, env(.38, 3, pitch=5, timbre=.52), note=37, out='split')
    add('Sixes', .69, .62, .22, RING, clock(8, 6), cycle(8, 51, timbre=.3, morph=.15), note=64)
    add('Open Close', .34, .6, .33, RING, clock(8, 4), cycle(8, 50, morph=.32, harmonics=.29), note=60, out='aux')
    add('Rust Tambourine', .24, .76, .39, DRUM, env(.14, 52, trigger=1), cycle(1, pitch=.83), note=69, out='split')
    add('Foil Ribbon', .76, .13, .76, DRUM, env(.53, 18, timbre=.76, harmonics=-.62), out='aux')
    add('China Splash', .06, .93, .86, DRUM, env(.25, 4, pitch=7, harmonics=.62), note=52)
    add('Skip Tick', .86, .79, .08, RING, clock(12, 8), cycle(8, 115, timbre=.2, pitch=3), note=67, out='mix')

    add = bank('VA + Filter', 'Resonance', 'Cutoff', 'Shape')
    add('Basement Sub', .09, .14, .02, BASS, env(.18, 6, timbre=.29, pitch=.36))
    add('Highpass Funk', .53, .27, .41, KEYS, env(.24, 3, timbre=.44, morph=.31), out='aux')
    add('Acid Bubbles', .88, .15, .61, RHYTHM, cycle(8, 35, uni=True, timbre=.56), cycle(12, morph=.29), note=38)
    add('Split Spectrum', .39, .36, .54, BED, cycle(16, 72, timbre=.28), cycle(24, morph=.41), out='split')
    add('Reso Mallet', .99, .17, .29, PICK, env(.14, 4, timbre=.13, harmonics=-.22))
    add('Sirens', .75, .42, .81, LEAD, cycle(6, 72, timbre=.24, pitch=1.1), cycle(8, harmonics=.2), out='mix')
    add('Gate Runner', .31, .12, .93, RHYTHM, cycle(8, 54, uni=True, timbre=.39), cycle(12, 115, morph=-.06), note=41)
    add('Thin Air', .22, .42, .71, BED, env(2.7, 71, sustain=54, timbre=-.26), cycle(8, morph=.19), out='aux')
    add('Brass Knuckle', .61, .19, .08, STRIKE, env(.21, 18, timbre=.47, morph=.23), lpg=(.41, .57))
    add('Vowel Sweep', .79, .24, .54, DRONE, cycle(12, 74, timbre=.17), cycle(16, 72, morph=.42), out='split')

    add = bank('Phase Dist', 'Ratio', 'Depth', 'Skew')
    add('Resin Bass', .07, .12, .89, BASS, env(.21, 4, timbre=.63, morph=-.51), out='aux')
    add('Phase Mirror', .46, .51, .51, BED, cycle(24, 72, morph=.47), cycle(16, timbre=.33), out='split')
    add('Rubber Band', .22, .19, .42, STRIKE, env(.37, 35, pitch=2, timbre=.67), lpg=(.5, .69))
    add('Phase Ladder', .52, .61, .74, RHYTHM, cycle(16, 116, harmonics=.45), cycle(6, 67, morph=.22), out='mix')
    add('Skewed Keys', .34, .12, .15, KEYS, env(.31, 65, morph=.78, timbre=.28))
    add('Sandpaper', .89, .8, .91, DRONE, cycle(12, 72, timbre=.18), cycle(8, morph=.08), out='aux')
    add('Harp Glass', .68, .08, .62, PICK, env(.28, 8, timbre=.78), out='split', note=67)
    add('Tunnel Pulse', .16, .47, .45, RHYTHM, cycle(8, 51, morph=.41), cycle(12, 18, timbre=.32), out='aux')
    add('Reed Solo', .29, .25, .72, LEAD, env(.13, 6, pitch=-1.4), cycle('3/2', pitch=.14, morph=.06))
    add('Cloud Divider', .57, .22, .82, BED, env(3.6, 73, sustain=55, timbre=.61), cycle(12, morph=.16), out='mix')

    # Harmonics selects a named ROM voice. Leave it alone during each strike.
    add = bank('6-Op FM 1', 'Program', 'Brightness', 'Envelope')
    add('Moog Knock', dx(1), .36, .38, BASS, env(.21, 5, timbre=.44))
    add('Tape Leader', dx(2), .63, .47, LEAD, cycle('3/2', pitch=.16), env(.19, 3, timbre=-.38))
    add('Bass Guitar', dx(7), .48, .53, BASS, env(.078, 6, timbre=.35, pitch=.44))
    add('Resonant Veil', dx(9), .42, .67, BED, cycle(16, 72, timbre=.24), cycle(6, pitch=.08))
    add('Perc Lab', dx(11), .74, .37, RING, clock(8, 3), cycle(8, 115, timbre=.24))
    add('Chrome Stab', dx(12), .28, .44, KEYS, env(.39, 65, timbre=.56))
    add('Ring Receiver', dx(21), .61, .64, KEYS, env(.64, 83, timbre=-.41), note=65)
    add('Fairlight Air', dx(25), .39, .58, BED, env(2.4, 18, sustain=48, timbre=.36))
    add('Wire Vocoder', dx(29), .49, .56, RHYTHM, cycle(8, 115, timbre=.36), cycle(6, 72, morph=.12))
    add('Bounce Bass', dx(31), .59, .32, RING, clock(8, 4), cycle(8, 50, uni=True, pitch=12, timbre=.29), note=36)

    add = bank('6-Op FM 2', 'Program', 'Brightness', 'Envelope')
    add('Winter Keys', dx(2), .34, .64, KEYS, env(.57, 4, timbre=.31), cycle(2, pitch=.07))
    add('Stage Grand', dx(9), .47, .54, KEYS, env(.27, 6, timbre=.17))
    add('Gut Guitar', dx(11), .39, .48, KEYS, env(.072, 7, timbre=.43, pitch=.29), note=45)
    add('Bend Sitar', dx(12), .57, .62, KEYS, env(.36, 19, pitch=2, timbre=.27))
    add('Baroque Loop', dx(14), .52, .39, RING, clock(8, 4), cycle(8, 115, uni=True, pitch=12, timbre=.28))
    add('Glockenspiel', dx(19), .64, .67, KEYS, env(.63, 7, timbre=.32), note=69)
    add('Opera Gong', dx(23), .39, .75, RING, env(1.6, 2, timbre=.38, pitch=1.3), note=38)
    add('Timpani', dx(24), .62, .48, DRUM, env(.22, 4, pitch=2.8, timbre=.31), note=41)
    add('Wood Samba', dx(27), .63, .36, RING, clock(8, 6), cycle(8, 51, timbre=.3, pitch=2))
    add('Syndrum Dive', dx(30), .75, .42, DRUM, env(.29, 3, pitch=17, timbre=-.39), note=55)

    add = bank('6-Op FM 3', 'Program', 'Brightness', 'Envelope')
    add('Click Organ', dx(0), .6, .47, RHYTHM, env(.08, 6, timbre=.32), cycle(2, pitch=.11))
    add('Garage Organ', dx(3), .44, .48, KEYS, cycle('3/2', pitch=.13, timbre=.14))
    add('Pipe Shadows', dx(7), .29, .62, DRONE, cycle(24, 72, timbre=.26))
    add('Soundtrack', dx(9), .32, .57, BED, env(3, 73, sustain=54, timbre=.46))
    add('Soft Touch', dx(13), .43, .49, KEYS, env(.47, 18, timbre=.32))
    add('Planet Drift', dx(14), .52, .66, BED, cycle(32, 72, timbre=.28), cycle(12, pitch=.09))
    add('Mallet Poly', dx(17), .61, .37, RING, clock(12, 6), cycle(8, 115, timbre=.32))
    add('Boron Glass', dx(21), .74, .68, LEAD, cycle(8, timbre=.21), cycle('3/2', pitch=.16))
    add('Pit Orchestra', dx(28), .54, .43, KEYS, env(.33, 3, timbre=.38), note=43)
    add('Mute Trumpet', dx(31), .35, .46, LEAD, env(.19, 18, timbre=.53, pitch=-.65),
        cycle('3/2', pitch=.13), env1=(.001, .32, .84, .23))

    add = bank('Wave Terrain', 'Terrain', 'Radius', 'Offset')
    add('Polar Crossing', .03, .62, .5, BED, cycle(24, 72, morph=.49), cycle(16, timbre=.34), out='split')
    add('Deep Crater', .18, .13, .89, BASS, env(.27, 5, timbre=.75, morph=-.53), out='aux')
    add('Cartographer', .49, .73, .34, RHYTHM, cycle(16, 118, harmonics=.47), cycle(8, 72, morph=.31))
    add('Orbit Bounce', .71, .14, .23, STRIKE, env(.61, 35, timbre=.83, morph=.64), out='mix', lpg=(.64, .71))
    add('Fault Line', .88, .81, .74, DRONE, cycle(12, 67, morph=.24), cycle(6, harmonics=.11), out='split')
    add('Orbit Flute', .37, .09, .54, LEAD, env(.16, 18, timbre=.58), cycle('3/2', pitch=.12), out='aux')
    add('Valley Steps', .62, .52, .47, RHYTHM, cycle(8, 116, timbre=.42), cycle(12, 115, morph=.41), out='split')
    add('Meteor Trail', .92, .32, .16, KEYS, env(.47, 2, morph=.73, harmonics=-.56))
    add('Antipodes', .27, .5, .5, BED, cycle(16, 72, timbre=.48, morph=-.48), out='aux')
    add('Terrain Tick', .57, .21, .81, DRUM, env(.13, 7, timbre=.78, pitch=14), lpg=(.21, .74), out='mix')

    add = bank('String Machine', 'Chord', 'Filter', 'Register')
    add('Cinema Ninth', chord('M9'), .39, .19, BED, env(3.3, 72, sustain=53, timbre=.39), out='split', note=43)
    add('Cello Fifths', chord('5'), .22, .08, DRONE, cycle(16, 72, timbre=.12), cycle(4, pitch=.08), out='split')
    add('Bright Coupler', chord('OCT'), .92, .87, KEYS, env(.29, 4, morph=-.62), out='mix')
    add('Pizzicato m9', chord('m9'), .28, .37, PICK, env(.23, 5, timbre=.62, morph=.38), note=45, out='split')
    add('Session Six', chord('69'), .57, .68, RHYTHM, cycle(8, 51, timbre=.23), cycle(12, morph=.25))
    add('Sustain Pedal', chord('sus4'), .41, .91, BED, cycle(24, timbre=.26, morph=-.08), out='split')
    add('Minor Tremolo', chord('m'), .61, .43, RHYTHM, cycle(2, level=.29), cycle(16, 72, morph=.36), out='mix')
    add('Pump Organ', chord('M7'), .31, .78, KEYS, env(.53, 68, timbre=.27), cycle(3, pitch=.09), out='split')
    add('Eleven Voices', chord('m11'), .54, .51, BED, cycle(32, 72, morph=.46), cycle(12, timbre=.21), out='split', note=41)
    add('Resin Cut', chord('M'), .16, .24, STRIKE, env(.27, 18, timbre=.68), lpg=(.37, .66), out='aux')

    # A rising edge advances this model's arpeggiator. Plaits Env > Timbre
    # controls its internal pluck length, not PWM (which is Morph).
    add = bank('Chiptune', 'Chord', 'Pattern', 'Pulse')
    add('Dungeon Run', chord('m7'), .09, .38, RHYTHM, clock(8, 8), cycle(16, morph=.22), pe=(0, .67, 0))
    add('Two Player', chord('5'), .31, .57, RHYTHM, clock(8, 4), cycle(8, 51, morph=.34), out='split', pe=(0, .54, 0))
    add('Save Point', chord('M9'), .44, .18, RHYTHM, clock(12, 6), cycle(8, 72, morph=.14), pe=(0, .4, 0))
    add('Laser Drop', chord('OCT'), .02, .72, PICK, env(.26, 2, pitch=19, morph=-.63), pe=(0, .78, 0))
    add('Boss Clock', chord('m'), .68, .41, RHYTHM, clock(8, 6), cycle(8, 115, morph=.38), note=36, out='mix', pe=(0, .63, 0))
    add('Jewel Cascade', chord('69'), .38, .24, RHYTHM, clock(4, 8), cycle(12, morph=.21), pe=(0, .83, 0))
    add('Bonus Round', chord('sus4'), .93, .51, RHYTHM, clock(8, 4), cycle(12, 72, morph=.41), pe=(0, .44, 0))
    add('Bit Fanfare', chord('M'), .13, .36, RHYTHM, clock(12, 3), cycle(6, 72, morph=.32), out='split', pe=(0, .32, 0))
    add('Ghost Ship', chord('m9'), .56, .21, RHYTHM, clock(16, 6), cycle(24, 72, morph=.17), out='mix', pe=(0, .46, 0))
    add('Chip Triplet', chord('M7'), .73, .64, RHYTHM, clock(4, 3), cycle(8, 115, morph=.29), pe=(0, .73, 0))
    return patches
