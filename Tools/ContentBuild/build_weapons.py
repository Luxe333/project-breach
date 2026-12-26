"""Meshes and icons of everything that can be held: firearms, thrown utility, the Breach Core and worn gear icons.

Design language ("Saltworks"): weapons look like maintained port machinery. Slab receivers with cut corners, exposed
fasteners, round ports and one painted accent per weapon. Nothing here is modelled after a real or fictional product.

Frame: +X muzzle, +Y right, +Z up, centimetres. The origin is the centre of the palm of the right hand; the trigger
finger rests near (6, 0, 2.5) and the left hand supports the fore-end around (33, -4, 0).

MODELS[name]() returns a Model. build_data.py reads muzzle, ejection and hand offsets from `models.json`, written here.
"""
import json
import os

import unreal

from tac_common import *

MESHES = ROOT + '/Art/Weapons'
ICONS = ROOT + '/UI/Icons'
INSTANCES = ROOT + '/Art/Materials/Instances/MI_'

BODY, METAL, ACCENT, DARK, OPTIC = range(5)


class Model:
    def __init__(self, paint, accent, muzzle=(0, 0, 0), ejection=(0, 0, 0), support=(0, 0, 0)):
        """support: where the left palm touches the fore-end. Zero keeps the hand of the idle clip."""
        self.body = Builder()
        self.magazine = None
        self.paint = paint
        self.accent = accent
        self.muzzle = muzzle
        self.ejection = ejection
        self.support = support

    def mag(self):
        self.magazine = Builder()
        return self.magazine


# ----------------------------------------------------------------------------------------------------------------------
# Parts
# ----------------------------------------------------------------------------------------------------------------------

def grip(b, top=4.6, width=3.1, length=10.6, rake=2.4, material=DARK):
    """Pistol grip with a flared heel."""
    low = top - length
    b.profile([(-2.5, top), (3.1, top), (2.5, top - 4.0), (2.7 - rake, low + 1.0), (2.0 - rake, low), (-3.2 - rake, low + 0.4),
               (-3.3 - rake * 0.6, low + 3.2), (-2.6, top - 3.4)], width, material, bevel=0.45)


def trigger(b, x=5.6, top=4.6, reach=5.6, depth=3.5):
    """Guard made of one bent strap plus the blade."""
    front, low = x + reach * 0.75, top - depth
    b.box((x - reach * 0.45, -0.45, low - 0.35), (front, 0.45, low), METAL, 0.1)
    b.profile([(front - 0.5, low - 0.35), (front, low - 0.35), (front + 0.9, top), (front + 0.3, top)], 0.9, METAL, bevel=0.1)
    b.profile([(x, top), (x + 0.75, top), (x + 0.45, top - 2.3), (x - 0.05, top - 2.4)], 0.6, ACCENT, bevel=0.08)


def bolts(b, spots, width, radius=0.38):
    """Visible fasteners on both sides."""
    for x, z in spots:
        b.tube((x, -width * 0.5 - 0.12, z), (x, width * 0.5 + 0.12, z), radius, METAL, 8, icon=False)


def rail(b, x0, x1, z, width=1.9, step=1.3):
    b.box((x0, -width * 0.5, z), (x1, width * 0.5, z + 0.45), DARK, 0.08)
    x = x0 + 0.25
    while x + 0.6 < x1:
        b.box((x, -width * 0.5, z + 0.45), (x + 0.6, width * 0.5, z + 0.8), DARK, 0.06, icon=False)
        x += step


def iron_sights(b, rear, front, z):
    """Open ring at the back, post between ears at the front."""
    for side in (-1, 1):
        b.box((rear, side * 0.95 - 0.2, z), (rear + 1.0, side * 0.95 + 0.2, z + 1.9), DARK, 0.06, icon=side > 0)
        b.box((front, side * 0.75 - 0.15, z), (front + 0.8, side * 0.75 + 0.15, z + 1.9), DARK, 0.06, icon=side > 0)
    b.box((front + 0.2, -0.12, z), (front + 0.55, 0.12, z + 1.5), ACCENT, 0.02, icon=False)


def ports(b, spots, z, width, radius=0.75):
    """Round cooling ports, drawn as dark discs proud of the surface by a hair."""
    for x in spots:
        b.tube((x, -width * 0.5 - 0.05, z), (x, width * 0.5 + 0.05, z), radius, DARK, 14, icon=False)


def barrel(b, x0, x1, z, radius=0.85, brake=0.0, brake_length=5.0):
    b.tube((x0, 0, z), (x1 - (brake_length if brake else 0), 0, z), radius, METAL, 14)
    if brake:
        s = x1 - brake_length
        b.tube((s, 0, z), (x1, 0, z), brake, DARK, 12)
        for i in range(3):
            x = s + brake_length * (0.3 + 0.22 * i)
            b.box((x, -brake - 0.06, z - brake * 0.45), (x + 0.5, brake + 0.06, z + brake * 0.45), METAL, 0.0, icon=False)
    b.tube((x1 - 0.1, 0, z), (x1 + 0.03, 0, z), radius * 0.6, DARK, 12, icon=False)


def optic(b, x0, x1, z, radius, objective=None, mount=1.6):
    """Telescopic sight: tube, two bells, turrets and lenses."""
    objective = objective or radius * 1.35
    length = x1 - x0
    b.tube((x0 + length * 0.18, 0, z), (x1 - length * 0.22, 0, z), radius, DARK, 18)
    b.tube((x0, 0, z), (x0 + length * 0.2, 0, z), radius * 1.22, DARK, 18)
    b.tube((x1 - length * 0.3, 0, z), (x1 - length * 0.18, 0, z), radius, DARK, 18, end_radius=objective)
    b.tube((x1 - length * 0.18, 0, z), (x1, 0, z), objective, DARK, 18)
    b.tube((x1 - 0.25, 0, z), (x1 + 0.04, 0, z), objective * 0.86, OPTIC, 18, icon=False)
    b.tube((x0 - 0.04, 0, z), (x0 + 0.25, 0, z), radius * 1.0, OPTIC, 18, icon=False)
    middle = x0 + length * 0.46
    b.tube((middle, 0, z), (middle, 0, z + radius + 1.1), 0.85, METAL, 12)
    b.tube((middle, 0, z), (middle, radius + 1.1, z), 0.85, METAL, 12)
    for x in (x0 + length * 0.28, x0 + length * 0.64):
        b.box((x - 0.8, -radius * 0.75, z - radius - mount), (x + 0.8, radius * 0.75, z - radius * 0.5), METAL, 0.12)
        b.tube((x - 0.7, 0, z), (x + 0.7, 0, z), radius + 0.28, METAL, 18)


