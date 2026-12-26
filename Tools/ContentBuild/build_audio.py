"""All sounds, synthesised from scratch, plus classes, mix, attenuation and the MetaSounds that vary them.

Waves are the raw material; what the game references are MetaSound sources (MS_*) that pick a take and detune it
slightly on every play, so bursts and footsteps do not sound like a machine.
"""
import math
import os

import unreal

import synth as s
from tac_common import *

WAVES = ROOT + '/Audio/Waves'
SOUNDS = ROOT + '/Audio'
MIX = ROOT + '/Audio/Mix'
SOURCE = os.path.join(WORK_DIR, 'audio')

# TAC_AUDIO_ONLY="Knife Case" rebuilds only the sounds whose names start with one of the words.
ONLY = os.environ.get('TAC_AUDIO_ONLY', '').split()


def wanted(name):
    return not ONLY or any(name.startswith(prefix) for prefix in ONLY)


# ----------------------------------------------------------------------------------------------------------------------
# Weapons
# ----------------------------------------------------------------------------------------------------------------------

def gunshot(rng, weight, crack, body, tail, metal=0.25, pitch=1.0):
    """weight: low end, crack: supersonic snap, body: seconds of blast, tail: seconds of yard echo."""
    snap = s.decay(s.biquad(s.noise(0.05, rng), 'high', 2600), 0.018, 0.0001)
    blast = s.sweep_low(s.decay(s.noise(body * 2.2, rng), body * 1.5, 0.0004), 9000 * pitch, 380 * pitch, body)
    punch = s.decay(s.tone(0.28, 210 * pitch, 46 * pitch, 3.2), 0.2, 0.0008)
    bark = s.decay(s.biquad(s.noise(0.16, rng), 'band', 900 * pitch, 1.1, 2.4), 0.09)
    action = s.ring([(1850 * pitch, 0.5, 0.05), (3120 * pitch, 0.35, 0.035), (4700, 0.2, 0.025)], 0.09, rng)
    yard = s.decay(s.biquad(s.biquad(s.noise(tail, rng), 'low', 1300 * pitch), 'high', 130), tail, 0.012)
    dry = s.mix((snap, 0.9 * crack), (blast, 1.5), (punch, 1.25 * weight), (bark, 0.8), (action, metal * 0.5, 0.034))
    return s.echoes(s.drive(s.mix(dry, (yard, 0.34)), 2.1), [(0.031, 0.16), (0.083, 0.12), (0.147, 0.08)])


def distant(rng, weight, tail):
    """The same shot from across the yard: no snap, a soft thud and rolling echoes."""
    thud = s.sweep_low(s.decay(s.noise(0.5, rng), 0.34, 0.006), 1500, 200, 0.2)
    boom = s.decay(s.tone(0.5, 120, 42, 2.0), 0.4, 0.008)
    roll = s.decay(s.biquad(s.noise(tail, rng), 'low', 520), tail, 0.05)
    return s.echoes(s.mix(thud, (boom, 0.7 * weight), (roll, 0.5)), [(0.19, 0.4), (0.33, 0.3), (0.52, 0.2)], 900)


def clack(rng, base, size=1.0, dull=3800):
    """Two hard parts meeting."""
    hit = s.decay(s.biquad(s.noise(0.06, rng), 'band', base * 1.4, 0.8, 2.0), 0.03 * size)
    metal = s.ring([(base, 0.6, 0.07 * size), (base * 1.63, 0.4, 0.05 * size), (base * 2.41, 0.25, 0.04 * size), (base * 3.7, 0.12, 0.02)], 0.14 * size, rng)
    return s.biquad(s.mix(hit, (metal, 0.6)), 'low', dull)


def slide(rng, seconds, low, high):
    raw = s.biquad(s.noise(seconds, rng), 'band', (low + high) / 2, 0.7, 2.0)
    return [v * math.sin(math.pi * i / len(raw)) ** 1.4 * (0.75 + 0.25 * math.sin(i * 0.05)) for i, v in enumerate(raw)]


def mag_out(rng, pitch):
    return s.mix((clack(rng, 1500 * pitch, 0.8), 0.7), (slide(rng, 0.16, 900, 2600), 0.35, 0.03), (clack(rng, 620 * pitch, 1.2, 2200), 0.5, 0.17))


def mag_in(rng, pitch):
    return s.mix((slide(rng, 0.12, 1100, 3000), 0.3), (clack(rng, 900 * pitch, 1.1), 1.0, 0.11), (clack(rng, 2100 * pitch, 0.5), 0.5, 0.135))


def charge(rng, pitch):
    return s.mix((slide(rng, 0.1, 1400, 3600), 0.45), (clack(rng, 1250 * pitch, 0.9), 0.8, 0.09), (clack(rng, 1750 * pitch, 1.1), 1.0, 0.2))


