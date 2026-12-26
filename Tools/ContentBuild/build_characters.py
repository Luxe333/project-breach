"""Faction equipment and the first-person arms.

Proportions, skin weights and animations come from Epic's UE5 mannequin (licensed for Unreal projects, shipped with the
template). Clothes and equipment are original and built here, designed so the sides differ in outline, not only in colour:

  CUTWATER   salvage divers. Round: spherical helmet with one lens, twin air bottles, one domed shoulder.
  TIDEWALL   harbour guard.  Angular: crested helmet with a visor bar, square radio pack with an aerial, flat plates.

Pieces are modelled in character space (+X forward, +Y right, +Z up) relative to the bone they hang on, in the
reference pose. tailor.py dresses the mannequin and merges the pieces into one skinned mesh per faction.
"""
import math

import unreal

import tailor
from tac_common import *

GEAR = ROOT + '/Art/Characters'
INSTANCES = ROOT + '/Art/Materials/Instances/MI_'
MANNEQUIN = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
MATERIAL = unreal.GeometryScript_Materials

PLATE, SUIT, DARK, LENS = range(4)


def cutwater_head(b):
    """Always visible: hood and goggles."""
    b.ball((0.6, 0, 8.4), 11.0, SUIT, 14, (0.98, 0.84, 1.06))
    b.tube((0, 0, -3.2), (0, 0, 1.6), 8.2, SUIT, 18, 0.5)
    for side in (-1, 1):
        b.tube((9.2, side * 3.6, 10.2), (12.2, side * 3.9, 10.2), 2.9, DARK, 14, 0.3)
        b.tube((12.1, side * 3.9, 10.2), (12.5, side * 3.9, 10.2), 2.2, LENS, 14)
    b.box((8.6, -7.8, 9.2), (9.8, 7.8, 11.2), DARK, 0.3)


def cutwater_helmet(b):
    b.ball((0.8, 0, 9.2), 13.2, PLATE, 18, (1.04, 0.95, 1.03))
    b.tube((0, 0, -4.4), (0, 0, -0.6), 12.4, DARK, 22, 0.8)
    b.tube((11.0, 0, 9.4), (16.4, 0, 9.4), 7.2, DARK, 22, 0.7)
    b.tube((16.2, 0, 9.4), (16.9, 0, 9.4), 5.6, LENS, 22)
    for i in range(8):
        a = i * math.pi / 4
        b.tube((15.6, math.cos(a) * 6.4, 9.4 + math.sin(a) * 6.4), (17.0, math.cos(a) * 6.4, 9.4 + math.sin(a) * 6.4), 0.6, PLATE, 6)
    for side in (-1, 1):
        b.tube((0, side * 11.2, 9.0), (0, side * 14.6, 9.0), 4.2, DARK, 16, 0.5)
        b.tube((1.0, side * 13.2, 6.0), (8.0, side * 10.0, -3.0), 1.5, DARK, 10)
    b.box((-9.0, -1.0, 20.6), (7.0, 1.0, 24.6), DARK, 0.6)


def cutwater_torso(b):
    b.ball((9.6, 0, -8.0), 15.5, PLATE, 16, (0.46, 1.0, 1.02))
    b.tube((15.6, 0, -8.0), (17.4, 0, -8.0), 4.6, DARK, 18, 0.5)
    b.box((15.0, -11.0, -21.0), (17.6, -3.0, -14.0), SUIT, 0.8).box((15.0, 3.0, -21.0), (17.6, 11.0, -14.0), SUIT, 0.8)
    for side in (-1, 1):
        b.tube((-19.5, side * 7.0, -27.0), (-19.5, side * 7.0, 4.0), 6.2, PLATE, 18, 1.4)
        b.tube((-19.5, side * 7.0, 4.0), (-19.5, side * 7.0, 8.0), 2.2, DARK, 12, 0.3)
        b.tube((-19.5, side * 7.0, 6.6), (-8.0, side * 9.0, 12.0), 1.2, DARK, 8)
        b.box((-11.0, side * 11.5 - 2.0, 4.0), (9.0, side * 11.5 + 2.0, 7.4), DARK, 0.8)
    for z in (-21.0, -5.0):
        b.box((-26.0, -13.8, z), (-13.0, 13.8, z + 2.6), DARK, 0.6)