def reflex(b, x, z):
    """Low open reflex sight."""
    b.box((x - 2.6, -1.3, z), (x + 2.6, 1.3, z + 0.9), DARK, 0.2)
    for side in (-1, 1):
        b.box((x + 0.9, side * 1.45 - 0.2, z + 0.7), (x + 2.2, side * 1.45 + 0.2, z + 3.9), DARK, 0.1, icon=side > 0)
    b.box((x + 0.9, -1.6, z + 3.8), (x + 2.2, 1.6, z + 4.2), DARK, 0.1)
    # No pane: an opaque one would look wrong, a translucent one costs more than it shows. The aiming mark is enough.
    b.box((x + 1.5, -0.16, z + 2.2), (x + 1.6, 0.16, z + 2.5), ACCENT, 0.0, icon=False)


def stock_skeleton(b, x0, z, length=20.0, drop=5.0):
    """Open frame stock with a butt plate."""
    end = x0 - length
    b.profile([(x0, z + 1.3), (x0, z - 0.7), (end + 2, z - 0.9), (end + 2, z + 1.5)], 2.2, BODY, bevel=0.25)
    b.profile([(x0 - 2, z - 0.7), (x0 - 4.5, z - 0.7), (end + 2, z - drop - 1.4), (end + 2, z - drop + 0.6)], 1.8, BODY, bevel=0.25)
    b.profile([(end + 2.2, z + 2.0), (end + 0.4, z + 2.2), (end, z - drop * 0.4), (end + 0.4, z - drop - 2.2), (end + 2.2, z - drop - 1.8)], 3.0, DARK, bevel=0.35)


def stock_slab(b, x0, z, length=22.0, heel=7.5, comb=2.4, material=BODY):
    """Solid stock with an angled heel and a raised cheek piece."""
    end = x0 - length
    b.profile([(x0, z + 1.4), (x0, z - 2.6), (x0 - 5, z - 3.2), (end + 2, z - heel), (end, z - heel), (end, z + comb - 0.6), (x0 - 6, z + comb - 0.8)], 3.2, material, bevel=0.5)
    b.profile([(x0 - 6.5, z + comb - 0.4), (end + 4, z + comb - 0.2), (end + 4.6, z + comb + 0.9), (x0 - 8, z + comb + 0.9)], 2.6, DARK, bevel=0.35)
    b.box((end - 1.3, -1.5, z - heel - 0.3), (end, 1.5, z + comb - 0.4), DARK, 0.4)


def box_magazine(b, x, top, length, depth, width=2.3, lean=2.0, curve=1.0, material=DARK):
    """Magazine as one profile with three ribs. Lean moves the foot forward."""
    low = top - depth
    half = length * 0.5
    b.profile([(x - half, top), (x + half, top), (x + half + lean * 0.4 + curve * 0.5, top - depth * 0.5), (x + half + lean + curve, low),
               (x - half + lean + curve * 0.4, low - 0.5), (x - half + lean * 0.4, top - depth * 0.5)], width, material, bevel=0.22)
    b.profile([(x - half + lean + curve * 0.4 - 0.3, low - 0.5), (x + half + lean + curve + 0.3, low), (x + half + lean + curve + 0.3, low - 0.9),
               (x - half + lean + curve * 0.4 - 0.3, low - 1.4)], width + 0.5, ACCENT, bevel=0.15)


# ----------------------------------------------------------------------------------------------------------------------
# Sidearms
# ----------------------------------------------------------------------------------------------------------------------

def sanderling():
    """SANDERLING 9: compact service sidearm. Short, tall slide with a stepped nose."""
    m = Model('Hull', 'AccentTeal', (13.6, 0, 7.5), (3.0, 1.4, 8.8))
    b = m.body
    grip(b, 5.0, 2.8, 10.4, 1.9)
    b.profile([(-4.6, 5.0), (12.2, 5.0), (12.2, 6.3), (-4.6, 6.3)], 2.5, DARK, bevel=0.15)
    b.profile([(-5.2, 6.3), (13.0, 6.3), (13.0, 8.2), (11.8, 9.2), (-4.4, 9.2), (-5.2, 8.4)], 2.7, BODY, bevel=0.3)
    for i in range(4):
        b.box((-4.2 + i * 0.85, -1.45, 6.6), (-3.8 + i * 0.85, 1.45, 8.8), DARK, 0.0)
    b.box((1.4, 0.2, 8.0), (5.2, 1.42, 9.28), METAL, 0.05)
    trigger(b, 5.0, 5.0, 5.0, 3.2)
    barrel(b, 12.0, 13.6, 7.5, 0.62)
    b.box((-4.0, -0.9, 9.2), (-3.2, 0.9, 9.9), DARK, 0.05)
    b.box((11.2, -0.18, 9.2), (11.9, 0.18, 9.95), ACCENT, 0.03)
    b.box((7.8, -1.1, 3.9), (11.6, 1.1, 5.0), ACCENT, 0.2)
    g = m.mag()
    g.profile([(-2.0, 4.0), (1.6, 4.0), (0.0, -5.6), (-3.9, -5.4)], 1.9, DARK, bevel=0.1)
    g.profile([(0.6, -5.6), (-4.9, -5.3), (-5.0, -6.4), (0.5, -6.7)], 2.9, METAL, bevel=0.2)
    return m