def equip(rng, pitch):
    cloth = s.adsr(s.biquad(s.noise(0.22, rng), 'band', 1600, 0.6, 1.5), 0.05, 0.12)
    return s.mix((cloth, 0.35), (clack(rng, 1100 * pitch, 0.9), 0.7, 0.14), (clack(rng, 1900 * pitch, 0.6), 0.35, 0.2))


# shot recipe, distant weight, distant tail, handling pitch
FIREARMS = {
    'Sanderling9': (dict(weight=0.55, crack=0.6, body=0.07, tail=0.5, pitch=1.18), 0.6, 1.1, 1.25),
    'Gannet50': (dict(weight=1.35, crack=0.95, body=0.14, tail=0.95, pitch=0.82), 1.2, 1.7, 0.85),
    'DunlinB3': (dict(weight=0.6, crack=0.7, body=0.065, tail=0.48, metal=0.45, pitch=1.28), 0.6, 1.1, 1.2),
    'PetrelAR': (dict(weight=0.9, crack=0.95, body=0.1, tail=0.8, pitch=1.0), 1.0, 1.5, 1.0),
    'KittiwakeRF': (dict(weight=0.7, crack=0.9, body=0.075, tail=0.6, metal=0.5, pitch=1.2), 0.9, 1.3, 1.1),
    'CormorantBR': (dict(weight=1.15, crack=1.0, body=0.13, tail=1.0, pitch=0.88), 1.2, 1.8, 0.9),
    'OspreyTR': (dict(weight=0.75, crack=0.75, body=0.085, tail=0.65, metal=0.2, pitch=0.95), 0.8, 1.3, 1.0),
    'PloverC': (dict(weight=0.4, crack=0.5, body=0.055, tail=0.38, metal=0.5, pitch=1.4), 0.5, 1.0, 1.3),
    'Turnstone50': (dict(weight=0.5, crack=0.55, body=0.06, tail=0.42, metal=0.35, pitch=1.12), 0.6, 1.0, 1.15),
    'BitternP12': (dict(weight=1.5, crack=0.55, body=0.19, tail=1.1, pitch=0.72), 1.3, 1.8, 0.8),
    'AlbatrossLR': (dict(weight=1.45, crack=1.0, body=0.2, tail=1.5, pitch=0.7), 1.5, 2.4, 0.75),
    'TernDM': (dict(weight=1.05, crack=1.0, body=0.12, tail=1.0, pitch=0.92), 1.1, 1.8, 0.95),
}


# ----------------------------------------------------------------------------------------------------------------------
# Surfaces
# ----------------------------------------------------------------------------------------------------------------------

STEP = {    # band centre, q, body pitch, body gain, grit, resonances
    'Concrete': (1500, 0.6, 105, 0.7, 0.35, None),
    'SolidMetal': (2300, 0.9, 150, 0.5, 0.15, [(412, 0.6, 0.22), (933, 0.45, 0.16), (1710, 0.3, 0.1)]),
    'SheetMetal': (2600, 0.8, 170, 0.6, 0.2, [(236, 0.9, 0.3), (517, 0.6, 0.22), (1180, 0.35, 0.14)]),
    'Wood': (820, 1.0, 132, 1.1, 0.12, [(214, 0.7, 0.09), (388, 0.4, 0.06)]),
    'Glass': (4200, 0.9, 120, 0.3, 0.7, [(3150, 0.3, 0.1), (4480, 0.25, 0.08)]),
    'Dirt': (620, 0.5, 88, 0.8, 0.55, None),
    'Water': (900, 0.5, 95, 0.4, 0.9, None),
    'Flesh': (500, 0.6, 90, 0.8, 0.1, None),
    'Rubber': (480, 0.8, 100, 0.9, 0.05, None),
    'Grate': (3000, 0.8, 190, 0.4, 0.25, [(655, 0.7, 0.26), (1322, 0.55, 0.2), (2215, 0.35, 0.14), (3480, 0.2, 0.08)]),
}


def footstep(rng, surface):
    """Heel, then toe. Grit is the scrape between them."""
    centre, q, pitch, body, grit, partials = STEP[surface]
    centre, pitch = centre * rng.uniform(0.88, 1.12), pitch * rng.uniform(0.9, 1.1)

    def contact():
        layers = [(s.decay(s.biquad(s.noise(0.09, rng), 'band', centre, q, 2.0), 0.05, 0.001), 0.8),
                  (s.decay(s.tone(0.12, pitch * 1.6, pitch, 2.0), 0.08, 0.002), body)]
        if partials:
            layers.append((s.ring(partials, 0.3, rng, 0.03), 0.4))
        return s.mix(*layers)
    scrape = s.adsr(s.biquad(s.noise(0.11, rng), 'band', centre * 1.9, 0.5, 1.5), 0.03, 0.07)
    return s.mix(contact(), (contact(), 0.6, rng.uniform(0.055, 0.08)), (scrape, grit, 0.02))


