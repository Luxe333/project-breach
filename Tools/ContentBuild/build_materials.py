"""Procedural textures, master materials, material instances and physical materials."""
import math
import os
import random

import unreal

from tac_common import *

MEL = unreal.MaterialEditingLibrary
TEX = ROOT + '/Art/Textures'
MAT = ROOT + '/Art/Materials'
PHYS = ROOT + '/Art/Physics'

SURFACES = ['Concrete', 'SolidMetal', 'SheetMetal', 'Wood', 'Glass', 'Dirt', 'Water', 'Flesh', 'Rubber', 'Grate']


# ----------------------------------------------------------------------------------------------------------------------
# Textures
# ----------------------------------------------------------------------------------------------------------------------

def tileable_noise(size, cells, seed):
    """Value noise that repeats after `size` pixels."""
    rng = random.Random(seed)
    grid = [[rng.random() for _ in range(cells)] for _ in range(cells)]
    step = size / cells
    smooth = [(lambda t: t * t * (3 - 2 * t))((i % step) / step) for i in range(size)]
    index = [int(i / step) % cells for i in range(size)]
    rows = []
    for y in range(size):
        top, bottom, fy = grid[index[y]], grid[(index[y] + 1) % cells], smooth[y]
        line = [top[c] * (1 - fy) + bottom[c] * fy for c in range(cells)]
        rows.append([line[index[x]] * (1 - smooth[x]) + line[(index[x] + 1) % cells] * smooth[x] for x in range(size)])
    return rows


def fractal(size, base_cells, octaves, seed, gain=0.5):
    total = [[0.0] * size for _ in range(size)]
    amplitude, norm = 1.0, 0.0
    for octave in range(octaves):
        layer = tileable_noise(size, base_cells * 2 ** octave, seed + octave * 17)
        norm += amplitude
        for y in range(size):
            row, source = total[y], layer[y]
            for x in range(size):
                row[x] += source[x] * amplitude
        amplitude *= gain
    return [[value / norm for value in row] for row in total]


def contrast(rows, low, high):
    span = high - low
    return [[min(1.0, max(0.0, (v - low) / span)) for v in row] for row in rows]


def import_mask(name, channels, size):
    pixels = bytearray(size * size * 4)
    for y in range(size):
        rows = [c[y] for c in channels]
        for x in range(size):
            i = (y * size + x) * 4
            for c in range(3):
                pixels[i + c] = int(rows[c][x] * 255)
            pixels[i + 3] = 255
    source = os.path.join(WORK_DIR, 'textures', name + '.png')
    write_png(source, size, size, pixels)
    texture = import_file(source, TEX + '/' + name, srgb=False, compression_settings=unreal.TextureCompressionSettings.TC_MASKS)
    save(texture)
    return texture


def import_normal(name, height, size, strength):
    """Height field to tangent space normal map."""
    pixels = bytearray(size * size * 4)
    for y in range(size):
        up, here, down = height[(y - 1) % size], height[y], height[(y + 1) % size]
        for x in range(size):
            dx = (here[(x + 1) % size] - here[(x - 1) % size]) * strength
            dy = (down[x] - up[x]) * strength
            inv = 1.0 / math.sqrt(dx * dx + dy * dy + 1.0)
            i = (y * size + x) * 4
            pixels[i] = int((-dx * inv * 0.5 + 0.5) * 255)
            pixels[i + 1] = int((-dy * inv * 0.5 + 0.5) * 255)
            pixels[i + 2] = int((inv * 0.5 + 0.5) * 255)
            pixels[i + 3] = 255
    source = os.path.join(WORK_DIR, 'textures', name + '.png')
    write_png(source, size, size, pixels)
    texture = import_file(source, TEX + '/' + name, srgb=False, compression_settings=unreal.TextureCompressionSettings.TC_NORMALMAP)
    save(texture)
    return texture