def gannet():
    """GANNET .50: heavy-calibre sidearm. Long fixed barrel block over a short slide."""
    m = Model('Bone', 'AccentRed', (22.4, 0, 8.3), (1.5, 1.7, 9.8))
    b = m.body
    grip(b, 5.2, 3.5, 11.6, 2.6)
    b.profile([(-4.8, 5.2), (17.6, 5.2), (16.4, 6.6), (-4.8, 6.6)], 3.0, METAL, bevel=0.2)
    b.profile([(-5.4, 6.6), (8.2, 6.6), (8.2, 10.0), (-4.2, 10.0), (-5.4, 9.0)], 3.3, BODY, bevel=0.3)
    b.profile([(8.4, 6.7), (21.6, 6.7), (21.6, 9.2), (20.2, 10.6), (8.4, 10.6)], 3.0, METAL, bevel=0.35)
    for x in (10.6, 13.2, 15.8, 18.4):
        b.box((x, -1.56, 8.9), (x + 1.4, 1.56, 9.7), DARK, 0.0)
    for i in range(4):
        b.box((-4.6 + i * 0.95, -1.72, 7.0), (-4.15 + i * 0.95, 1.72, 9.5), DARK, 0.0)
    b.box((0.6, 0.3, 8.8), (4.8, 1.75, 10.08), DARK, 0.05)
    trigger(b, 5.4, 5.2, 5.8, 3.6)
    barrel(b, 21.4, 22.4, 8.3, 0.95)
    b.box((-3.6, -1.0, 10.0), (-2.6, 1.0, 10.9), DARK, 0.06)
    b.box((19.2, -0.2, 10.6), (20.2, 0.2, 11.6), ACCENT, 0.03)
    bolts(b, [(10.0, 7.6), (19.9, 7.6)], 3.0)
    g = m.mag()
    g.profile([(-2.2, 4.0), (1.9, 4.0), (-0.1, -6.4), (-4.6, -6.0)], 2.3, DARK, bevel=0.1)
    g.profile([(0.3, -6.4), (-5.4, -5.9), (-5.5, -7.1), (0.2, -7.6)], 3.6, ACCENT, bevel=0.2)
    return m


def dunlin():
    """DUNLIN B3: burst sidearm with a forward magazine well and a wire brace."""
    m = Model('Slate', 'AccentLime', (19.2, 0, 7.9), (4.0, 1.5, 9.0))
    b = m.body
    grip(b, 5.0, 2.9, 10.2, 2.0)
    b.profile([(-5.6, 5.0), (14.6, 5.0), (14.6, 9.4), (12.6, 10.2), (-4.4, 10.2), (-5.6, 9.0)], 3.0, BODY, bevel=0.35)
    b.profile([(9.4, 5.0), (14.2, 5.0), (14.8, 2.4), (9.9, 2.4)], 2.9, BODY, bevel=0.25)
    b.box((1.8, 0.2, 7.7), (7.0, 1.58, 9.3), METAL, 0.05)
    ports(b, (9.2, 11.2, 13.2), 8.6, 3.0, 0.55)
    trigger(b, 5.0, 5.0, 4.6, 3.1)
    barrel(b, 14.4, 19.2, 7.9, 0.7, 1.15, 3.4)
    rail(b, -3.6, 8.6, 10.2, 1.6)
    iron_sights(b, -3.2, 12.0, 10.4)
    b.tube((-5.6, 0, 8.4), (-15.5, 0, 8.0), 0.45, METAL, 8)
    b.tube((-5.6, 0, 5.8), (-15.5, 0, 3.2), 0.45, METAL, 8)
    b.box((-16.6, -1.2, 1.8), (-15.2, 1.2, 9.2), DARK, 0.35)
    box_magazine(m.mag(), 12.0, 3.4, 3.2, 10.4, 2.0, 0.8, 0.3)
    return m


# ----------------------------------------------------------------------------------------------------------------------
# Rifles
# ----------------------------------------------------------------------------------------------------------------------

def petrel():
    """PETREL AR: the reference rifle. Level top line, cut-away fore-end, open stock."""
    m = Model('Hull', 'AccentAmber', (62.0, 0, 8.6), (9.0, 1.9, 9.2), (33.0, 0, 4.8))
    b = m.body
    grip(b)
    trigger(b)
    b.profile([(-7.0, 4.6), (21.5, 4.6), (22.5, 6.0), (22.5, 11.2), (-5.0, 11.2), (-7.0, 9.6)], 3.6, BODY, bevel=0.4)
    b.profile([(10.2, 4.6), (17.8, 4.6), (18.6, 1.8), (11.0, 1.8)], 3.3, BODY, bevel=0.3)
    b.box((6.4, 0.3, 7.6), (14.2, 1.88, 9.9), METAL, 0.08)
    b.box((2.0, -2.2, 8.6), (4.2, -1.6, 9.4), METAL, 0.12)
    b.profile([(22.5, 4.4), (45.0, 5.2), (46.0, 6.6), (46.0, 10.8), (22.5, 10.8)], 3.4, DARK, bevel=0.45)
    ports(b, (26, 29.4, 32.8, 36.2, 39.6, 43.0), 8.4, 3.4)
    b.profile([(23.4, 10.8), (45.4, 10.8), (45.0, 11.4), (23.4, 11.4)], 1.8, ACCENT, bevel=0.1)
    barrel(b, 45.6, 62.0, 8.6, 0.85, 1.35, 5.4)
    b.box((49.6, -0.9, 7.6), (51.8, 0.9, 11.0), METAL, 0.2)
    rail(b, -4.0, 21.8, 11.2)
    reflex(b, 8.0, 12.0)
    stock_skeleton(b, -6.8, 8.6, 19.5, 4.6)
    bolts(b, [(-3.4, 6.2), (19.8, 6.2), (-3.4, 9.6)], 3.6)
    box_magazine(m.mag(), 14.2, 2.6, 5.4, 15.0, 2.3, 1.6, 1.6)
    return m