def cutwater_shoulder(b):
    """Left arm only."""
    b.ball((0, -2.4, -2.0), 10.2, PLATE, 14, (0.95, 0.92, 0.98))
    b.tube((0, -10.6, -3.0), (0, -12.4, -3.4), 3.0, DARK, 14, 0.3)


def cutwater_thigh(b):
    b.box((-5.0, 6.8, -24.0), (6.0, 11.6, -8.0), SUIT, 1.2)
    b.box((-5.6, 6.4, -12.0), (6.6, 12.2, -9.6), DARK, 0.4)
    b.tube((8.4, 9.0, -25.0), (8.4, 9.0, -9.0), 1.7, PLATE, 10, 0.3)


def tidewall_head(b):
    """Always visible: balaclava and peaked cap."""
    b.ball((0.6, 0, 8.0), 10.8, SUIT, 14, (0.98, 0.84, 1.02))
    b.tube((0, 0, -3.2), (0, 0, 1.6), 8.0, SUIT, 18, 0.5)
    b.profile([(-10.6, 11.6), (10.6, 11.6), (10.2, 16.2), (4.0, 19.8), (-7.0, 19.6), (-10.6, 16.0)], 18.4, PLATE, bevel=1.8)
    b.profile([(9.6, 12.4), (18.2, 10.8), (18.2, 11.8), (9.6, 13.8)], 13.6, DARK, bevel=0.4)


def tidewall_helmet(b):
    b.profile([(-13.6, 1.0), (-12.0, -3.0), (5.0, -3.0), (6.0, 4.4), (14.8, 6.0), (14.6, 13.6), (10.6, 19.6), (2.0, 23.0), (-8.0, 22.2), (-13.4, 16.0)], 22.6, PLATE, bevel=2.6)
    b.profile([(-15.0, 19.0), (-6.0, 26.6), (8.0, 25.4), (13.6, 18.6), (9.0, 20.0), (-8.0, 21.6)], 3.0, DARK, bevel=0.6)
    b.box((13.4, -9.8, 8.0), (16.2, 9.8, 11.6), DARK, 0.7)
    b.box((16.0, -8.6, 8.9), (16.7, 8.6, 10.7), LENS, 0.2)
    for side in (-1, 1):
        b.box((-6.0, side * 12.4 - 1.8, 3.0), (4.0, side * 12.4 + 1.8, 13.0), DARK, 0.9)
        b.profile([(4.0, -5.6), (13.0, -4.0), (13.6, 4.4), (5.0, 3.6)], 2.2, PLATE, side * 8.8, 0.6)


def tidewall_torso(b):
    b.profile([(6.0, 6.0), (12.0, 5.0), (16.8, -3.0), (16.0, -24.0), (7.0, -25.0)], 29.0, PLATE, bevel=1.8)
    b.box((15.4, -12.6, -22.0), (19.2, -4.6, -13.0), DARK, 0.7).box((15.4, -3.8, -22.0), (19.2, 3.8, -13.0), DARK, 0.7).box((15.4, 4.6, -22.0), (19.2, 12.6, -13.0), DARK, 0.7)
    b.box((16.0, -9.0, -7.0), (17.8, 9.0, -2.4), DARK, 0.4)
    b.box((-27.0, -13.0, -25.0), (-12.5, 13.0, 5.0), SUIT, 1.8)
    b.box((-28.4, -10.0, -21.0), (-26.6, 10.0, -5.0), PLATE, 0.8)
    b.tube((-22.0, 10.0, 4.0), (-26.0, 13.0, 42.0), 0.55, DARK, 8, 0.0, 0.25)
    b.box((-24.6, 8.0, 3.6), (-19.4, 12.0, 8.4), DARK, 0.5)
    b.profile([(-10.0, 5.0), (8.0, 5.0), (10.6, 11.4), (8.4, 11.6), (5.6, 7.4), (-9.0, 10.8)], 24.0, DARK, bevel=0.7)


def tidewall_shoulder(side):
    """side: -1 left, 1 right. Flat stacked plates."""
    def make(b):
        for i in range(3):
            out, z = 4.0 + i * 2.2, 5.0 - i * 5.6
            b.box((-8.2 + i, side * out - 1.6, z - 7.0), (8.2 - i, side * out + 1.6, z), PLATE if i % 2 == 0 else DARK, 0.8)
        b.box((-8.0, side * 1.0 - 4.4, 4.4), (8.0, side * 1.0 + 4.4, 7.6), PLATE, 1.0)
    return make