def build_textures():
    size = 512
    log('textures')
    # R: broad grime, G: fine grain, B: vertical streaks (rain, rust).
    grime = contrast(fractal(size, 3, 5, 11), 0.3, 0.72)
    grain = fractal(size, 32, 3, 23, 0.6)
    columns = tileable_noise(size, 64, 31)[0]
    broad = fractal(size, 4, 3, 37)
    streaks = [[min(1.0, max(0.0, columns[x] * 1.5 - 0.55 + (broad[y][x] - 0.5) * 1.1)) for x in range(size)] for y in range(size)]
    import_mask('T_Tac_Wear', [grime, grain, streaks], size)

    rough = fractal(size, 8, 5, 41, 0.55)
    pits = contrast(fractal(size, 24, 2, 47), 0.18, 0.4)
    import_normal('T_Tac_Concrete_N', [[rough[y][x] * 0.8 + pits[y][x] * 0.5 for x in range(size)] for y in range(size)], size, 2.2)

    # Trapezoid ribs, eight per tile, for containers and cladding.
    def rib(x):
        t = (x * 8.0 / size) % 1.0
        return max(0.0, min(1.0, (0.5 - abs(t - 0.5)) * 5.0 - 0.75))
    profile = [rib(x) for x in range(size)]
    import_normal('T_Tac_Ribs_N', [[profile[x] for x in range(size)] for _ in range(size)], size, 9.0)

    # Raised lozenges of a non-slip walkway.
    def tread(x, y):
        best = 0.0
        for dx, dy, turn in ((0.25, 0.25, 1), (0.75, 0.75, 1), (0.75, 0.25, -1), (0.25, 0.75, -1)):
            u, v = (x * 8.0 / size) % 1.0 - dx, (y * 8.0 / size) % 1.0 - dy
            a, b = (u + v * turn) * 0.7071, (v - u * turn) * 0.7071
            best = max(best, 1.0 - (a / 0.2) ** 2 - (b / 0.06) ** 2)
        return min(1.0, best * 3.0) if best > 0 else 0.0
    cell = size // 8
    tile = [[tread(x, y) for x in range(cell)] for y in range(cell)]
    import_normal('T_Tac_Tread_N', [[tile[y % cell][x % cell] for x in range(size)] for y in range(size)], size, 3.0)

    # Bullet hole: dark centre, chipped rim. Alpha is the mask.
    hole = 128
    rng = random.Random(5)
    wobble = [rng.uniform(0.75, 1.25) for _ in range(24)]
    pixels = bytearray(hole * hole * 4)
    for y in range(hole):
        for x in range(hole):
            dx, dy = (x + 0.5) / hole * 2 - 1, (y + 0.5) / hole * 2 - 1
            radius = math.hypot(dx, dy)
            angle = (math.atan2(dy, dx) / (2 * math.pi) % 1.0) * 24
            edge = wobble[int(angle) % 24] * (1 - angle % 1) + wobble[(int(angle) + 1) % 24] * (angle % 1)
            rim = radius / (0.62 * edge)
            shade = 10 if radius < 0.26 else int(60 + 90 * min(1.0, max(0.0, (radius - 0.26) * 3)))
            alpha = 1.0 if rim < 0.6 else max(0.0, 1.0 - (rim - 0.6) / 0.5)
            i = (y * hole + x) * 4
            pixels[i:i + 4] = bytes((shade, shade, shade, int(alpha * 235)))
    source = os.path.join(WORK_DIR, 'textures', 'T_Tac_BulletHole.png')
    write_png(source, hole, hole, pixels)
    save(import_file(source, TEX + '/T_Tac_BulletHole', srgb=True))


# ----------------------------------------------------------------------------------------------------------------------
# Master materials
# ----------------------------------------------------------------------------------------------------------------------

