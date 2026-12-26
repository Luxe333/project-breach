"""Level kit and set dressing for a container port.

Kit pieces are unit sized and meant to be scaled; props are authored at real size with their origin on the floor. World
materials are projected in world space, so scaled pieces never stretch. Every part of a prop gets its own collision
shape, which is what makes gaps in railings and shelves shootable.
"""
import math

import unreal

from tac_common import *

KIT = ROOT + '/Art/Kit'
PROPS = ROOT + '/Art/Props'
INSTANCES = ROOT + '/Art/Materials/Instances/MI_'


def mats(*names):
    return [load(INSTANCES + name) for name in names]


def kit(name, builder, materials, collision='hulls', **options):
    log('kit ' + name)
    return write_static_mesh(builder, KIT + '/SM_' + name, mats(*materials), collision, **options)


def prop(name, builder, materials, collision='boxes', **options):
    log('prop ' + name)
    return write_static_mesh(builder, PROPS + '/SM_' + name, mats(*materials), collision, **options)


def wedge(x0, x1, y0, y1, z0, z1):
    """Ramp that rises along +X."""
    b = Builder()
    b.profile([(x0, z0), (x1, z0), (x1, z1)], y1 - y0, 0, (y0 + y1) * 0.5, bevel=0)
    return b


def build_kit():
    block = Builder().box((-50, -50, -50), (50, 50, 50), bevel=0)
    kit('Block', block, ['Concrete'], 'boxes')
    kit('Ramp', wedge(-50, 50, -50, 50, -50, 50), ['Concrete'])
    kit('Column', Builder().tube((0, 0, -50), (0, 0, 50), 50, 0, 24), ['Concrete'])

    # Stairs: drawn as steps, walked on as a ramp so the camera glides.
    for name, rise, run, width in (('Stairs_Low', 150, 240, 200), ('Stairs_High', 300, 480, 200)):
        steps = Builder()
        count = rise // 15
        for i in range(count):
            steps.box((i * run / count, -width / 2, 0 if i == 0 else (i - 0.4) * rise / count), (run, width / 2, (i + 1) * rise / count), 0, 0)
            steps.box((i * run / count - 1.5, -width / 2, (i + 1) * rise / count - 3), (i * run / count + 4, width / 2, (i + 1) * rise / count + 0.4), 1, 0)
        slope = wedge(-run / count * 0.6, run, -width / 2, width / 2, 0, rise)
        kit(name, steps, ['ConcreteDark', 'PaintAmber'], collision_shape=slope)


def container(open_ends):
    """20 ft box: corrugated skin between corner posts. 606 x 244 x 259 cm."""
    b = Builder()
    length, width, height, wall = 606.0, 244.0, 259.0, 4.0
    hx, hy = length / 2, width / 2
    for side in (-1, 1):
        b.box((-hx + 10, side * hy - (wall if side > 0 else 0), 12), (hx - 10, side * hy + (wall if side < 0 else 0), height - 10), 0, 0)
        b.box((-hx, side * hy - (12 if side > 0 else 0), 0), (hx, side * hy + (12 if side < 0 else 0), 14), 1, 1)
        b.box((-hx, side * hy - (10 if side > 0 else 0), height - 12), (hx, side * hy + (10 if side < 0 else 0), height), 1, 1)
        for end in (-1, 1):
            b.box((end * hx - (14 if end > 0 else 0), side * hy - (14 if side > 0 else 0), 0), (end * hx + (14 if end < 0 else 0), side * hy + (14 if side < 0 else 0), height), 1, 1)
    b.box((-hx + 4, -hy + 6, height - 8), (hx - 4, hy - 6, height - 3), 0, 0)
    b.box((-hx + 4, -hy + 6, 4), (hx - 4, hy - 6, 13), 2, 0)
    for end in (-1, 1):
        b.box((end * hx - (10 if end > 0 else 0), -hy, height - 14), (end * hx + (10 if end < 0 else 0), hy, height), 1, 1)
        if open_ends:
            continue
        b.box((end * hx - (7 if end > 0 else 3), -hy + 12, 12), (end * hx + (3 if end < 0 else 7) - (4 if end > 0 else 0), hy - 12, height - 12), 0, 0)
        if end > 0:
            for y in (-82, -34, 34, 82):
                b.tube((hx + 3, y, 16), (hx + 3, y, height - 16), 2.2, 1, 8)
                b.box((hx + 2, y - 12, 105), (hx + 5.5, y + 4, 111), 1, 0.5)
            b.box((hx - 1, -1.5, 14), (hx + 2, 1.5, height - 14), 2, 0)
    return b