def kittiwake():
    """KITTIWAKE RF: high rate of fire. Short ribbed barrel jacket, drum-shouldered magazine, hooked stock."""
    m = Model('Kelp', 'AccentLime', (53.0, 0, 8.2), (8.0, 1.9, 8.8), (29.0, 0, 3.4))
    b = m.body
    grip(b, 4.6, 3.0, 10.2, 1.4)
    trigger(b)
    b.profile([(-6.0, 4.6), (19.0, 4.6), (21.0, 7.0), (19.6, 11.0), (2.0, 11.0), (-6.0, 9.8)], 3.5, BODY, bevel=0.55)
    b.profile([(9.4, 4.6), (16.2, 4.6), (16.2, 2.0), (9.4, 2.0)], 3.4, DARK, bevel=0.25)
    b.box((5.4, 0.3, 7.4), (12.2, 1.84, 9.4), METAL, 0.08)
    b.tube((20.0, 0, 8.2), (43.0, 0, 8.2), 2.1, DARK, 10)
    for x in (22.5, 26.0, 29.5, 33.0, 36.5, 40.0):
        b.tube((x, 0, 8.2), (x + 1.3, 0, 8.2), 2.45, METAL, 10)
    b.profile([(21.5, 6.0), (36.0, 6.0), (34.6, 3.4), (23.0, 3.4)], 2.9, BODY, bevel=0.5)
    barrel(b, 43.0, 53.0, 8.2, 0.8, 1.5, 4.0)
    iron_sights(b, -0.8, 38.6, 10.8)
    b.box((1.0, -0.7, 11.0), (17.0, 0.7, 11.7), ACCENT, 0.15)
    b.profile([(-6.0, 9.8), (-6.0, 6.4), (-20.0, 4.0), (-23.0, 0.2), (-25.4, 0.6), (-25.4, 9.6), (-23.0, 10.2)], 2.6, BODY, bevel=0.45)
    b.box((-26.4, -1.4, 0.0), (-25.2, 1.4, 10.0), DARK, 0.35)
    ports(b, (-14.0, -18.5), 7.0, 2.6, 1.0)
    bolts(b, [(-3.2, 6.2), (17.2, 6.2)], 3.5)
    g = m.mag()
    box_magazine(g, 12.8, 2.8, 5.6, 14.0, 2.6, 0.2, 2.6)
    g.box((10.6, -1.7, -6.4), (17.6, 1.7, -5.2), METAL, 0.2)
    return m


def cormorant():
    """CORMORANT BR: precision battle rifle. Long, heavy, thumbhole slab stock, short optic."""
    m = Model('Ink', 'AccentWhite', (73.0, 0, 8.6), (9.0, 2.0, 9.4), (34.0, 0, 4.6))
    b = m.body
    trigger(b)
    b.profile([(-5.0, 4.6), (22.0, 4.6), (24.0, 6.4), (24.0, 11.0), (-3.0, 11.0), (-5.0, 9.8)], 3.9, BODY, bevel=0.4)
    b.profile([(10.0, 4.6), (18.2, 4.6), (18.8, 2.4), (10.6, 2.4)], 3.7, DARK, bevel=0.3)
    b.box((6.2, 0.3, 7.8), (15.4, 2.04, 9.9), METAL, 0.08)
    b.profile([(24.0, 4.0), (49.0, 5.4), (50.5, 7.0), (50.5, 10.2), (24.0, 10.8)], 3.7, BODY, bevel=0.6)
    for x in (27.0, 32.0, 37.0, 42.0):
        b.profile([(x, 6.2), (x + 3.2, 6.4), (x + 4.0, 9.2), (x + 0.8, 9.2)], 3.82, DARK, bevel=0.0, icon=False)
    barrel(b, 50.0, 73.0, 8.6, 0.95, 1.6, 7.0)
    b.box((54.0, -1.0, 7.4), (56.6, 1.0, 11.6), METAL, 0.2)
    b.profile([(-2.4, 4.6), (3.0, 4.6), (1.4, -5.4), (-4.4, -5.0)], 3.0, BODY, bevel=0.5)
    b.profile([(-4.8, 9.6), (-4.8, 6.0), (-9.0, 5.6), (-9.4, -3.4), (-4.4, -5.0), (-5.4, -6.6), (-12.0, -5.0), (-25.0, -1.4), (-25.0, 10.6), (-10.0, 10.2)], 3.2, BODY, bevel=0.4)
    b.box((-26.4, -1.6, -1.8), (-25.0, 1.6, 10.8), DARK, 0.4)
    b.profile([(-11, 10.0), (-22, 10.3), (-21.4, 11.6), (-12, 11.6)], 2.4, ACCENT, bevel=0.35)
    rail(b, -2.0, 22.0, 11.0)
    optic(b, 0.0, 17.0, 15.2, 1.5, 2.0, 1.7)
    bolts(b, [(-2.0, 6.2), (21.4, 6.2), (-14, 5.0)], 3.9)
    box_magazine(m.mag(), 14.4, 3.0, 7.0, 9.8, 2.7, 0.6, 0.4)
    return m


def osprey():
    """OSPREY TR: scoped tactical rifle. Magazine behind a deep fore-end, integrated optic housing."""
    m = Model('Sand', 'AccentTeal', (64.0, 0, 8.4), (8.0, 1.9, 8.8), (31.0, 0, 3.9))
    b = m.body
    grip(b, 4.6, 3.1, 10.4, 2.0)
    trigger(b)
    b.profile([(-8.0, 4.8), (19.0, 4.6), (19.0, 10.2), (16.0, 12.6), (0.0, 12.6), (-4.0, 10.4), (-8.0, 10.0)], 3.7, BODY, bevel=0.45)
    b.profile([(9.6, 4.6), (16.8, 4.6), (17.0, 2.2), (9.8, 2.2)], 3.5, BODY, bevel=0.3)
    b.box((5.6, 0.3, 7.2), (13.4, 1.94, 9.2), METAL, 0.08)
    b.profile([(19.0, 3.0), (40.0, 4.6), (43.0, 7.0), (43.0, 10.0), (19.0, 10.2)], 3.6, DARK, bevel=0.6)
    b.profile([(21.0, 10.2), (42.4, 10.0), (42.0, 10.9), (21.0, 11.1)], 2.2, BODY, bevel=0.2)
    ports(b, (24.0, 28.0, 32.0, 36.0), 7.6, 3.6, 0.95)
    barrel(b, 43.0, 64.0, 8.4, 0.85, 1.3, 8.6)
    optic(b, -1.0, 17.6, 14.9, 1.6, 2.3, 0.6)
    b.box((4.0, -1.9, 12.4), (13.4, 1.9, 13.4), ACCENT, 0.2)
    stock_slab(b, -7.8, 8.0, 18.0, 6.8, 2.2)
    bolts(b, [(-5.0, 6.6), (17.0, 6.2), (-18.0, 4.8)], 3.7)
    box_magazine(m.mag(), 13.2, 3.0, 5.6, 13.0, 2.4, 2.2, 0.8)
    return m


# ----------------------------------------------------------------------------------------------------------------------
# SMGs
# ----------------------------------------------------------------------------------------------------------------------