def impact(rng, surface):
    centre, q, pitch, body, grit, partials = STEP[surface]
    hit = s.decay(s.biquad(s.noise(0.09, rng), 'high', centre * 0.6), 0.04, 0.0002)
    thump = s.decay(s.tone(0.1, pitch * 3.5, pitch * 1.4, 2.5), 0.06)
    layers = [hit, (thump, body)]
    if partials:
        layers.append((s.ring([(f * 1.9, g, d * 1.2) for f, g, d in partials], 0.4, rng, 0.05), 0.55))
    if grit > 0.3:
        for _ in range(7):
            chip = s.decay(s.biquad(s.noise(0.02, rng), 'band', centre * rng.uniform(1.2, 3.0), 2.0, 2.0), 0.012)
            layers.append((chip, grit * rng.uniform(0.2, 0.6), rng.uniform(0.03, 0.22)))
    return s.mix(*layers)


# ----------------------------------------------------------------------------------------------------------------------
# Utility, objective, announcer, ambience
# ----------------------------------------------------------------------------------------------------------------------

def explosion(rng, size=1.0, tail=2.2):
    blast = s.sweep_low(s.decay(s.noise(1.1 * size, rng), 0.9 * size, 0.001), 7000, 160, 0.35 * size)
    sub = s.decay(s.tone(0.9, 95 / size, 27, 2.4), 0.8, 0.002)
    chips = [(s.decay(s.biquad(s.noise(0.04, rng), 'band', rng.uniform(900, 4200), 2.0, 2.0), 0.03), rng.uniform(0.05, 0.22), rng.uniform(0.15, 1.1)) for _ in range(26)]
    roll = s.decay(s.biquad(s.noise(tail, rng), 'low', 420), tail, 0.04)
    return s.echoes(s.drive(s.mix((blast, 1.6), (sub, 1.5), (s.mix(*chips), 0.5), (roll, 0.6)), 2.4), [(0.09, 0.2), (0.21, 0.14)])


def smoke_pop(rng):
    hiss = s.decay(s.biquad(s.noise(2.6, rng), 'band', 3200, 0.5, 1.6), 2.4, 0.06)
    return s.mix((clack(rng, 700, 1.4), 0.6), (hiss, 0.6, 0.03))


def flash_pop(rng):
    crack = s.decay(s.noise(0.5, rng), 0.12, 0.0001)
    return s.drive(s.mix((crack, 1.2), (s.decay(s.tone(0.4, 3100, 1700), 0.3), 0.4), (s.decay(s.tone(0.3, 180, 60, 3.0), 0.2), 0.8)), 2.2)


def fire_burst(rng):
    whoosh = s.sweep_low(s.decay(s.noise(1.2, rng), 1.0, 0.02), 5200, 300, 0.5)
    return s.mix((whoosh, 1.2), (clack(rng, 3600, 0.9, 9000), 0.4), (s.decay(s.tone(0.4, 130, 50), 0.4), 0.7))


def flame_loop():
    rng = s.seeded('flame')
    pops = [(s.decay(s.biquad(s.noise(0.03, rng), 'band', rng.uniform(1400, 5000), 1.5, 2.0), 0.02), rng.uniform(0.2, 0.6), rng.uniform(0.0, 4.3)) for _ in range(34)]
    return s.mix(s.biquad(s.noise(4.5, rng), 'low', 620), (s.biquad(s.noise(4.5, rng), 'band', 2600, 0.5), 0.15), *pops)


def motif(notes, voice='triangle', air=2400):
    """Short phrase: (semitones from A3, start, length, gain)."""
    layers = []
    for semitone, start, hold, gain in notes:
        f = 220.0 * 2 ** (semitone / 12)
        body = s.mix((s.tone(hold, f, shape=voice), 0.6), (s.tone(hold, f * 2.003), 0.25), (s.tone(hold, f * 0.5), 0.3))
        layers.append((s.adsr(s.decay(body, hold * 2.2, 0.006), 0.006, hold * 0.35), gain, start))
    return s.echoes(s.biquad(s.mix(*layers), 'low', air), [(0.11, 0.25), (0.23, 0.14)], 1800)


def horn(rng, freqs, seconds):
    """Ship's horn: beating reeds and breath."""
    reeds = [(s.adsr(s.biquad(s.tone(seconds, f * 0.985, f, 3.0, 'saw'), 'low', f * 5), 0.09, 0.3), 0.5) for f in freqs]
    breath = (s.adsr(s.biquad(s.noise(seconds, rng), 'band', 700, 0.5), 0.1, 0.35), 0.08)
    return s.echoes(s.mix(*reeds, breath), [(0.16, 0.3), (0.37, 0.2), (0.62, 0.12)], 1400)