class Graph:
    """Small wrapper that places nodes automatically."""

    def __init__(self, path, **settings):
        self.material, created = ensure_asset(path, unreal.Material, unreal.MaterialFactoryNew())
        if not created:
            MEL.delete_all_material_expressions(self.material)
        props(self.material, **settings)
        self.count = 0

    def node(self, kind, **values):
        self.count += 1
        expression = MEL.create_material_expression(self.material, kind, -1600 + (self.count % 8) * 190, (self.count // 8) * 220)
        props(expression, **values)
        return expression

    def scalar(self, name, default, group='Surface'):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default, group=group)

    def vector(self, name, default, group='Surface'):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=default, group=group)

    def texture(self, name, default, sampler, uv=None, group='Textures'):
        node = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=default, sampler_type=sampler, group=group)
        if uv:
            self.link(uv, node, 'UVs')
        return node

    def custom(self, code, output, inputs, description):
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        node = self.node(unreal.MaterialExpressionCustom, code=code, output_type=output, description=description, inputs=pins)
        for name, source in inputs.items():
            source, pin = source if isinstance(source, tuple) else (source, '')
            self.link(source, node, name, pin)
        return node

    def link(self, source, target, target_pin='', source_pin=''):
        if not MEL.connect_material_expressions(source, source_pin, target, target_pin):
            raise RuntimeError('cannot connect %s.%s to %s.%s' % (source.get_name(), source_pin, target.get_name(), target_pin))

    def output(self, source, prop, pin=''):
        if not MEL.connect_material_property(source, pin, prop):
            raise RuntimeError('cannot connect %s to %s' % (source.get_name(), prop))

    def done(self):
        MEL.recompile_material(self.material)
        save(self.material)
        return self.material


FLOAT1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
FLOAT2 = unreal.CustomMaterialOutputType.CMOT_FLOAT2
FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
MP = unreal.MaterialProperty
SAMPLER = unreal.MaterialSamplerType