def plover():
    """PLOVER C: compact. Magazine through the fore-grip, stubby round jacket, folding strap stock."""
    m = Model('Slate', 'AccentAmber', (34.0, 0, 8.0), (7.0, 1.7, 8.8), (26.5, 0, 6.3))
    b = m.body
    grip(b, 4.6, 2.9, 10.0, 1.2)
    trigger(b)
    b.profile([(-6.4, 4.6), (22.0, 4.6), (24.0, 6.4), (24.0, 9.6), (22.6, 10.6), (-5.0, 10.6), (-6.4, 9.2)], 3.3, BODY, bevel=0.5)
    b.profile([(14.6, 4.6), (19.6, 4.6), (19.4, 0.4), (14.8, 0.4)], 3.0, DARK, bevel=0.4)
    b.box((4.6, 0.2, 7.4), (10.6, 1.74, 9.2), METAL, 0.06)
    b.tube((24.0, 0, 8.0), (30.0, 0, 8.0), 1.7, METAL, 12)
    ports(b, (25.6, 28.2), 8.0, 3.4, 0.5)
    barrel(b, 30.0, 34.0, 8.0, 0.75, 1.1, 2.6)
    rail(b, -3.6, 14.0, 10.6, 1.7)
    iron_sights(b, -3.0, 20.4, 10.8)
    b.box((15.4, -1.0, 10.6), (19.6, 1.0, 11.2), ACCENT, 0.15)
    b.tube((-6.4, -1.0, 8.6), (-20.0, -1.0, 8.6), 0.5, METAL, 8)
    b.tube((-6.4, 1.0, 8.6), (-20.0, 1.0, 8.6), 0.5, METAL, 8)
    b.profile([(-21.4, 9.8), (-19.8, 9.8), (-19.8, 3.6), (-21.0, 1.6), (-21.8, 1.8)], 3.4, DARK, bevel=0.3)
    bolts(b, [(-3.8, 6.0), (12.4, 6.0)], 3.3)
    box_magazine(m.mag(), 17.1, 1.6, 3.6, 14.0, 2.1, -0.4, 0.0)
    return m


def turnstone():
    """TURNSTONE 50: high capacity. The magazine lies flat along the top of the receiver."""
    m = Model('Rust', 'AccentWhite', (41.0, 0, 7.4), (6.0, 1.9, 6.4), (29.0, 0, 2.8))
    b = m.body
    grip(b, 4.4, 3.2, 10.0, 1.0)
    trigger(b, 5.4, 4.4)
    b.profile([(-16.0, -1.0), (-13.0, -1.8), (-6.0, 4.4), (18.0, 4.4), (21.0, 2.4), (31.0, 2.8), (33.0, 5.4), (33.0, 9.0), (-18.0, 9.0), (-19.6, 7.6), (-19.6, -0.2)], 3.7, BODY, bevel=0.6)
    b.box((2.0, 0.3, 5.4), (9.0, 1.94, 7.4), METAL, 0.06)
    b.profile([(19.6, 2.8), (24.4, 3.0), (23.4, -4.4), (20.6, -4.4)], 2.8, DARK, bevel=0.6)
    b.tube((33.0, 0, 7.4), (37.6, 0, 7.4), 1.5, METAL, 12)
    barrel(b, 37.0, 41.0, 7.4, 0.8, 1.25, 2.4)
    for side in (-1, 1):
        b.box((-6.0, side * 1.55 - 0.25, 9.0), (28.0, side * 1.55 + 0.25, 10.0), METAL, 0.08, icon=side > 0)
    iron_sights(b, -8.6, 29.6, 11.6)
    b.box((-9.4, -1.5, 9.0), (-6.6, 1.5, 11.8), DARK, 0.2)
    b.box((28.6, -1.5, 9.0), (31.4, 1.5, 11.8), DARK, 0.2)
    b.box((-20.8, -1.6, -0.8), (-19.4, 1.6, 8.0), DARK, 0.4)
    ports(b, (-14.0, 12.0, 15.0), 6.8, 3.7, 0.8)
    bolts(b, [(-8.0, 6.6), (28.8, 6.6)], 3.7)
    g = m.mag()
    g.box((-6.2, -1.3, 9.2), (27.8, 1.3, 11.2), DARK, 0.2)
    for i in range(6):
        g.box((-3.4 + i * 5.0, -1.36, 9.8), (-1.0 + i * 5.0, 1.36, 10.7), ACCENT, 0.0)
    return m


# ----------------------------------------------------------------------------------------------------------------------
# Shotgun and precision rifles
# ----------------------------------------------------------------------------------------------------------------------

def bittern():
    """BITTERN P12: pump shotgun. Twin tubes inside one square shroud, ribbed pump."""
    m = Model('Sand', 'AccentRed', (60.0, 0, 8.8), (7.0, 2.0, 8.4), (33.5, 0, 3.6))
    b = m.body
    grip(b, 4.6, 3.3, 10.8, 2.6, BODY)
    trigger(b, 5.8, 4.6, 5.8, 3.6)
    b.profile([(-6.0, 4.6), (19.0, 4.6), (20.0, 6.0), (20.0, 10.8), (-2.0, 10.8), (-6.0, 8.6)], 3.9, METAL, bevel=0.45)
    b.box((4.0, 0.4, 6.8), (12.0, 2.04, 9.0), DARK, 0.06)
    b.tube((20.0, 0, 8.8), (60.0, 0, 8.8), 1.2, METAL, 14)
    b.tube((20.0, 0, 5.8), (54.0, 0, 5.8), 1.25, DARK, 14)
    b.box((52.0, -1.5, 4.4), (54.6, 1.5, 10.2), METAL, 0.3)
    b.tube((59.9, 0, 8.8), (60.04, 0, 8.8), 0.95, DARK, 14, icon=False)
    b.profile([(25.0, 3.6), (42.0, 3.6), (43.0, 5.0), (43.0, 7.4), (24.0, 7.4), (24.0, 5.0)], 3.9, BODY, bevel=0.5)
    for i in range(7):
        b.box((26.0 + i * 2.3, -2.05, 3.9), (27.0 + i * 2.3, 2.05, 7.1), DARK, 0.0)
    b.box((20.0, -0.5, 10.0), (57.0, 0.5, 10.5), METAL, 0.06)
    b.tube((57.2, 0, 10.5), (57.2, 0, 11.4), 0.35, ACCENT, 10)
    stock_slab(b, -5.8, 7.0, 21.0, 7.6, 1.6)
    for i in range(4):
        b.tube((-4.2 + i * 2.6 + 6.0, -2.7, 5.4), (-4.2 + i * 2.6 + 6.0, -2.7, 10.4), 0.95, ACCENT, 12, icon=False)
        b.tube((-4.2 + i * 2.6 + 6.0, -2.7, 4.9), (-4.2 + i * 2.6 + 6.0, -2.7, 5.4), 1.0, METAL, 12, icon=False)
    b.box((0.6, -2.2, 6.4), (10.6, -1.8, 8.6), DARK, 0.05, icon=False)
    return m