def klaxon(rng):
    """Two-tone alarm: the Core is seated."""
    layers = []
    for i in range(4):
        high, low = (440, 220) if i % 2 else (587, 293)
        layers.append((s.adsr(s.mix((s.tone(0.26, high, shape='square'), 0.25), (s.tone(0.26, low), 0.6)), 0.01, 0.06), 0.8, i * 0.28))
    return s.mix(*layers)


def core_beep(rng):
    return s.mix((s.adsr(s.tone(0.11, 1318), 0.004, 0.05), 0.8), (s.adsr(s.tone(0.11, 1976), 0.004, 0.05), 0.35), (s.decay(s.tone(0.08, 180, 90), 0.06), 0.5))


def vent(rng):
    """Pressure released, then a resolved phrase: the Core is purged."""
    air = s.adsr(s.biquad(s.noise(1.0, rng), 'band', 2400, 0.5), 0.02, 0.9)
    return s.mix((air, 0.35), motif([(12, 0, 0.16, 0.8), (16, 0.12, 0.16, 0.8), (19, 0.24, 0.8, 1.0)], air=4200))


def hum(rng, seconds, base, wobble):
    """Machinery: mains hum under a pulsing hiss."""
    layers = [(s.tone(seconds, base * k, phase=k), g) for k, g in ((1, 0.5), (2, 0.35), (3, 0.16), (4, 0.1), (6, 0.05))]
    hiss = s.biquad(s.noise(seconds, rng), 'band', 900, 0.4)
    cycles = max(1, round(wobble * seconds))
    layers.append(([v * (0.5 + 0.5 * math.sin(s.TAU * cycles * i / len(hiss))) for i, v in enumerate(hiss)], 0.16))
    return s.mix(*layers)


def core_interact():
    ticks = [(clack(s.seeded('tick%d' % i), 2400, 0.4), 0.4, i * 0.3) for i in range(8)]
    return s.mix((hum(s.seeded('core'), 2.5, 120, 4), 0.7), (s.tone(2.5, 720), 0.12), *ticks)


def harbour(rng, seconds):
    """Wind over an empty quay, slow water, a far-off engine and the odd groan of steel."""
    def swell(signal, cycles, floor, phase):
        return [v * (floor + (1 - floor) * (0.5 + 0.5 * math.sin(phase + s.TAU * cycles * i / len(signal)))) for i, v in enumerate(signal)]
    wind = s.biquad(s.noise(seconds, rng), 'band', 420, 0.5)
    water = s.biquad(s.noise(seconds, rng), 'low', 190)
    layers = [(swell(wind, 3, 0.35, 0.0), 0.55), swell(water, 5, 0.3, 1.7), (s.tone(seconds, 43), 0.035), (s.tone(seconds, 86.4), 0.02)]
    for _ in range(5):
        f = rng.uniform(140, 260)
        groan = s.adsr(s.biquad(s.tone(1.6, f, f * rng.uniform(0.8, 1.25), 1.0, 'saw'), 'band', f * 3, 4.0), 0.5, 0.9)
        layers.append((groan, rng.uniform(0.02, 0.05), rng.uniform(0.5, seconds - 2.6)))
    return s.mix(*layers)


def menu_bed(rng, seconds):
    """Slow suspended chords for the front end."""
    bar = seconds / 4
    layers = [(s.biquad(s.noise(seconds * 1.06, rng), 'band', 500, 0.4), 0.05)]
    for index, chord in enumerate(([-12, -5, 2, 7], [-14, -7, 0, 5], [-9, -2, 3, 10], [-14, -7, 2, 5])):
        for note in chord:
            f = 220 * 2 ** (note / 12)
            voice = s.mix((s.tone(bar * 1.25, f), 0.5), (s.tone(bar * 1.25, f * 1.004, phase=1.0), 0.4), (s.biquad(s.tone(bar * 1.25, f, shape='saw'), 'low', 520), 0.18))
            layers.append((s.adsr(voice, bar * 0.35, bar * 0.45), 0.2, index * bar))
    return s.mix(*layers)


# ----------------------------------------------------------------------------------------------------------------------
# Assets
# ----------------------------------------------------------------------------------------------------------------------

# ----------------------------------------------------------------------------------------------------------------------
# Knife and locker
# ----------------------------------------------------------------------------------------------------------------------