def railing(length):
    b = Builder()
    posts = max(2, int(length // 100) + 1)
    for i in range(posts):
        x = -length / 2 + 2.5 + i * (length - 5) / (posts - 1)
        b.box((x - 2.5, -2.5, 0), (x + 2.5, 2.5, 104), 0, 0.4)
    for z, r in ((104, 3.0), (72, 1.8), (40, 1.8)):
        b.box((-length / 2, -r, z - r), (length / 2, r, z + r), 1 if z > 100 else 0, 0.6)
    b.box((-length / 2, -1, 0), (length / 2, 1, 12), 0, 0)
    return b


def letter(strokes, size, depth):
    b = Builder()
    for x0, z0, x1, z1 in strokes:
        b.box((-depth / 2, x0 * size, z0 * size), (depth / 2, x1 * size, z1 * size), 0, 1.5)
    return b


def build_cargo():
    for name, paint in (('Rust', 'ContainerRust'), ('Navy', 'ContainerNavy'), ('Ochre', 'ContainerOchre'), ('Moss', 'ContainerMoss'), ('Bone', 'ContainerBone'), ('Teal', 'ContainerTeal')):
        prop('Container_' + name, container(False), [paint, 'SteelDark', 'Wood'])
    for name, paint in (('Rust', 'ContainerRust'), ('Navy', 'ContainerNavy')):
        prop('ContainerOpen_' + name, container(True), [paint, 'SteelDark', 'Wood'])

    def crate(sx, sy, sz):
        b = Builder()
        b.box((-sx / 2 + 3, -sy / 2 + 3, 10), (sx / 2 - 3, sy / 2 - 3, sz - 3), 0, 0)
        for x in (-1, 1):
            for y in (-1, 1):
                b.box((x * sx / 2 - (9 if x > 0 else 0), y * sy / 2 - (9 if y > 0 else 0), 8), (x * sx / 2 + (9 if x < 0 else 0), y * sy / 2 + (9 if y < 0 else 0), sz), 1, 0.8)
        for z in (8, sz - 10):
            b.box((-sx / 2, -sy / 2, z), (sx / 2, sy / 2, z + 10), 1, 0.8)
        for x in (-sx / 2 + 8, -5, sx / 2 - 18):
            b.box((x, -sy / 2 + 2, 0), (x + 10, sy / 2 - 2, 8), 1, 0)
        return b
    solid = lambda sx, sy, sz: Builder().box((-sx / 2, -sy / 2, 0), (sx / 2, sy / 2, sz), 0, 0)
    prop('Crate', crate(120, 120, 120), ['Wood', 'Wood'], collision_shape=solid(120, 120, 120))
    prop('CrateLong', crate(240, 120, 100), ['Wood', 'Wood'], collision_shape=solid(240, 120, 100))
    prop('CrateSteel', crate(160, 120, 140), ['PaintTeal', 'SteelDark'], collision_shape=solid(160, 120, 140))
    prop('CrateTall', crate(140, 140, 210), ['Wood', 'SteelDark'], collision_shape=solid(140, 140, 210))

    b = Builder().tube((0, 0, 0), (0, 0, 90), 29, 0, 20, 1.2)
    for z in (0.5, 29, 58, 86):
        b.tube((0, 0, z), (0, 0, z + 3), 30.5, 1, 20)
    prop('Barrel', b, ['PaintRed', 'SteelDark'], 'hulls', collision_shape=Builder().tube((0, 0, 0), (0, 0, 90), 30, 0, 12))

    b = Builder()
    for y in (-50, -4, 42):
        b.box((-60, y, 0), (60, y + 8, 10), 0, 0)
    for x in range(-60, 60, 18):
        b.box((x, -50, 10), (x + 13, 50, 13), 0, 0)
    prop('Pallet', b, ['Wood'], collision_shape=solid(120, 100, 13))

    b = Builder()
    for side in (-1, 1):
        b.tube((0, side * 45, 75), (0, side * 52, 75), 75, 0, 28)
    b.tube((0, -45, 75), (0, 45, 75), 46, 1, 24)
    prop('CableReel', b, ['Wood', 'Rubber'], 'hulls', collision_shape=Builder().tube((0, -52, 75), (0, 52, 75), 75, 0, 16))

    b = Builder().profile([(-42, 0), (42, 0), (38, 24), (14, 46), (11, 104), (-11, 104), (-14, 46), (-38, 24)], 300, 0, bevel=2)
    prop('Barrier', b, ['ConcreteLight'], 'hulls')


def build_structure():
    for length in (200, 400):
        prop('Railing_%d' % length, railing(length), ['SteelDark', 'PaintAmber'])

    b = Builder()    # Warehouse shelving, two decks.
    for x in (-195, -5, 185):
        for y in (-52, 44):
            b.box((x, y, 0), (x + 10, y + 8, 420), 0, 0.6)
    for z in (130, 265, 400):
        for y in (-54, 46):
            b.box((-198, y, z), (198, y + 8, z + 12), 1, 0.6)
        b.box((-196, -46, z + 8), (196, 46, z + 12), 2, 0)
    b.box((-196, 47, 20), (-30, 50, 26), 0, 0, unreal.Rotator(pitch=34, yaw=0, roll=0))
    prop('Rack', b, ['SteelDark', 'PaintAmber', 'Wood'])

    b = Builder()    # Roll-up shutter, hanging half open above a gate.
    b.box((-12, -200, 0), (12, 200, 46), 1, 2)
    for i in range(7):
        b.box((-3, -190, -16 * (i + 1)), (3, 190, -16 * i - 1.5), 0, 1)
    prop('Shutter', b, ['CladdingDark', 'SteelDark'])

    b = Builder()    # Louvred window band.
    b.box((-6, -150, 0), (6, 150, 8), 0, 1).box((-6, -150, 112), (6, 150, 120), 0, 1)
    for y in (-150, -52, 46, 142):
        b.box((-6, y, 0), (6, y + 8, 120), 0, 1)
    b.box((-1, -146, 6), (1, 146, 114), 1, 0)
    prop('Window', b, ['SteelDark', 'Wpn_Optic'])

    b = Builder()    # Gantry crane leg frame. Walk-through portal 620 high.
    for x in (-260, 260):
        b.box((x - 32, -34, 60), (x + 32, 34, 880), 0, 3)
        b.box((x - 55, -48, 0), (x + 55, 48, 62), 1, 4)
        for wheel in (-30, 30):
            b.tube((x + wheel, -54, 22), (x + wheel, 54, 22), 22, 2, 18)
    b.box((-292, -30, 620), (292, 30, 676), 0, 3)
    b.box((-300, -40, 860), (300, 40, 930), 0, 3)
    b.box((-250, -8, 690), (270, 8, 706), 1, 0, unreal.Rotator(pitch=17, yaw=0, roll=0))
    prop('GantryLeg', b, ['PaintAmber', 'SteelDark', 'Rubber'])

    b = Builder()    # Gantry main girder, 2400 long, with trolley and spreader.
    for y in (-150, 150):
        b.box((-1200, y - 26, 0), (1200, y + 26, 90), 0, 3)
        for x in range(-1150, 1151, 230):
            b.box((x, y - 29, 8), (x + 12, y + 29, 82), 1, 0)
    for x in (-1190, -600, 0, 600, 1150):
        b.box((x, -126, 20), (x + 40, 126, 70), 0, 2)
    b.box((120, -190, 90), (420, 190, 150), 1, 4)
    b.box((170, -90, 150), (370, 90, 240), 0, 4)
    for x in (190, 350):
        for y in (-60, 60):
            b.tube((x, y, -250), (x, y, 90), 2.4, 2, 6)
    b.box((90, -100, -285), (450, 100, -250), 0, 3)
    prop('GantryBeam', b, ['PaintAmber', 'SteelDark', 'Rubber'])


def build_machinery():
    b = Builder()    # Main pump: volute, motor, skid, flanged risers.
    b.box((-190, -95, 0), (190, 95, 22), 1, 3)
    b.tube((-70, -62, 120), (-70, 62, 120), 92, 0, 28, 5)
    b.tube((-70, -84, 120), (-70, 84, 120), 40, 1, 20, 3)
    b.tube((-40, 0, 120), (160, 0, 120), 52, 2, 22, 4)
    for x in (10, 40, 70, 100, 130):
        b.tube((x, 0, 120), (x + 8, 0, 120), 58, 1, 22)
    for x in (-110, -30, 60, 140):
        b.box((x - 10, -60, 20), (x + 10, 60, 78), 1, 2)
    b.tube((-100, 0, 190), (-100, 0, 300), 34, 0, 20)
    b.tube((-100, 0, 288), (-100, 0, 300), 46, 1, 20)
    prop('Pump', b, ['PaintTeal', 'SteelDark', 'Steel'], 'hulls')

    b = Builder()    # Settling tank with ladder and hoops.
    b.tube((0, 0, 30), (0, 0, 420), 150, 0, 32, 4)
    b.tube((0, 0, 420), (0, 0, 455), 150, 0, 32, 0, 60)
    for z in (40, 160, 280, 400):
        b.tube((0, 0, z), (0, 0, z + 10), 154, 1, 32)
    for angle in range(6):
        x, y = math.cos(math.radians(angle * 60)) * 128, math.sin(math.radians(angle * 60)) * 128
        b.box((x - 12, y - 12, 0), (x + 12, y + 12, 40), 1, 1)
    for y in (-24, 24):
        b.box((152, y - 3, 20), (158, y + 3, 440), 1, 0.5)
    for z in range(40, 430, 32):
        b.box((153, -22, z), (157, 22, z + 4), 1, 0)
    prop('Tank', b, ['ConcreteLight', 'SteelDark'], 'hulls', collision_shape=Builder().tube((0, 0, 0), (0, 0, 450), 154, 0, 20))

    for name, radius in (('Pipe', 18), ('PipeThin', 8)):
        b = Builder().tube((-200, 0, 0), (200, 0, 0), radius, 0, 18)
        for x in (-200, 190):
            b.tube((x, 0, 0), (x + 10, 0, 0), radius * 1.4, 1, 18)
        b.box((-6, -radius * 1.2, -radius * 1.5), (6, radius * 1.2, 0), 1, 1)
        prop(name, b, ['PaintTeal', 'SteelDark'], 'hulls')
    b = Builder()
    steps = 6
    for i in range(steps):
        a0, a1 = math.pi / 2 * i / steps, math.pi / 2 * (i + 1) / steps
        b.tube((60 * math.sin(a0), 0, 60 - 60 * math.cos(a0)), (60 * math.sin(a1) * 1.01, 0, 60 - 60 * math.cos(a1) * 0.99), 18, 0, 18)
    prop('PipeBend', b, ['PaintTeal', 'SteelDark'], 'hulls')

    b = Builder()    # Valve wheel on a stub.
    b.tube((0, 0, 0), (26, 0, 0), 5, 1, 10)
    for i in range(16):
        a, c = i * math.pi / 8, (i + 1) * math.pi / 8
        b.tube((24, math.cos(a) * 22, math.sin(a) * 22), (24, math.cos(c) * 22, math.sin(c) * 22), 2.2, 0, 8)
    for i in range(3):
        a = i * math.pi / 3
        b.tube((24, math.cos(a) * 22, math.sin(a) * 22), (24, -math.cos(a) * 22, -math.sin(a) * 22), 1.6, 0, 8)
    prop('Valve', b, ['PaintRed', 'SteelDark'], None)

    b = Builder()    # Control desk with sloped panel and lit gauges.
    b.profile([(-40, 0), (34, 0), (34, 78), (8, 108), (-40, 108)], 220, 0, bevel=2)
    b.box((-40, -110, 108), (-26, 110, 176), 0, 2)
    for y in (-78, -26, 26, 78):
        b.box((-27, y - 20, 118), (-24.5, y + 20, 164), 1, 0.4)
    for y in range(-90, 91, 22):
        b.box((12, y - 5, 92), (22, y + 5, 102), 2, 0.8)
    prop('ControlDesk', b, ['Steel', 'Screen', 'PaintAmber'], 'hulls')

    b = Builder()    # Switchgear cabinet.
    b.box((-30, -45, 0), (30, 45, 205), 0, 2)
    b.box((30, -40, 12), (33, -2, 195), 1, 0.6).box((30, 2, 12), (33, 40, 195), 1, 0.6)
    b.box((33, -8, 95), (37, -4, 120), 2, 0.3).box((33, 4, 95), (37, 8, 120), 2, 0.3)
    prop('Cabinet', b, ['Steel', 'Cladding', 'SteelDark'], collision_shape=Builder().box((-30, -45, 0), (33, 45, 205), 0, 0))

    b = Builder().tube((0, 0, 0), (0, 0, 52), 17, 0, 18, 3)
    b.tube((0, 0, 44), (0, 0, 62), 24, 0, 18, 5)
    b.tube((0, 0, 0), (0, 0, 5), 27, 1, 18)
    prop('Bollard', b, ['SteelDark', 'PaintAmber'], 'hulls')


def build_lighting():
    b = Builder()
    b.box((-70, -9, -7), (70, 9, 0), 0, 1).box((-66, -6, -10), (66, 6, -7), 1, 0)
    prop('LampTube', b, ['SteelDark', 'LampCold'], None)
    b = Builder()
    b.box((-3, -14, -14), (4, 14, 14), 0, 1)
    b.ball((10, 0, 0), 10, 1, 10, (0.8, 1, 1))
    for angle in (0, 90):
        turn = math.radians(angle)
        b.tube((20, math.cos(turn) * 10, math.sin(turn) * 10), (20, -math.cos(turn) * 10, -math.sin(turn) * 10), 1, 0, 6)
    prop('LampWall', b, ['SteelDark', 'LampWarm'], None)
    b = Builder()
    b.box((-22, -22, 0), (22, 22, 30), 0, 2)
    b.tube((0, 0, 30), (0, 0, 780), 9, 0, 14, 0, 6)
    b.box((-8, -95, 770), (8, 95, 786), 0, 1)
    for y in (-70, 0, 70):
        b.box((-10, y - 26, 786), (14, y + 26, 824), 0, 2)
        b.box((14, y - 22, 790), (16, y + 22, 820), 1, 0.3)
    prop('FloodMast', b, ['SteelDark', 'LampWarm'], 'hulls')

    # Facility letters, 1 unit = cap height.
    c = [(0, 0.12, 0.2, 0.88), (0.12, 0.8, 0.7, 1), (0.12, 0, 0.7, 0.2)]
    d = [(0, 0, 0.2, 1), (0.2, 0.8, 0.48, 1), (0.2, 0, 0.48, 0.2), (0.52, 0.16, 0.72, 0.84), (0.44, 0.7, 0.6, 0.9), (0.44, 0.1, 0.6, 0.3)]
    prop('SignC', letter(c, 180, 10), ['SignC'], None)
    prop('SignD', letter(d, 180, 10), ['SignD'], None)


def build_effects_meshes():
    puff = Builder().ball((0, 0, 0), 50, 0, 10)
    write_static_mesh(puff, PROPS + '/SM_SmokePuff', [load(ROOT + '/Art/Materials/M_Tac_Smoke')], None, smooth_angle=180)
    write_static_mesh(Builder().ball((0, 0, 0), 5, 0, 6), PROPS + '/SM_Spark', [load(ROOT + '/Art/Materials/M_Tac_ParticleGlow')], None, smooth_angle=180)


def build():
    build_kit()
    build_cargo()
    build_structure()
    build_machinery()
    build_lighting()
    build_effects_meshes()


if __name__ == '__main__':
    build()
