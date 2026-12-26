"""Interface art: glyphs, faction emblems, the project mark and the hatch pattern.

Glyphs are white shapes on transparency, tinted by the widgets that use them. They are drawn here as polygons on a
100 x 100 grid (origin in the centre, Y up), so the whole set shares one stroke weight.
"""
import math
import os

import unreal

from tac_common import *

GLYPHS = ROOT + '/UI/Glyphs'
PATTERNS = ROOT + '/UI/Patterns'
SOLID, SOFT, CUT = 2, 3, None    # full white, dimmed, punched out


def disc(x, y, radius, kind=SOLID, start=0.0, sweep=360.0, steps=40):
    points = [(x + radius * math.cos(math.radians(start + sweep * i / steps)), y + radius * math.sin(math.radians(start + sweep * i / steps))) for i in range(steps + 1)]
    return points if sweep < 360 else points[:-1], kind


def box(x0, y0, x1, y1, kind=SOLID):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], kind


def poly(points, kind=SOLID):
    return points, kind


def turned(shape, degrees):
    points, kind = shape
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return [(x * c - y * s, x * s + y * c) for x, y in points], kind


def ring(x, y, radius, width, kind=SOLID):
    return [disc(x, y, radius, kind), disc(x, y, radius - width, CUT)]


def hexagon(radius, kind=SOLID):
    return [(radius * math.cos(math.radians(60 * i + 30)), radius * math.sin(math.radians(60 * i + 30))) for i in range(6)], kind


FRAME = [poly([(-50, -50), (-49.9, -50), (-49.9, -49.9)], CUT), poly([(50, 50), (49.9, 50), (49.9, 49.9)], CUT)]    # Pins the scale.

DRAWINGS = {
    # A head seen through a reticle.
    'Headshot': ring(0, 0, 40, 7) + [box(-4, 30, 4, 50), box(-4, -50, 4, -30), box(30, -4, 50, 4), box(-50, -4, -30, 4), disc(0, 4, 14), poly([(-9, -4), (9, -4), (7, -20), (-7, -20)])],
    # A round leaving a wall.
    'Wall': [box(-12, -46, 12, 46, SOFT), box(-48, -6, -12, 6), box(-12, -6, 12, 6, CUT), box(12, -6, 26, 6), poly([(26, -16), (48, 0), (26, 16)])],
    'Smoke': [disc(-20, -10, 22), disc(6, 8, 27), disc(28, -10, 18), box(-20, -32, 28, -12), box(-34, -44, 34, -38, SOFT)],
    # Elimination without a weapon: falls, the Core.
    'Skull': [disc(0, 8, 32), box(-17, -42, 17, -14), disc(-12, 6, 9, CUT), disc(12, 6, 9, CUT), poly([(-5, -10), (5, -10), (0, 0)], CUT), box(-7, -42, -3, -28, CUT), box(3, -42, 7, -28, CUT)],
    'Helmet': [disc(0, -8, 38, SOLID, 0, 180), box(-44, -16, 44, -8), poly([(-38, -16), (-18, -16), (-22, -34), (-36, -30)]), box(8, -8, 38, 6, CUT)],
    'Vest': [poly([(-34, 34), (-18, 44), (-10, 24), (10, 24), (18, 44), (34, 34), (30, 8), (36, -4), (34, -44), (-34, -44), (-36, -4), (-30, 8)]), box(-18, -12, 18, -6, CUT), box(-18, -30, 18, -24, CUT)],
    # A tool case with a valve wheel: it opens the Core, it does not heal.
    'PurgeKit': [box(-42, -34, 42, 22), poly([(-18, 22), (-12, 38), (12, 38), (18, 22), (10, 22), (6, 30), (-6, 30), (-10, 22)]), disc(0, -6, 21, CUT), disc(0, -6, 14), disc(0, -6, 4, CUT), box(-21, -8, 21, -4, CUT), box(-2, -27, 2, 15, CUT)],
    'Core': [hexagon(46), hexagon(36, CUT), hexagon(27), box(-30, -5, 30, 5, CUT)],
    'Star': [poly([(r * math.cos(math.radians(90 + 36 * i)), r * math.sin(math.radians(90 + 36 * i))) for i, r in enumerate([46, 20] * 5)])],
    'Chevron': [poly([(-40, 16), (0, -24), (40, 16), (40, 34), (0, -6), (-40, 34)])],
    'Lock': ring(0, 14, 22, 8) + [box(-30, -42, 30, 8), box(-4, -28, 4, -10, CUT)],
    'Check': [poly([(-40, 0), (-14, -28), (42, 28), (32, 38), (-14, -8), (-30, 10)])],
    # Cutwater: a diver's lens with the bow wave below it.
    'Cutwater': ring(0, 10, 34, 8) + [disc(0, 10, 15), poly([(-48, -24), (-16, -34), (0, -48), (16, -34), (48, -24), (48, -34), (16, -44), (0, -50), (-16, -44), (-48, -34)])],
    # Tidewall: a crenellated wall standing in a tide line.
    'Tidewall': [poly([(-40, -22), (-40, 40), (-22, 40), (-22, 24), (-9, 24), (-9, 40), (9, 40), (9, 24), (22, 24), (22, 40), (40, 40), (40, -22)]), box(-7, -22, 7, 4, CUT),
                 poly([(-48, -32), (-24, -26), (0, -34), (24, -26), (48, -32), (48, -42), (24, -36), (0, -44), (-24, -36), (-48, -42)])],
    # Locker coin: a rimmed disc stamped with a wave.
    'Coin': ring(0, 0, 46, 8) + [disc(0, 0, 34, SOFT), poly([(-24, -4), (-12, 8), (0, -2), (12, 10), (24, -2), (24, -12), (12, 0), (0, -12), (-12, -2), (-24, -14)], CUT)],
    # Sealed case: a box with a clasp and a pressure valve on the lid.
    'Case': [box(-44, -36, 44, 20), box(-44, 20, 44, 30, SOFT), box(-10, 6, 10, 30, CUT), box(-6, 10, 6, 26), box(-48, -6, -44, 2, SOFT), box(44, -6, 48, 2, SOFT), disc(0, 40, 7), box(-2, 30, 2, 36)],
    # Project mark: a closed harbour ring with one gate broken open.
    'Mark': ring(0, 0, 47, 11) + [turned(box(20, -9, 60, 9, CUT), -35), turned(poly([(8, -7), (46, -7), (54, 0), (46, 7), (8, 7)]), -35), box(-18, -3.5, 12, 3.5, SOFT)],
}