def swish(rng, seconds, low, high, weight):
    """Air cut by a blade: noise whose brightness rises with the speed of the stroke."""
    rise = s.sweep_low(s.adsr(s.noise(seconds, rng), seconds * 0.4, seconds * 0.55), low, high, seconds * 0.5)
    air = s.adsr(s.biquad(s.noise(seconds, rng), 'high', 2600), seconds * 0.35, seconds * 0.5)
    body = s.adsr(s.biquad(s.noise(seconds, rng), 'band', 380 * weight, 0.8, 1.6), seconds * 0.4, seconds * 0.5)
    return s.mix((rise, 0.9), (air, 0.3), (body, 0.45 * weight))


def blade_body(rng):
    """A blade meeting a padded suit."""
    thud = s.decay(s.tone(0.14, 170, 70, 2.0), 0.1, 0.002)
    flesh = s.decay(s.biquad(s.noise(0.12, rng), 'low', 1100), 0.06)
    cloth = s.decay(s.biquad(s.noise(0.08, rng), 'band', 2400, 1.1, 1.5), 0.035)
    return s.mix((thud, 1.0), (flesh, 0.8), (cloth, 0.35))


def blade_wall(rng):
    """Steel on steel or concrete: a short ring and a scrape."""
    tip = s.ring([(3150, 0.5, 0.12), (4790, 0.35, 0.09), (6920, 0.2, 0.05)], 0.25, rng)
    return s.mix((clack(rng, 2400, 0.7, 9000), 0.8), (tip, 0.3), (slide(rng, 0.09, 1800, 5200), 0.3, 0.01))


def blade_draw(rng):
    return s.mix((slide(rng, 0.28, 2500, 7000), 0.6), (s.ring([(3520, 0.5, 0.3), (5270, 0.35, 0.22)], 0.42, rng), 0.22, 0.17), (clack(rng, 1600, 0.6), 0.35))


def unseal(rng):
    """Case opening: latch, then the seal lets go with a hiss."""
    hiss = s.adsr(s.biquad(s.noise(0.95, rng), 'band', 5200, 0.7, 2.0), 0.02, 0.75)
    return s.mix((clack(rng, 900, 1.2, 4000), 0.9), (clack(rng, 1300, 0.8, 5000), 0.6, 0.11), (hiss, 0.45, 0.16), (s.decay(s.tone(0.3, 92, 50), 0.25), 0.6))


def reveal(rng, tier):
    """Rising phrase, longer and brighter with every tier."""
    steps = [(12, 0, 0.18, 0.8), (16, 0.08, 0.34, 0.7), (19, 0.16, 0.42, 0.7), (24, 0.24, 0.7, 0.85), (28, 0.32, 1.1, 0.75)][:tier + 2]
    phrase = motif(steps, air=2600 + tier * 900)
    if tier < 3:
        return phrase
    shimmer = s.adsr(s.biquad(s.noise(1.4, rng), 'band', 7400, 1.2, 2.0), 0.3, 0.9)
    return s.mix(phrase, (horn(rng, (220, 277, 330) if tier == 3 else (220, 277, 330, 440), 1.3), 0.28, 0.24), (shimmer, 0.12 * tier, 0.2))


def coins(rng):
    clinks = [(s.ring([(f, 0.6, 0.09), (f * 2.71, 0.3, 0.05), (f * 4.1, 0.12, 0.03)], 0.16, rng), 0.6, i * 0.055) for i, f in enumerate((2900, 3420, 3120, 3700))]
    return s.mix(*clinks)


def sound_class(name):
    return ensure_asset(MIX + '/SC_Tac_' + name, unreal.SoundClass, unreal.SoundClassFactory())[0]


def write_wave(name, signal, bus, peak=0.9, loop=False):
    if not wanted(name):
        return None
    path = os.path.join(SOURCE, name + '.wav')
    s.save_wav(path, signal, peak, loop)
    asset = import_file(path, WAVES + '/SW_' + name)
    props(asset, sound_class_object=bus, looping=loop)
    save(asset)
    return asset