def tidewall_thigh(b):
    b.profile([(-6.0, -4.0), (7.0, -4.0), (8.6, -16.0), (6.0, -25.0), (-4.0, -25.0), (-6.6, -14.0)], 3.4, PLATE, 9.4, 0.8)
    b.box((-8.0, 7.0, -15.0), (9.4, 9.0, -11.6), DARK, 0.4)


def belt(b, z0, z1, front, back, half_width, material, thick=1.3, count=22):
    """Closed strap around the waist, made of short straight segments on an ellipse."""
    middle, half_depth = (front + back) * 0.5, (front - back) * 0.5
    for i in range(count):
        a = 2.0 * math.pi * i / count
        x, y = middle + math.cos(a) * half_depth, math.sin(a) * half_width
        yaw = math.degrees(math.atan2(math.sin(a) / half_width, math.cos(a) / half_depth))
        length = 2.0 * math.pi * math.sqrt((half_depth ** 2 + half_width ** 2) * 0.5) / count * 1.22
        b.box((x - thick * 0.5, y - length * 0.5, z0), (x + thick * 0.5, y + length * 0.5, z1), material, 0.15, unreal.Rotator(pitch=0, yaw=yaw, roll=0))


def on_belt(b, angle, z0, z1, size, depth, front, back, half_width, material, bevel=0.5):
    """Block on the outside of the belt. angle 0 = front, 90 = right hip."""
    middle, half_depth = (front + back) * 0.5, (front - back) * 0.5
    a = math.radians(angle)
    nx, ny = math.cos(a) / half_depth, math.sin(a) / half_width
    scale = 1.0 / math.hypot(nx, ny)
    x, y = middle + math.cos(a) * half_depth + nx * scale * depth * 0.5, math.sin(a) * half_width + ny * scale * depth * 0.5
    b.box((x - depth * 0.5, y - size * 0.5, z0), (x + depth * 0.5, y + size * 0.5, z1), material, bevel, unreal.Rotator(pitch=0, yaw=math.degrees(math.atan2(ny, nx)), roll=0))


HIPS = (13.4, -15.0, 18.6)      # Front, back and half width of the dressed body at belt height, relative to the pelvis bone.


def cutwater_belt(b):
    """A diver's weight belt: lead blocks and a quick release."""
    belt(b, 4.6, 8.8, *HIPS, DARK)
    on_belt(b, 0, 3.8, 9.6, 8.5, 1.9, *HIPS, PLATE)
    for angle in (38, 66, 98, 134, 180, 226, 262, 294, 322):
        on_belt(b, angle, 3.2, 10.0, 6.4, 3.0, *HIPS, DARK if angle % 4 else PLATE, 0.9)


def tidewall_belt(b):
    """Flat duty belt with square pouches."""
    belt(b, 4.8, 8.6, *HIPS, DARK)
    on_belt(b, 0, 4.2, 9.2, 7.5, 1.4, *HIPS, PLATE, 0.4)
    for angle, z0, size, depth, material in ((34, 1.4, 7.6, 3.6, SUIT), (62, 1.4, 7.6, 3.6, SUIT), (110, -3.0, 7.0, 4.2, DARK), (150, 0.6, 9.0, 4.4, SUIT),
                                             (210, 0.6, 9.0, 4.4, SUIT), (255, -1.0, 7.4, 4.0, SUIT), (300, 1.4, 7.6, 3.6, SUIT), (328, 1.4, 7.6, 3.6, SUIT)):
        on_belt(b, angle, z0, 9.6, size, depth, *HIPS, material, 0.6)
        on_belt(b, angle, 6.4, 9.9, size + 0.5, depth + 0.5, *HIPS, DARK, 0.4)


def cutwater_knee(b):
    b.ball((4.6, 0, 0.5), 7.2, PLATE, 10, (0.62, 0.92, 1.12))
    b.tube((8.4, 0, 0.5), (9.5, 0, 0.5), 2.6, DARK, 12, 0.3)
    belt(b, -5.0, -2.8, 7.0, -7.2, 7.2, DARK, 0.9, 14)