def albatross():
    """ALBATROSS LR: bolt-action precision rifle. Very long fluted barrel, skeleton chassis, large optic."""
    m = Model('Kelp', 'AccentAmber', (96.0, 0, 8.6), (7.0, 2.0, 9.2), (33.0, 0, 4.6))
    b = m.body
    grip(b, 4.4, 3.1, 11.0, 1.6)
    trigger(b, 5.8, 4.4)
    b.profile([(-7.0, 4.4), (24.0, 4.4), (46.0, 5.0), (48.0, 6.6), (46.0, 7.6), (-7.0, 7.6)], 3.7, BODY, bevel=0.45)
    b.tube((-6.0, 0, 8.6), (24.0, 0, 8.6), 1.75, METAL, 18)
    b.box((2.0, 0.4, 8.4), (11.0, 1.9, 10.0), DARK, 0.05)
    b.tube((24.0, 0, 8.6), (34.0, 0, 8.6), 1.5, METAL, 14, end_radius=1.15)
    b.tube((34.0, 0, 8.6), (88.0, 0, 8.6), 1.15, METAL, 10)
    b.tube((88.0, 0, 8.6), (96.0, 0, 8.6), 1.9, DARK, 8)
    for x in (89.6, 91.8, 94.0):
        b.box((x, -1.96, 7.9), (x + 1.0, 1.96, 9.3), METAL, 0.0, icon=False)
    b.tube((-3.4, 0.5, 8.6), (-3.4, 4.6, 6.4), 0.5, METAL, 10, icon=False)
    b.ball((-3.4, 5.0, 6.2), 1.05, ACCENT, 8, icon=False)
    b.profile([(-7.0, 7.4), (-7.0, 4.6), (-22.0, 3.4), (-29.0, -2.6), (-31.0, -2.6), (-31.0, 9.0), (-12.0, 9.0)], 2.4, BODY, bevel=0.4)
    b.profile([(-12.0, 7.4), (-26.0, 7.2), (-26.0, 3.4), (-21.0, 5.4), (-12.0, 6.0)], 2.52, DARK, bevel=0.0, icon=False)
    b.box((-32.6, -1.7, -3.2), (-31.0, 1.7, 9.6), DARK, 0.45)
    b.box((-24.0, -1.4, 9.0), (-13.0, 1.4, 10.6), ACCENT, 0.4)
    rail(b, -5.0, 22.0, 10.2)
    optic(b, -6.0, 24.0, 15.6, 1.9, 3.1, 2.6)
    for side in (-1, 1):
        b.tube((44.0, side * 1.6, 5.6), (60.0, side * 2.2, 5.2), 0.5, METAL, 8, icon=side > 0)
    bolts(b, [(-4.4, 6.0), (22.0, 6.0), (40.0, 6.2)], 3.7)
    box_magazine(m.mag(), 13.0, 4.0, 7.6, 6.4, 2.6, 0.2, 0.2)
    return m


def tern():
    """TERN DM: semi-automatic marksman rifle. Slim, magazine behind the grip line, long shroud."""
    m = Model('Bone', 'AccentTeal', (80.0, 0, 8.2), (8.0, 1.9, 8.8), (35.0, 0, 5.5))
    b = m.body
    grip(b, 4.6, 3.0, 10.4, 1.8)
    trigger(b)
    b.profile([(-6.0, 4.6), (20.0, 4.6), (21.0, 5.8), (21.0, 10.0), (19.0, 10.8), (-4.0, 10.8), (-6.0, 9.4)], 3.5, BODY, bevel=0.4)
    b.profile([(9.8, 4.6), (17.0, 4.6), (17.2, 2.6), (10.0, 2.6)], 3.4, DARK, bevel=0.25)
    b.box((5.4, 0.3, 7.2), (13.0, 1.84, 9.2), METAL, 0.06)
    b.profile([(21.0, 5.2), (56.0, 6.0), (57.0, 7.0), (57.0, 10.0), (21.0, 10.4)], 3.0, BODY, bevel=0.6)
    for x in range(24, 54, 5):
        b.profile([(x, 7.0), (x + 3.0, 7.0), (x + 3.0, 9.0), (x, 9.0)], 3.12, DARK, bevel=0.0, icon=False)
    barrel(b, 57.0, 80.0, 8.2, 0.8, 1.2, 9.0)
    rail(b, -3.0, 20.0, 10.8)
    optic(b, -2.0, 19.0, 15.0, 1.55, 2.4, 1.8)
    stock_skeleton(b, -5.8, 8.4, 21.0, 5.6)
    b.box((-20.0, -1.2, 9.8), (-11.0, 1.2, 10.8), ACCENT, 0.3)
    bolts(b, [(-3.0, 6.2), (18.8, 6.2), (30.0, 6.2), (48.0, 6.6)], 3.2)
    box_magazine(m.mag(), 13.6, 3.2, 6.2, 8.6, 2.3, 0.8, 0.4)
    return m


# ----------------------------------------------------------------------------------------------------------------------
# Utility, device, gear
# ----------------------------------------------------------------------------------------------------------------------

# ----------------------------------------------------------------------------------------------------------------------
# Knife
# ----------------------------------------------------------------------------------------------------------------------