class MetaSounds:
    """Builds one-shot sources: random take -> random pitch -> out."""

    def __init__(self):
        self.builders = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem)
        self.editor = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem)

    @staticmethod
    def check(result, what):
        values = result if isinstance(result, tuple) else (result,)
        if unreal.MetaSoundBuilderResult.FAILED in values:
            raise RuntimeError('MetaSound: ' + what)
        kept = [v for v in values if not isinstance(v, unreal.MetaSoundBuilderResult)]
        return kept[0] if len(kept) == 1 else kept

    def build(self, name, waves, bus, semitones):
        path = SOUNDS + '/MS_' + name
        if EAL.does_asset_exist(path):
            EAL.delete_asset(path)
        check, make = self.check, self.builders
        builder, on_play, on_finished, audio_out = check(make.create_source_builder('Tac_' + name, unreal.MetaSoundOutputAudioFormat.MONO, True), 'create')

        def node(namespace, class_name, variant=''):
            return check(builder.add_node_by_class_name(unreal.MetasoundFrontendClassName(namespace, class_name, variant)), 'node %s %s' % (class_name, variant))

        def pin_in(target, pin):
            return check(builder.find_node_input_by_name(target, pin), 'input ' + pin)

        def pin_out(target, pin):
            return check(builder.find_node_output_by_name(target, pin), 'output ' + pin)

        def default(target, pin, literal):
            value = literal[0] if isinstance(literal, tuple) else literal    # (literal, data type name)
            check(builder.set_node_input_default(pin_in(target, pin), value), 'default ' + pin)

        def wire(source, target, pin):
            check(builder.connect_nodes(source, pin_in(target, pin)), 'connect ' + pin)

        pitch = node('UE', 'RandomFloat')
        default(pitch, 'Min', make.create_float_meta_sound_literal(-semitones))
        default(pitch, 'Max', make.create_float_meta_sound_literal(semitones))
        player = node('UE', 'Wave Player', 'Mono')
        wire(on_play, pitch, 'Next')
        wire(pin_out(pitch, 'Value'), player, 'Pitch Shift')
        if len(waves) > 1:
            take = node('Array', 'Random Get', 'WaveAsset:Array')
            default(take, 'In Array', make.create_object_array_meta_sound_literal(waves))
            wire(on_play, take, 'Next')
            wire(pin_out(take, 'Value'), player, 'Wave Asset')
            wire(pin_out(take, 'On Next'), player, 'Play')
        else:
            default(player, 'Wave Asset', make.create_object_meta_sound_literal(waves[0]))
            wire(on_play, player, 'Play')
        check(builder.connect_nodes(pin_out(player, 'Out Mono'), audio_out[0]), 'audio')
        check(builder.connect_nodes(pin_out(player, 'On Finished'), on_finished), 'finished')
        check(self.editor.build_to_asset(builder, 'Project Breach', 'MS_' + name, SOUNDS), 'build')
        asset = load(path)
        props(asset, sound_class_object=bus)
        save(asset)
        return asset


def build_mix():
    log('mix')
    master = sound_class('Master')
    children = [sound_class(n) for n in ('Effects', 'Interface', 'Announcer', 'Ambience')]
    master.set_editor_property('child_classes', children)
    for child in children:
        child.set_editor_property('parent_class', master)
        save(child)
    save(master)
    volume = ensure_asset(MIX + '/SMX_Tac_Volume', unreal.SoundMix, unreal.SoundMixFactory())[0]
    props(volume, duration=-1.0, fade_in_time=0.0, fade_out_time=0.0)
    save(volume)

    # Occlusion uses the visibility channel: a wall muffles a step, a railing does not matter much.
    for name, inner, falloff, low, occluded, volume_scale in (
            ('Footstep', 180, 2100, 5200, 1400, 0.62), ('Weapon', 500, 7000, 4200, 2600, 0.8),
            ('Distant', 2500, 14000, 2600, 2200, 0.9), ('Objective', 500, 4200, 6000, 2600, 0.8), ('Ambient', 350, 1500, 5000, 1800, 0.6)):
        asset = ensure_asset(MIX + '/SA_' + name, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())[0]
        settings = asset.get_editor_property('attenuation')
        props(settings, attenuate=True, spatialize=True, distance_algorithm=unreal.AttenuationDistanceModel.NATURAL_SOUND, d_b_attenuation_at_max=-48.0,
              attenuation_shape_extents=vec(inner, 0, 0), falloff_distance=falloff, attenuate_with_lpf=True, lpf_radius_min=inner, lpf_radius_max=inner + falloff,
              lpf_frequency_at_min=18000.0, lpf_frequency_at_max=low, enable_occlusion=True, occlusion_low_pass_filter_frequency=occluded,
              occlusion_volume_attenuation=volume_scale, occlusion_interpolation_time=0.12, non_spatialized_radius_start=60.0, non_spatialized_radius_end=0.0)
        asset.set_editor_property('attenuation', settings)
        save(asset)