def build_master_materials():
    wear = load(TEX + '/T_Tac_Wear')
    concrete_n = load(TEX + '/T_Tac_Concrete_N')

    # ---- World surface. UVs come from the world position along the dominant axis of the face, so level blocks can be
    # scaled freely without stretching and neighbouring pieces line up.
    log('M_Tac_World')
    g = Graph(MAT + '/M_Tac_World')
    position = g.node(unreal.MaterialExpressionWorldPosition)
    normal = g.node(unreal.MaterialExpressionVertexNormalWS)
    uv = g.custom('float3 a = abs(N);\nfloat2 uv = a.z > max(a.x, a.y) ? P.xy : (a.x > a.y ? float2(P.y, -P.z) : float2(P.x, -P.z));\nreturn uv / 100.0;',
                  FLOAT2, {'P': position, 'N': normal}, 'WorldUV')
    detail_uv = g.custom('return UV * Tiling;', FLOAT2, {'UV': uv, 'Tiling': g.scalar('DetailTiling', 0.5)}, 'DetailUV')
    wear_uv = g.custom('return UV * 0.13;', FLOAT2, {'UV': uv}, 'WearUV')
    grain_uv = g.custom('return UV * 0.9;', FLOAT2, {'UV': uv}, 'GrainUV')
    wear_map = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, wear_uv)
    grain_map = g.texture('GrainMap', wear, SAMPLER.SAMPLERTYPE_MASKS, grain_uv)
    normal_map = g.texture('DetailNormal', concrete_n, SAMPLER.SAMPLERTYPE_NORMAL, detail_uv)
    base = g.custom(
        'float grime = saturate(W.r * GrimeAmount + W.b * Streaks * saturate(1.0 - abs(N.z) * 2.0));\n'
        'float3 c = lerp(Tint.rgb, Grime.rgb, grime);\n'
        '// Coloured band at a fixed height: readable call-outs without textures.\n'
        'float band = step(BandHeight - BandWidth, P.z) * step(P.z, BandHeight) * saturate(1.0 - abs(N.z) * 4.0);\n'
        'c = lerp(c, Band.rgb * (1.0 - 0.35 * grime), band * Band.a);\n'
        'return c * (0.86 + 0.28 * G.g);',
        FLOAT3, {'W': (wear_map, 'RGB'), 'G': (grain_map, 'RGB'), 'N': normal, 'P': position,
                 'Tint': g.vector('Tint', color('8C8F90')), 'Grime': g.vector('GrimeColor', color('3B3833')),
                 'GrimeAmount': g.scalar('GrimeAmount', 0.55), 'Streaks': g.scalar('StreakAmount', 0.4),
                 'Band': (g.vector('BandColor', unreal.LinearColor(1, 0.4, 0.05, 0)), 'RGBA'),
                 'BandHeight': g.scalar('BandHeight', 140.0), 'BandWidth': g.scalar('BandWidth', 18.0)}, 'BaseColor')
    rough = g.custom('return saturate(R + (G.g - 0.5) * 0.25 + W.r * 0.12);', FLOAT1,
                     {'R': g.scalar('Roughness', 0.8), 'G': (grain_map, 'RGB'), 'W': (wear_map, 'RGB')}, 'Roughness')
    metal = g.custom('return M * saturate(1.0 - W.r * 0.7);', FLOAT1, {'M': g.scalar('Metallic', 0.0), 'W': (wear_map, 'RGB')}, 'Metallic')
    # The normal map lives in the same projected frame, so build the world normal directly instead of using tangents.
    bent = g.custom('float3 a = abs(N);\nfloat3 t = T * float3(Strength, Strength, 1);\nfloat3 r;\n'
                    'if (a.z > max(a.x, a.y)) r = float3(t.x, t.y, t.z * sign(N.z));\n'
                    'else if (a.x > a.y) r = float3(t.z * sign(N.x), t.x, -t.y);\n'
                    'else r = float3(t.x, t.z * sign(N.y), -t.y);\nreturn normalize(r + N * 0.35);',
                    FLOAT3, {'N': normal, 'T': (normal_map, 'RGB'), 'Strength': g.scalar('NormalStrength', 0.6)}, 'WorldNormal')
    props(g.material, tangent_space_normal=False)
    g.output(base, MP.MP_BASE_COLOR)
    g.output(rough, MP.MP_ROUGHNESS)
    g.output(metal, MP.MP_METALLIC)
    g.output(bent, MP.MP_NORMAL)
    g.output(g.scalar('Specular', 0.4), MP.MP_SPECULAR)
    g.done()

    # ---- Object surface: weapons, gear, props. Uses mesh UVs.
    log('M_Tac_Object')
    g = Graph(MAT + '/M_Tac_Object')
    props(g.material, used_with_skeletal_mesh=True)
    coords = g.node(unreal.MaterialExpressionTextureCoordinate, u_tiling=2.0, v_tiling=2.0)
    wear_map = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, coords)
    base = g.custom('return lerp(Tint.rgb, Wear.rgb, saturate(W.r * Amount)) * (0.88 + 0.24 * W.g);', FLOAT3,
                    {'W': (wear_map, 'RGB'), 'Tint': g.vector('Tint', color('3A4147')), 'Wear': g.vector('WearColor', color('6C7074')),
                     'Amount': g.scalar('WearAmount', 0.35)}, 'BaseColor')
    rough = g.custom('return saturate(R + (W.g - 0.5) * 0.3);', FLOAT1, {'R': g.scalar('Roughness', 0.55), 'W': (wear_map, 'RGB')}, 'Roughness')
    emissive = g.custom('return Glow.rgb * Strength;', FLOAT3, {'Glow': g.vector('GlowColor', unreal.LinearColor(0, 0, 0, 1)), 'Strength': g.scalar('GlowStrength', 0.0)}, 'Emissive')
    g.output(base, MP.MP_BASE_COLOR)
    g.output(rough, MP.MP_ROUGHNESS)
    g.output(g.scalar('Metallic', 0.2), MP.MP_METALLIC)
    g.output(emissive, MP.MP_EMISSIVE_COLOR)
    g.done()

    # ---- Clothing of the characters. Where one garment ends and the next begins is stored in the vertex colours as a
    # ramp around 0.5 (R boots, G gloves, B trousers, black = jacket), which gives sharp hems on a coarse mesh and lets
    # a whole outfit share one draw call.
    log('M_Tac_Cloth')
    g = Graph(MAT + '/M_Tac_Cloth')
    props(g.material, used_with_skeletal_mesh=True)
    regions = g.node(unreal.MaterialExpressionVertexColor)
    wear_map = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, g.node(unreal.MaterialExpressionTextureCoordinate, u_tiling=3.0, v_tiling=3.0))
    weave_map = g.texture('WeaveMap', wear, SAMPLER.SAMPLERTYPE_MASKS, g.node(unreal.MaterialExpressionTextureCoordinate, u_tiling=22.0, v_tiling=22.0))
    pick = 'float3 m = smoothstep(0.47, 0.53, V);\n'
    base = g.custom(
        pick + 'float3 c = lerp(Jacket.rgb, Trousers.rgb, m.b);\n'
        'c = lerp(c, Boots.rgb, m.r);\nc = lerp(c, Gloves.rgb, m.g);\n'
        '// A narrow hem along the top of gloves and boots.\n'
        'c = lerp(c, Trim.rgb, saturate(m.g * step(V.g, 0.64) + m.r * step(V.r, 0.6)));\n'
        'c = lerp(c, Dust.rgb, saturate(W.r * DustAmount * (0.6 + 0.5 * m.b)));\n'
        'return c * (0.78 + 0.3 * W.g + 0.14 * F.g);',
        FLOAT3, {'V': (regions, 'RGB'), 'W': (wear_map, 'RGB'), 'F': (weave_map, 'RGB'), 'Jacket': g.vector('JacketColor', color('2A2D30')), 'Trousers': g.vector('TrouserColor', color('3B3A33')),
                 'Boots': g.vector('BootColor', color('17181A')), 'Gloves': g.vector('GloveColor', color('1D2225')), 'Trim': g.vector('TrimColor', color('0F1011')),
                 'Dust': g.vector('DustColor', color('6B6254')), 'DustAmount': g.scalar('DustAmount', 0.35)}, 'BaseColor')
    rough = g.custom(pick + 'return saturate(lerp(0.86, 0.5, max(m.r, m.g)) + (F.g - 0.5) * 0.25);', FLOAT1, {'V': (regions, 'RGB'), 'F': (weave_map, 'RGB')}, 'Roughness')
    g.output(base, MP.MP_BASE_COLOR)
    g.output(rough, MP.MP_ROUGHNESS)
    g.output(g.node(unreal.MaterialExpressionConstant, r=0.3), MP.MP_SPECULAR)
    g.done()

    # ---- Smoke puffs. Opaque core, dithered rim: no sorting, no overdraw spikes, identical on every quality level.
    log('M_Tac_Smoke')
    g = Graph(MAT + '/M_Tac_Smoke', blend_mode=unreal.BlendMode.BLEND_MASKED, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    props(g.material, used_with_instanced_static_meshes=True, dither_opacity_mask=True)
    position = g.node(unreal.MaterialExpressionWorldPosition)
    normal = g.node(unreal.MaterialExpressionVertexNormalWS)
    camera = g.node(unreal.MaterialExpressionCameraVectorWS)
    time = g.node(unreal.MaterialExpressionTime)
    noise_uv = g.custom('return P.xy * 0.004 + P.z * 0.003 + T * float2(0.013, 0.009);', FLOAT2, {'P': position, 'T': time}, 'NoiseUV')
    noise = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, noise_uv)
    # Mostly one broad shade with slow drifting patches. Shading every puff by its own normal would show the spheres.
    broad_uv = g.custom('return P.xy * 0.0016 + P.z * 0.0021 + T * 0.004;', FLOAT2, {'P': position, 'T': time}, 'BroadUV')
    broad = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, broad_uv)
    shade = g.custom('float light = saturate(N.z * 0.5 + 0.5);\nreturn Tint.rgb * lerp(0.8, 1.0, light) * (0.72 + 0.34 * W.r + 0.3 * (B.g - 0.5));', FLOAT3,
                     {'N': normal, 'Tint': g.vector('Tint', color('B9BDBE')), 'W': (noise, 'RGB'), 'B': (broad, 'RGB')}, 'Shade')
    mask = g.custom('float facing = abs(dot(N, V));\nreturn saturate(facing * 1.9 - 0.2 + (W.r - 0.5) * 1.5);', FLOAT1,
                    {'N': normal, 'V': camera, 'W': (noise, 'RGB')}, 'Rim')
    g.output(shade, MP.MP_EMISSIVE_COLOR)
    g.output(mask, MP.MP_OPACITY_MASK)
    # Ragged outline: push the surface in and out with the same noise.
    ragged = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, noise_uv)
    props(ragged, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=2)      # Vertex shaders have no derivatives.
    g.output(g.custom('return N * (W.r - 0.4) * 36.0;', FLOAT3, {'N': normal, 'W': (ragged, 'RGB')}, 'Ragged'), MP.MP_WORLD_POSITION_OFFSET)
    g.done()

    # ---- Bullet hole decal.
    log('M_Tac_BulletHole')
    g = Graph(MAT + '/M_Tac_BulletHole', material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    hole = g.texture('Hole', load(TEX + '/T_Tac_BulletHole'), SAMPLER.SAMPLERTYPE_COLOR)
    g.output(hole, MP.MP_BASE_COLOR, 'RGB')
    g.output(hole, MP.MP_OPACITY, 'A')
    g.output(g.node(unreal.MaterialExpressionConstant, r=0.95), MP.MP_ROUGHNESS)
    g.done()

    # ---- Particles: soft additive and soft alpha discs, no textures needed.
    for name, blend, body in (
            ('M_Tac_ParticleGlow', unreal.BlendMode.BLEND_ADDITIVE, 'float d = length(UV - 0.5) * 2.0;\nreturn pow(saturate(1.0 - d), 2.2);'),
            ('M_Tac_ParticleSoft', unreal.BlendMode.BLEND_TRANSLUCENT, 'float d = length(UV - 0.5) * 2.0;\n// The window makes sure nothing is left at the edge of the quad.\nreturn smoothstep(1.0, 0.15, d + (W.r - 0.5) * 0.7) * 0.85 * saturate((1.0 - d) * 3.5);')):
        log(name)
        g = Graph(MAT + '/' + name, blend_mode=blend, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
        props(g.material, used_with_niagara_sprites=True, used_with_niagara_ribbons=True, used_with_niagara_mesh_particles=True)
        coords = g.node(unreal.MaterialExpressionTextureCoordinate)
        particle = g.node(unreal.MaterialExpressionParticleColor)
        inputs = {'UV': coords}
        if 'W.r' in body:
            inputs['W'] = (g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, coords), 'RGB')
        disc = g.custom(body, FLOAT1, inputs, 'Disc')
        g.output(g.custom('return C * D;' if blend == unreal.BlendMode.BLEND_ADDITIVE else 'return C;', FLOAT3,
                          {'C': (particle, 'RGB'), 'D': disc} if blend == unreal.BlendMode.BLEND_ADDITIVE else {'C': (particle, 'RGB')}, 'Color'), MP.MP_EMISSIVE_COLOR)
        g.output(g.custom('return A * D;', FLOAT1, {'A': (particle, 'A'), 'D': disc}, 'Alpha'), MP.MP_OPACITY)
        g.done()


# ----------------------------------------------------------------------------------------------------------------------
# Instances
# ----------------------------------------------------------------------------------------------------------------------

def instance(name, parent, vectors=None, scalars=None, textures=None, phys=None, folder=MAT + '/Instances'):
    asset, _ = ensure_asset(folder + '/' + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(asset, load(MAT + '/' + parent))
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(asset, key, value)
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(asset, key, value)
    for key, value in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(asset, key, load(TEX + '/' + value))
    if phys:
        asset.set_editor_property('phys_material', load(PHYS + '/PM_' + phys))
    MEL.update_material_instance(asset)
    save(asset)
    return asset


def build_physical_materials():
    for index, name in enumerate(SURFACES, 1):
        asset, _ = ensure_asset(PHYS + '/PM_' + name, unreal.PhysicalMaterial, unreal.PhysicalMaterialFactoryNew())
        asset.set_editor_property('surface_type', getattr(unreal.PhysicalSurface, 'SURFACE_TYPE%d' % index))
        save(asset)


def world(name, tint, phys, rough=0.8, metal=0.0, normal='T_Tac_Concrete_N', tiling=0.5, strength=0.6, grime=0.55, streaks=0.4, band=None, grime_color='3B3833', spec=0.4):
    vectors = {'Tint': color(tint), 'GrimeColor': color(grime_color)}
    if band:
        vectors['BandColor'] = color(band, 1.0)
    return instance('MI_' + name, 'M_Tac_World', vectors,
                    {'Roughness': rough, 'Metallic': metal, 'DetailTiling': tiling, 'NormalStrength': strength, 'GrimeAmount': grime,
                     'StreakAmount': streaks, 'Specular': spec}, {'DetailNormal': normal}, phys)


def thing(name, tint, rough=0.55, metal=0.2, wear=0.35, wear_color='6C7074', glow=None, strength=0.0, phys=None):
    vectors = {'Tint': color(tint), 'WearColor': color(wear_color)}
    if glow:
        vectors['GlowColor'] = color(glow)
    return instance('MI_' + name, 'M_Tac_Object', vectors, {'Roughness': rough, 'Metallic': metal, 'WearAmount': wear, 'GlowStrength': strength}, None, phys)


def outfit(name, jacket, trousers, gloves, boots, trim, dust='6B6254', amount=0.35):
    return instance('MI_' + name + '_Cloth', 'M_Tac_Cloth', {'JacketColor': color(jacket), 'TrouserColor': color(trousers), 'GloveColor': color(gloves),
                                                             'BootColor': color(boots), 'TrimColor': color(trim), 'DustColor': color(dust)}, {'DustAmount': amount})


def build_instances():
    log('instances')
    # Level surfaces. Neutral greys carry the architecture; saturated colours are reserved for orientation.
    world('Concrete', '9A9B97', 'Concrete')
    world('ConcreteDark', '6A6C6C', 'Concrete', grime=0.7)
    world('ConcreteLight', 'B9B8B0', 'Concrete', grime=0.45)
    world('ConcretePump', 'A3A9A6', 'Concrete', band='1E9C97')      # teal band: Pumphouse
    world('ConcreteGantry', 'ABA69B', 'Concrete', band='E0912A')    # amber band: Gantry
    world('ConcreteMid', '9DA0A4', 'Concrete', band='5C6F8C')       # slate band: centre
    world('Asphalt', '4A4B4C', 'Concrete', rough=0.92, tiling=0.8, grime=0.35)
    world('Yard', '77756F', 'Concrete', rough=0.9, tiling=0.35, grime=0.65)
    world('Dirt', '6E5F4B', 'Dirt', rough=0.95, tiling=0.4, strength=1.0)
    world('Cladding', '7F8B91', 'SheetMetal', rough=0.5, metal=0.5, normal='T_Tac_Ribs_N', tiling=0.5, strength=1.0, streaks=0.7, grime_color='5A4030')
    world('CladdingDark', '4C575E', 'SheetMetal', rough=0.5, metal=0.5, normal='T_Tac_Ribs_N', tiling=0.5, strength=1.0, streaks=0.6, grime_color='3F3028')
    for name, tint in (('Rust', '9A4A2C'), ('Navy', '2F4A66'), ('Ochre', 'B98A33'), ('Moss', '55694A'), ('Bone', 'B5B1A4'), ('Teal', '2C7A78')):
        world('Container' + name, tint, 'SheetMetal', rough=0.55, metal=0.25, normal='T_Tac_Ribs_N', tiling=0.4, strength=1.0, streaks=0.8, grime=0.5, grime_color='4A3526')
    world('Steel', '6B7278', 'SolidMetal', rough=0.42, metal=0.8, strength=0.2, grime=0.4)
    world('SteelDark', '3D4348', 'SolidMetal', rough=0.45, metal=0.8, strength=0.2, grime=0.4)
    world('Tread', '596067', 'Grate', rough=0.45, metal=0.8, normal='T_Tac_Tread_N', tiling=0.8, strength=1.0, grime=0.4, streaks=0.0)
    world('Wood', '8F6B43', 'Wood', rough=0.75, normal='T_Tac_Ribs_N', tiling=0.25, strength=0.25, grime=0.5)
    world('Rubber', '2A2B2C', 'Rubber', rough=0.9, grime=0.2)
    world('PaintAmber', 'D98E24', 'SolidMetal', rough=0.5, metal=0.1, strength=0.15, grime=0.35)
    world('PaintTeal', '1F8F8A', 'SolidMetal', rough=0.5, metal=0.1, strength=0.15, grime=0.35)
    world('PaintRed', 'A83A2B', 'SolidMetal', rough=0.5, metal=0.1, strength=0.15, grime=0.35)
    world('PaintWhite', 'CFCFC8', 'SolidMetal', rough=0.5, metal=0.1, strength=0.15, grime=0.35)

    # Weapons: marine coatings. Slot 0 body, 1 metal, 2 accent, 3 dark, 4 optics.
    thing('Wpn_Metal', '4D5358', rough=0.38, metal=0.9, wear=0.45, wear_color='8B9196')
    thing('Wpn_Dark', '17191B', rough=0.7, metal=0.1, wear=0.2, wear_color='3A3D40')
    thing('Wpn_Optic', '0D1A20', rough=0.08, metal=0.0, wear=0.0, glow='1B5C66', strength=0.35)
    for name, tint in (('Slate', '39434B'), ('Sand', '8C7C5E'), ('Kelp', '3F4C41'), ('Hull', '56606A'), ('Rust', '6E3F2C'), ('Bone', 'A8A496'), ('Ink', '25303B')):
        thing('Wpn_' + name, tint, rough=0.6, metal=0.05, wear=0.4, wear_color='7C8184')
    for name, tint in (('Amber', 'E08A1E'), ('Teal', '1FA39C'), ('Red', 'C2412D'), ('Lime', '9DB83A'), ('White', 'D6D6CE')):
        thing('Wpn_Accent' + name, tint, rough=0.5, metal=0.0, wear=0.25)

    # Factions.
    outfit('Cutwater', '2B2E31', '45443B', 'C4561E', '1A1B1C', '141414')
    outfit('Tidewall', '4A5D69', '2A3640', '23292D', '16191C', '2FA39C', '8A9496', 0.22)
    thing('Cutwater_Suit', '3A2A22', rough=0.8, metal=0.0, wear=0.3, wear_color='5A4536')
    thing('Cutwater_Plate', 'C0571F', rough=0.6, metal=0.05, wear=0.45, wear_color='6A3A20')
    thing('Cutwater_Lens', '2A0E06', rough=0.1, metal=0.0, wear=0.0, glow='FF6A1A', strength=2.5)
    thing('Tidewall_Suit', '2C3B44', rough=0.8, metal=0.0, wear=0.3, wear_color='4B5A63')
    thing('Tidewall_Plate', 'C9D3D3', rough=0.5, metal=0.05, wear=0.35, wear_color='7C8B8D')
    thing('Tidewall_Lens', '06262A', rough=0.1, metal=0.0, wear=0.0, glow='35E0D6', strength=2.5)

    # Objective and lights.
    thing('Core_Shell', '2B3036', rough=0.4, metal=0.7, wear=0.4)
    thing('Core_Glow', '200800', rough=0.3, metal=0.0, wear=0.0, glow='FF5A14', strength=12.0)
    thing('LampWarm', 'FFF1DC', rough=0.4, metal=0.0, wear=0.0, glow='FFD9A0', strength=9.0)
    thing('LampCold', 'EAF6FF', rough=0.4, metal=0.0, wear=0.0, glow='BFE4FF', strength=9.0)
    thing('Screen', '081C22', rough=0.25, metal=0.0, wear=0.0, glow='3FC9C0', strength=0.9)
    thing('SignC', '0A2A29', rough=0.5, metal=0.0, wear=0.0, glow='2BE0D4', strength=4.0)
    thing('SignD', '2A1C06', rough=0.5, metal=0.0, wear=0.0, glow='FFA52E', strength=4.0)


def build():
    build_textures()
    build_physical_materials()
    build_master_materials()
    build_instances()


if __name__ == '__main__':
    build()