def tidewall_knee(b):
    b.profile([(4.0, 8.0), (8.0, 6.6), (9.9, 1.4), (9.2, -5.2), (4.0, -7.4)], 11.0, PLATE, bevel=1.1)
    b.profile([(5.4, -8.2), (8.6, -8.6), (6.2, -22.0), (2.6, -22.4)], 8.6, DARK, bevel=0.8)
    b.profile([(7.6, -9.6), (9.2, -10.0), (7.2, -20.6), (5.6, -20.4)], 5.4, PLATE, bevel=0.6)


def sole(side, thickness, material):
    """side: -1 left, 1 right. Feet point slightly outwards."""
    def make(b):
        turn = unreal.Rotator(pitch=0, yaw=6.5 * side, roll=0)
        b.box((-6.8, -4.6, -8.7), (12.5, 4.6, -8.7 + thickness), material, 0.8, turn)
    return make


def toe_cap(side, material):
    def make(b):
        turn = unreal.Rotator(pitch=0, yaw=6.5 * side, roll=0)
        b.box((-3.5, -5.0, -1.2), (9.6, 5.0, 1.4), DARK, 0.8, turn)
        b.ball((3.8, side * 0.2, 1.6), 7.0, material, 10, (0.98, 0.86, 0.8))
    return make


# name, bone, builder
MERGED = {
    'Cutwater': [('Head', 'head', cutwater_head), ('Torso', 'spine_05', cutwater_torso), ('ShoulderL', 'upperarm_l', cutwater_shoulder), ('Thigh', 'thigh_r', cutwater_thigh),
                 ('Belt', 'pelvis', cutwater_belt), ('KneeL', 'calf_l', cutwater_knee), ('KneeR', 'calf_r', cutwater_knee),
                 ('SoleL', 'foot_l', sole(-1, 3.0, DARK)), ('SoleR', 'foot_r', sole(1, 3.0, DARK)), ('ToeL', 'ball_l', toe_cap(-1, PLATE)), ('ToeR', 'ball_r', toe_cap(1, PLATE))],
    'Tidewall': [('Head', 'head', tidewall_head), ('Torso', 'spine_05', tidewall_torso), ('ShoulderL', 'upperarm_l', tidewall_shoulder(-1)), ('ShoulderR', 'upperarm_r', tidewall_shoulder(1)),
                 ('Thigh', 'thigh_r', tidewall_thigh), ('Belt', 'pelvis', tidewall_belt), ('KneeL', 'calf_l', tidewall_knee), ('KneeR', 'calf_r', tidewall_knee),
                 ('SoleL', 'foot_l', sole(-1, 2.2, DARK)), ('SoleR', 'foot_r', sole(1, 2.2, DARK)), ('ToeL', 'ball_l', toe_cap(-1, DARK)), ('ToeR', 'ball_r', toe_cap(1, DARK))],
}

# Shown only while the player wears one, so it stays a component of its own.
HELMETS = {'Cutwater': cutwater_helmet, 'Tidewall': tidewall_helmet}


def cutwater_wrist(b):
    """Dive computer on the left forearm. +X towards the hand, +Z away from the arm."""
    b.box((-3.4, -2.7, -0.8), (3.4, 2.7, 1.5), DARK, 0.5)
    b.box((-2.5, -2.0, 1.4), (2.5, 2.0, 1.75), LENS, 0.1)
    for x in (-3.0, 3.0):
        b.tube((x, -2.9, 0.4), (x, -3.5, 0.4), 0.55, PLATE, 10)
    b.box((-1.9, -5.4, -2.4), (1.9, 5.4, -0.4), DARK, 0.6)


def tidewall_wrist(b):
    """Flat forearm plate with a status light."""
    b.profile([(-9.5, -0.6), (-8.4, 1.3), (3.0, 1.3), (4.4, -0.6)], 5.6, PLATE, bevel=0.5)
    b.box((-6.6, -1.6, 1.1), (0.6, 1.6, 1.9), DARK, 0.3)
    b.box((-5.8, -0.35, 1.8), (-2.2, 0.35, 2.05), LENS, 0.05)
    b.box((-8.0, -4.6, -2.2), (-6.0, 4.6, -0.3), DARK, 0.5)


WRISTS = {'Cutwater': cutwater_wrist, 'Tidewall': tidewall_wrist}