def build():
    build_mix()
    effects, interface, announcer, ambience = [sound_class(n) for n in ('Effects', 'Interface', 'Announcer', 'Ambience')]
    meta = MetaSounds()

    def varied(name, recipe, takes=1, bus=effects, semitones=0.6, peak=0.9):
        if not wanted(name):
            return None
        waves = [write_wave('%s_%d' % (name, i + 1), recipe(s.seeded('%s%d' % (name, i))), bus, peak) for i in range(takes)]
        return meta.build(name, waves, bus, semitones)

    for name, (shot, weight, tail, pitch) in FIREARMS.items():
        log('sound ' + name)
        varied(name + '_Fire', lambda rng: gunshot(rng, **shot), 2, semitones=0.35, peak=0.95)
        varied(name + '_Distant', lambda rng: distant(rng, weight, tail), semitones=0.8, peak=0.8)
        varied(name + '_Out', lambda rng: mag_out(rng, pitch), peak=0.5)
        varied(name + '_In', lambda rng: mag_in(rng, pitch), peak=0.55)
        varied(name + '_Charge', lambda rng: charge(rng, pitch), peak=0.6)
        varied(name + '_Equip', lambda rng: equip(rng, pitch), peak=0.5)

    log('knife')
    varied('Knife_Slash', lambda rng: swish(rng, 0.24, 700, 6400, 1.0), 3, semitones=1.2, peak=0.55)
    varied('Knife_Thrust', lambda rng: swish(rng, 0.32, 400, 4200, 1.6), 2, semitones=0.8, peak=0.6)
    varied('Knife_Body', blade_body, 3, semitones=1.0, peak=0.75)
    varied('Knife_Wall', blade_wall, 3, semitones=1.4, peak=0.6)
    varied('Skua_Equip', blade_draw, peak=0.45)

    log('surfaces')
    for surface in STEP:
        varied('Step_' + surface, lambda rng: footstep(rng, surface), 4, semitones=1.0, peak=0.75)
        varied('Impact_' + surface, lambda rng: impact(rng, surface), 2, semitones=1.6, peak=0.7)

    log('utility')
    varied('Frag', explosion, peak=0.98)
    varied('Smoke_Pop', smoke_pop, peak=0.6)
    varied('Flash_Pop', flash_pop, peak=0.95)
    varied('Fire_Burst', fire_burst, peak=0.85)
    varied('Buoy_Chirp', lambda rng: motif([(24, 0, 0.07, 0.8), (31, 0.09, 0.09, 0.8)], 'sine', 7000), peak=0.4)
    varied('Bounce', lambda rng: s.mix(clack(rng, 1050), (s.decay(s.tone(0.1, 190, 120), 0.06), 0.5)), 3, semitones=1.5, peak=0.5)
    varied('Utility_Equip', lambda rng: s.mix((clack(rng, 1700, 0.6), 0.6), (slide(rng, 0.12, 1000, 2600), 0.3, 0.04)), peak=0.4)
    write_wave('Flame_Loop', s.loopable(flame_loop(), 0.5), effects, 0.6, True)

    log('combat and movement')
    varied('Hit', lambda rng: s.mix((s.decay(s.tone(0.07, 1500, 1100), 0.05), 0.8), (clack(rng, 2600, 0.4, 8000), 0.4)), bus=interface, semitones=0.2, peak=0.5)
    varied('Headshot', lambda rng: s.mix((s.ring([(2093, 0.8, 0.22), (3136, 0.6, 0.18), (5274, 0.25, 0.1)], 0.3, rng), 0.9), (clack(rng, 1800, 0.5, 9000), 0.5)), bus=interface, semitones=0.1, peak=0.6)
    varied('Elimination', lambda rng: motif([(12, 0, 0.1, 0.8), (19, 0.07, 0.22, 1.0)], air=5200), bus=interface, semitones=0.0, peak=0.5)
    varied('DryFire', lambda rng: clack(rng, 2300, 0.5), peak=0.35)
    varied('Flyby', lambda rng: s.mix((s.adsr(s.biquad(s.noise(0.16, rng), 'band', 3600, 0.9, 2.0), 0.02, 0.12), 0.8), s.decay(s.biquad(s.noise(0.03, rng), 'high', 4200), 0.012)), 3, semitones=2.0, peak=0.7)
    varied('Jump', lambda rng: s.mix((s.adsr(s.biquad(s.noise(0.18, rng), 'band', 1300, 0.6, 1.5), 0.03, 0.13), 0.5), (footstep(rng, 'Rubber'), 0.5)), 2, semitones=1.0, peak=0.4)
    varied('Land', lambda rng: s.mix((s.decay(s.tone(0.2, 130, 55, 2.0), 0.16, 0.002), 1.2), (s.decay(s.biquad(s.noise(0.14, rng), 'low', 1700), 0.1), 0.9)), 2, semitones=1.0, peak=0.7)
    varied('Death', lambda rng: s.mix(s.decay(s.tone(0.3, 110, 48, 1.6), 0.24, 0.004), (s.decay(s.biquad(s.noise(0.35, rng), 'low', 900), 0.28, 0.01), 0.8), (clack(rng, 520, 1.2, 2400), 0.35, 0.09)), 2, semitones=1.0, peak=0.7)
    varied('FlashRing', lambda rng: s.adsr(s.mix((s.tone(3.2, 5300), 0.5), (s.tone(3.2, 5317), 0.5), (s.tone(3.2, 7900), 0.15)), 0.01, 3.0), semitones=0.0, peak=0.35)

    log('objective')
    varied('Core_Beep', core_beep, semitones=0.0, peak=0.7)
    varied('Core_Detonation', lambda rng: explosion(rng, 1.9, 4.5), semitones=0.0, peak=1.0)
    write_wave('Core_Interact', s.loopable(core_interact(), 0.1), effects, 0.55, True)

    log('announcer')
    for name, recipe, peak in (
            ('RoundStart', lambda rng: horn(rng, (110, 139, 165), 1.1), 0.7),
            ('RoundWon', lambda rng: motif([(0, 0, 0.3, 0.7), (7, 0.16, 0.3, 0.8), (12, 0.32, 0.9, 1.0), (16, 0.32, 0.9, 0.6)]), 0.7),
            ('RoundLost', lambda rng: motif([(7, 0, 0.35, 0.8), (3, 0.2, 0.35, 0.8), (-5, 0.42, 1.0, 1.0)], air=1500), 0.7),
            ('CoreSeated', klaxon, 0.6), ('CorePurged', vent, 0.65),
            ('CoreDropped', lambda rng: motif([(5, 0, 0.14, 1.0), (0, 0.13, 0.3, 1.0)]), 0.5),
            ('CorePickedUp', lambda rng: motif([(0, 0, 0.14, 1.0), (5, 0.13, 0.3, 1.0)]), 0.5),
            ('TenSeconds', lambda rng: s.mix(*[(motif([(19, 0, 0.1, 1.0)], air=3600), 1.0, i * 0.22) for i in range(3)]), 0.5),
            ('Halftime', lambda rng: s.mix((horn(rng, (98, 123, 147), 0.7), 0.8), (horn(rng, (110, 139, 165), 1.2), 1.0, 0.8)), 0.7),
            ('MatchWon', lambda rng: s.mix(motif([(0, 0, 0.3, 0.7), (4, 0.18, 0.3, 0.7), (7, 0.36, 0.3, 0.8), (12, 0.54, 1.6, 1.0), (16, 0.54, 1.6, 0.7), (19, 0.54, 1.6, 0.6)], air=3400), (horn(rng, (110, 165, 220), 1.5), 0.45, 0.54)), 0.75),
            ('MatchLost', lambda rng: s.mix(motif([(3, 0, 0.5, 0.8), (0, 0.4, 0.5, 0.8), (-4, 0.8, 1.6, 1.0), (-9, 0.8, 1.6, 0.7)], air=1300), (horn(rng, (73, 87), 1.4), 0.4, 0.8)), 0.7)):
        varied('A_' + name, recipe, bus=announcer, semitones=0.0, peak=peak)

    log('interface and ambience')
    varied('UI_Click', lambda rng: s.mix((clack(rng, 1900, 0.5, 6000), 0.8), (s.decay(s.tone(0.06, 520, 390), 0.05), 0.5)), bus=interface, semitones=0.0, peak=0.4)
    varied('UI_Hover', lambda rng: s.decay(s.tone(0.04, 880, 820), 0.03, 0.002), bus=interface, semitones=0.0, peak=0.16)
    varied('UI_Purchase', lambda rng: s.mix((clack(rng, 1300, 0.9, 5000), 0.8), (clack(rng, 2100, 0.6, 7000), 0.6, 0.07)), bus=interface, semitones=0.0, peak=0.5)
    varied('UI_Denied', lambda rng: motif([(-5, 0, 0.1, 1.0), (-6, 0.1, 0.16, 1.0)], 'square', 900), bus=interface, semitones=0.0, peak=0.35)
    varied('Case_Unseal', unseal, bus=interface, semitones=0.0, peak=0.6)
    varied('Case_Tick', lambda rng: s.mix((clack(rng, 3000, 0.35, 9000), 0.8), (s.decay(s.tone(0.03, 1800, 1500), 0.015, 0.001), 0.5)), 2, bus=interface, semitones=0.4, peak=0.35)
    for tier, rarity in enumerate(('Ripple', 'Swell', 'Surge', 'Breaker', 'Maelstrom')):
        varied('Reveal_' + rarity, lambda rng: reveal(rng, tier), bus=interface, semitones=0.0, peak=0.6)
    varied('Coins', coins, bus=interface, semitones=0.3, peak=0.4)
    write_wave('Amb_Harbour', s.loopable(harbour(s.seeded('harbour'), 22.0), 2.0), ambience, 0.5, True)
    write_wave('Amb_Pumps', s.loopable(hum(s.seeded('pumps'), 6.0, 50, 1.5), 0.5), ambience, 0.5, True)
    write_wave('Amb_Transformer', s.loopable(hum(s.seeded('transformer'), 4.0, 100, 0.25), 0.4), ambience, 0.35, True)
    write_wave('Amb_Menu', s.loopable(menu_bed(s.seeded('menu'), 24.0), 1.5), ambience, 0.55, True)


if __name__ == '__main__':
    build()