def skua():
    """SKUA: dive and rigging knife. Rubber grip with finger ridges, short guard, drop-point blade with a sawback spine
    and a lanyard hole in the pommel. The coated blade is the body slot, so finishes recolour it; the bevel stays steel."""
    m = Model('Ink', 'AccentTeal', (24.0, 0, 0.6), (0, 0, 0))
    b = m.body
    # Grip: palm centre at the origin, blade towards +X.
    b.profile([(-5.2, 1.45), (-1.6, 1.6), (-0.6, 1.35), (0.6, 1.6), (1.8, 1.35), (3.0, 1.6), (4.8, 1.45),
               (4.8, -1.55), (3.0, -1.75), (1.8, -1.45), (0.6, -1.75), (-0.6, -1.45), (-1.6, -1.75), (-5.2, -1.6)], 2.6, DARK, bevel=0.5)
    for x in (-3.8, -1.0, 1.9):
        b.box((x, -1.36, -1.2), (x + 0.5, 1.36, 1.2), DARK, 0.1, icon=False)
    b.profile([(-6.6, 1.0), (-5.0, 1.55), (-5.0, -1.65), (-6.6, -1.1), (-6.9, 0.0)], 2.2, METAL, bevel=0.3)
    b.tube((-6.0, -1.2, 0.0), (-6.0, 1.2, 0.0), 0.42, DARK, 10, icon=False)
    # Guard.
    b.profile([(4.8, 2.4), (6.0, 2.1), (6.0, -2.6), (4.8, -2.9), (4.4, -2.6), (4.4, 2.1)], 2.0, ACCENT, bevel=0.3)
    # Blade: drop point, coated flats (body) and a bright cutting bevel (metal) along the edge.
    spine, edge = 1.55, -1.7
    b.profile([(6.0, spine), (19.0, spine), (22.0, 1.0), (24.2, 0.1), (23.0, -0.9), (19.5, edge + 0.6), (8.0, edge + 0.6), (6.0, edge + 0.6)], 0.46, BODY, bevel=0.08)
    b.profile([(7.4, edge + 0.7), (19.6, edge + 0.7), (23.0, -0.8), (24.2, 0.1), (23.2, -1.15), (19.4, edge), (7.4, edge), (7.0, edge + 0.35)], 0.22, METAL, bevel=0.04)
    for i in range(6):
        x = 7.0 + i * 0.85
        b.profile([(x, spine), (x + 0.42, spine + 0.55), (x + 0.85, spine)], 0.4, BODY, bevel=0.02, icon=i % 2 == 0)
    # Fuller and the maker's mark.
    b.box((9.0, -0.25, 0.05), (17.5, 0.25, 0.55), DARK, 0.06, icon=False)
    b.box((7.0, -0.24, -0.9), (8.2, 0.24, 0.4), ACCENT, 0.04, icon=False)
    return m


def rivet():
    """RIVET: fragmentation charge. A hexagonal casing studded with rivet heads."""
    m = Model('Ink', 'AccentRed')
    b = m.body
    b.tube((0, 0, -4.2), (0, 0, 3.4), 3.4, BODY, 6, 0.4)
    for angle in range(6):
        for z in (-2.6, 0.0, 2.2):
            x, y = math.cos(math.radians(angle * 60 + 30)), math.sin(math.radians(angle * 60 + 30))
            b.ball((x * 3.0, y * 3.0, z), 0.62, METAL, 6, icon=False)
    for x in (-1.9, 0.0, 1.9):
        for z in (-2.6, 0.0, 2.2):
            b.silhouette.append(([(x + 0.6 * math.cos(t), z + 0.6 * math.sin(t)) for t in [i * 0.785 for i in range(8)]], METAL))
    b.tube((0, 0, 3.4), (0, 0, 5.0), 1.7, METAL, 12, 0.15)
    b.box((-0.6, -0.6, 5.0), (0.6, 0.6, 6.4), DARK, 0.15)
    b.profile([(0.4, 6.4), (2.9, 5.6), (3.9, 1.0), (3.5, 0.9), (2.4, 5.0), (0.4, 5.6)], 1.2, ACCENT, bevel=0.12)
    return m


def fogbank():
    """FOGBANK: smoke canister. Ribbed cylinder with a vented crown."""
    m = Model('Bone', 'AccentTeal')
    b = m.body
    b.tube((0, 0, -6.0), (0, 0, 4.6), 2.9, BODY, 20, 0.35)
    for z in (-4.2, -0.6, 3.0):
        b.tube((0, 0, z), (0, 0, z + 0.9), 3.15, ACCENT, 20)
    b.tube((0, 0, 4.6), (0, 0, 6.6), 2.3, DARK, 12, 0.2)
    for angle in range(6):
        x, y = math.cos(math.radians(angle * 60)), math.sin(math.radians(angle * 60))
        b.ball((x * 2.2, y * 2.2, 5.6), 0.5, METAL, 6, icon=False)
    b.tube((0, 0, 6.6), (0, 0, 7.8), 1.0, METAL, 10, 0.1)
    b.box((-0.4, -0.5, 7.2), (3.1, 0.5, 7.8), METAL, 0.1)
    return m


def arcflash():
    """ARCFLASH: flash device. Two end caps around a ring of lit windows."""
    m = Model('Slate', 'AccentWhite')
    b = m.body
    b.tube((0, 0, -4.6), (0, 0, -1.8), 2.9, BODY, 8, 0.35)
    b.tube((0, 0, 1.8), (0, 0, 4.6), 2.9, BODY, 8, 0.35)
    b.tube((0, 0, -1.8), (0, 0, 1.8), 2.1, OPTIC, 16)
    for angle in range(8):
        x, y = math.cos(math.radians(angle * 45)), math.sin(math.radians(angle * 45))
        b.tube((x * 2.5, y * 2.5, -1.8), (x * 2.5, y * 2.5, 1.8), 0.35, ACCENT, 6, icon=angle in (0, 2, 4))
    b.tube((0, 0, 4.6), (0, 0, 6.2), 1.2, METAL, 10, 0.1)
    b.box((-0.4, -0.5, 5.4), (2.7, 0.5, 6.0), METAL, 0.1)
    return m


def slag():
    """SLAG: incendiary. A foundry crucible with a glowing sight glass and a carry bail."""
    m = Model('Rust', 'AccentAmber')
    b = m.body
    b.tube((0, 0, -5.0), (0, 0, 2.2), 2.5, BODY, 14, 0.0, 3.3)
    b.tube((0, 0, 2.2), (0, 0, 3.4), 3.6, METAL, 14, 0.2)
    b.tube((0, 0, 3.4), (0, 0, 5.0), 2.4, DARK, 14, 0.0, 1.3)
    b.tube((0, 0, 5.0), (0, 0, 6.6), 1.1, METAL, 10, 0.1)
    b.box((1.9, -0.8, -2.8), (3.3, 0.8, 1.2), ACCENT, 0.25)
    b.box((-3.3, -0.8, -2.8), (-1.9, 0.8, 1.2), ACCENT, 0.25)
    return m