def build_glyphs():
    for name, shapes in DRAWINGS.items():
        log('glyph ' + name)
        drawing = Builder()
        drawing.silhouette = FRAME + shapes
        write_icon(drawing, GLYPHS + '/T_Glyph_' + name, 128, 128, 4)


def build_patterns():
    """Diagonal hatch, the recurring texture of plates and progress bars. Tiles in both directions."""
    log('patterns')
    size = 32
    pixels = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            distance = abs(((x + y) % 16) - 8)
            alpha = max(0.0, min(1.0, 4.5 - distance))
            i = (y * size + x) * 4
            pixels[i:i + 4] = bytes((255, 255, 255, int(alpha * 255)))
    source = os.path.join(WORK_DIR, 'interface', 'T_UI_Hatch.png')
    write_png(source, size, size, pixels)
    save(import_file(source, PATTERNS + '/T_UI_Hatch', compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI,
                     mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, srgb=True, address_x=unreal.TextureAddress.TA_WRAP, address_y=unreal.TextureAddress.TA_WRAP))

    # Soft horizontal falloff behind banners.
    width = 256
    pixels = bytearray(width * 4 * 4)
    for y in range(4):
        for x in range(width):
            edge = min(x, width - 1 - x) / (width * 0.34)
            alpha = min(1.0, edge)
            i = (y * width + x) * 4
            pixels[i:i + 4] = bytes((255, 255, 255, int(alpha * alpha * (3 - 2 * alpha) * 255)))
    source = os.path.join(WORK_DIR, 'interface', 'T_UI_Fade.png')
    write_png(source, width, 4, pixels)
    save(import_file(source, PATTERNS + '/T_UI_Fade', compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI,
                     mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, srgb=True))


def build():
    build_glyphs()
    build_patterns()


if __name__ == '__main__':
    build()