def body_path(faction):
    return '%s/SK_Tac_%s' % (GEAR, faction)


def arms_path(faction):
    return '%s/SK_Tac_Arms_%s' % (GEAR, faction)


def skin_paths(faction):
    """Material slots of both meshes: clothing, then PLATE, SUIT, DARK and LENS of the gear."""
    return [INSTANCES + faction + '_Cloth', INSTANCES + faction + '_Plate', INSTANCES + faction + '_Suit', INSTANCES + 'Wpn_Dark', INSTANCES + faction + '_Lens']


def upright(bone_at, bone):
    """Frame in which gear is modelled. The mannequin faces +Y, so its right hand side is -X."""
    return unreal.Transform(location=bone_at(bone).translation, rotation=unreal.Rotator(pitch=0, yaw=90, roll=0))


def wrist_frame(bone_at):
    """On the thumb side of the left wrist, which is what the player sees while holding a rifle."""
    wrist, elbow, index, pinky = (bone_at(bone).translation for bone in ('hand_l', 'lowerarm_l', 'index_01_l', 'pinky_01_l'))
    along = (wrist - elbow).normal()
    outward = index - pinky
    outward = (outward - along * outward.dot(along)).normal()
    return unreal.Transform(location=wrist - along * 11.0 + outward * 5.0, rotation=MATH.make_rot_from_xz(along, outward))


def attachments(faction):
    """Gear list for the faction data asset: everything that can be put on and taken off."""
    bone_at = tailor.reference(load(MANNEQUIN))
    piece = unreal.TacGearPiece()
    props(piece, mesh=load('%s/SM_%s_Helmet' % (GEAR, faction)), bone='head', requires_helmet=True,
          offset=MATH.make_relative_transform(upright(bone_at, 'head'), bone_at('head')))
    return [piece]


def build_piece(make):
    builder = Builder()
    make(builder)
    return builder.finish(25.0, 40.0)


def build_body(faction):
    log(faction + ' body')
    source = load(MANNEQUIN)
    bone_at = tailor.reference(source)
    pieces = [(bone, build_piece(make)) for _, bone, make in MERGED[faction]]
    levels = []
    # The full mannequin has 92,000 triangles. Its second level is plenty under clothing.
    for lod, detail, budget in ((1, 1.0, None), (2, 0.6, 14000), (2, 0.3, 6000), (2, 0.0, 2400)):
        mesh = tailor.read_lod(source, lod)
        MATERIAL.enable_material_i_ds(mesh)
        MATERIAL.clear_material_i_ds(mesh, 0)
        index = tailor.dress(mesh, bone_at, detail).bone_index
        for bone, builder in pieces:
            tailor.attach(mesh, builder, upright(bone_at, bone), bone, index, 1)
        if budget:
            unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(mesh, budget, unreal.GeometryScriptSimplifyMeshOptions())
        levels.append(mesh)
    tailor.write_skeletal_mesh(levels, source, body_path(faction), [load(path) for path in skin_paths(faction)])


def build_arms(faction):
    """First-person arms: the sleeves and gloves of the same outfit at full detail."""
    log(faction + ' arms')
    source = load(MANNEQUIN)
    bone_at = tailor.reference(source)
    mesh = tailor.read_lod(source, 0)
    tailor.keep_only(mesh, ('upperarm', 'lowerarm', 'hand', 'thumb', 'index', 'middle', 'ring', 'pinky'))
    MATERIAL.enable_material_i_ds(mesh)
    MATERIAL.clear_material_i_ds(mesh, 0)
    index = tailor.dress(mesh, bone_at).bone_index
    tailor.attach(mesh, build_piece(WRISTS[faction]), wrist_frame(bone_at), 'lowerarm_twist_01_l', index, 1)
    tailor.write_skeletal_mesh([mesh], source, arms_path(faction), [load(path) for path in skin_paths(faction)])


def build():
    for faction in MERGED:
        slots = [load(path) for path in skin_paths(faction)[1:]]
        builder = Builder()
        HELMETS[faction](builder)
        write_static_mesh(builder, '%s/SM_%s_Helmet' % (GEAR, faction), slots, uv_size=25.0, smooth_angle=40.0)
        build_body(faction)
        build_arms(faction)


if __name__ == '__main__':
    build()