def echobuoy():
    """ECHO BUOY: decoy. A small buoy: float collar, speaker cage, whip aerial."""
    m = Model('Sand', 'AccentRed')
    b = m.body
    b.ball((0, 0, 0), 3.3, BODY, 12)
    b.tube((0, 0, -0.9), (0, 0, 0.9), 4.0, ACCENT, 20, 0.3)
    b.tube((0, 0, 2.8), (0, 0, 4.6), 1.5, DARK, 12, 0.1)
    b.tube((0.8, 0, 4.6), (0.8, 0, 10.2), 0.16, METAL, 6)
    b.ball((0.8, 0, 10.4), 0.4, ACCENT, 6)
    b.tube((0, 0, -4.2), (0, 0, -2.9), 1.5, METAL, 12, 0.1)
    return m


def breachcore():
    """BREACH CORE: pressure vessel in a carrying frame. The same mesh is carried, dropped and seated."""
    m = Model('Ink', 'AccentAmber')
    b = m.body
    b.tube((0, 0, 1.6), (0, 0, 21.0), 7.0, BODY, 8, 0.6)
    b.tube((0, 0, 8.2), (0, 0, 14.4), 7.35, OPTIC, 24)
    for z in (6.6, 14.4):
        b.tube((0, 0, z), (0, 0, z + 1.6), 8.2, METAL, 24, 0.2)
    for angle in (45, 135, 225, 315):
        x, y = math.cos(math.radians(angle)) * 9.4, math.sin(math.radians(angle)) * 9.4
        b.tube((x, y, 0), (x, y, 23.4), 0.9, METAL, 10, icon=angle in (45, 135))
        b.ball((x, y, 0.6), 1.4, DARK, 8, icon=angle in (45, 135))
    b.tube((0, 0, 21.0), (0, 0, 23.2), 4.2, DARK, 12, 0.3)
    b.box((-8.4, -1.0, 23.2), (8.4, 1.0, 24.6), ACCENT, 0.35)
    b.box((-9.6, -9.6, 1.0), (9.6, 9.6, 2.0), DARK, 0.3)
    return m


FIREARMS = {
    'Sanderling9': sanderling, 'Gannet50': gannet, 'DunlinB3': dunlin, 'PetrelAR': petrel, 'KittiwakeRF': kittiwake,
    'CormorantBR': cormorant, 'OspreyTR': osprey, 'PloverC': plover, 'Turnstone50': turnstone, 'BitternP12': bittern,
    'AlbatrossLR': albatross, 'TernDM': tern,
}
UTILITY = {'Rivet': rivet, 'Fogbank': fogbank, 'Arcflash': arcflash, 'Slag': slag, 'EchoBuoy': echobuoy, 'BreachCore': breachcore}
MELEE = {'Skua': skua}


def gear_icons():
    """Vest, vest with helmet and purge kit are never held, so they only need silhouettes."""
    vest = [(-9, 12), (-5, 13), (-3, 9), (3, 9), (5, 13), (9, 12), (10, 4), (11, -10), (8, -12), (-8, -12), (-11, -10), (-10, 4)]

    def draw(shapes):
        b = Builder()
        b.silhouette = shapes
        return b
    plates = [(vest, BODY), ([(-6, 5), (6, 5), (6, -3), (-6, -3)], METAL), ([(-8, -5), (-2, -5), (-2, -10), (-8, -10)], DARK), ([(2, -5), (8, -5), (8, -10), (2, -10)], DARK)]
    write_icon(draw(plates), ICONS + '/T_Icon_HullVest', 256, 192)
    moved = [([(x - 13, z) for x, z in points], shade) for points, shade in plates]
    dome = [(13 + 9 * math.cos(a), 1 + 10 * math.sin(a)) for a in [i * math.pi / 12 for i in range(13)]]
    helmet = [(dome + [(3.4, -5), (8, -7), (9, -2), (22.6, -2)], BODY), ([(9, 0), (22, 0), (22, 3.5), (9, 3.5)], OPTIC)]
    write_icon(draw(moved + helmet), ICONS + '/T_Icon_HullVestHelm', 384, 192)

    def wheel(radius):
        return [(radius * math.cos(a), -4.4 + radius * math.sin(a)) for a in [i * math.pi / 12 for i in range(24)]]
    kit = [([(-12, 7), (12, 7), (12, -8), (-12, -8)], BODY), ([(-5, 7), (-3.6, 11), (3.6, 11), (5, 7), (3, 7), (2.2, 9), (-2.2, 9), (-3, 7)], METAL),
           ([(-12, 1.2), (12, 1.2), (12, -0.6), (-12, -0.6)], DARK), (wheel(3.2), DARK), (wheel(2.2), BODY), (wheel(0.7), DARK)]
    write_icon(draw(kit), ICONS + '/T_Icon_PurgeKit', 256, 192)


def materials(model):
    """Accent names carry their own prefix in the material library (MI_Wpn_AccentTeal, ...)."""
    return [load(INSTANCES + 'Wpn_' + model.paint), load(INSTANCES + 'Wpn_Metal'), load(INSTANCES + 'Wpn_' + model.accent),
            load(INSTANCES + 'Wpn_Dark'), load(INSTANCES + 'Wpn_Optic')]


def build():
    facts = {}
    for name, make in list(FIREARMS.items()) + list(MELEE.items()) + list(UTILITY.items()):
        log('weapon ' + name)
        model = make()
        slots = materials(model)
        if name == 'BreachCore':
            slots[OPTIC] = load(INSTANCES + 'Core_Glow')
            slots[BODY] = load(INSTANCES + 'Core_Shell')
        icon = Builder()
        icon.silhouette = model.body.silhouette + (model.magazine.silhouette if model.magazine else [])
        square = name in UTILITY
        write_icon(icon, ICONS + '/T_Icon_' + name, 192 if square else 512, 192)
        frame = ICON_FRAMES[ICONS + '/T_Icon_' + name]
        write_static_mesh(model.body, MESHES + '/SM_' + name, slots, uv_size=12.0, smooth_angle=32.0)
        if model.magazine:
            write_static_mesh(model.magazine, MESHES + '/SM_' + name + '_Mag', slots, uv_size=12.0, smooth_angle=32.0)
        facts[name] = {'muzzle': model.muzzle, 'ejection': model.ejection, 'support': model.support, 'magazine': model.magazine is not None, 'icon': frame}
    gear_icons()
    os.makedirs(WORK_DIR, exist_ok=True)
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'models.json'), 'w') as out:
        json.dump(facts, out, indent=1, sort_keys=True)


if __name__ == '__main__':
    build()
