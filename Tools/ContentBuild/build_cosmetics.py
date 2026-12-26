"""Weapon finishes: the pattern materials, one instance per finish, the finish and case assets and their catalog.

Runs after `weapons` (icons and their frames) and `data` (the weapons the finishes belong to). The table of finishes is
in cosmetics.py.
"""
import json
import os

import unreal

import cosmetics
from build_materials import FLOAT1, FLOAT3, MP, SAMPLER, Graph, MAT, TEX
from tac_common import *

SKIN_MI = MAT + '/Skins'
DATA = ROOT + '/Data/Cosmetics'
ITEMS = ROOT + '/Data/Items/DA_'
ICONS = ROOT + '/UI/Icons/T_Icon_'
SOUND = ROOT + '/Audio/MS_'

# Shared by the surface and the interface material, so a preview shows exactly the pattern of the weapon.
# Inputs: P position in cm (mesh space), pattern parameters, Clock in seconds. Returns (A/B blend, C blend, glow).
PATTERN = r'''
struct Fn
{
    float h(float3 p)
    {
        p = frac(p * 0.3183099 + 0.1);
        p *= 17.0;
        return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
    }
    float noise(float3 x)
    {
        float3 i = floor(x);
        float3 f = frac(x);
        f = f * f * (3.0 - 2.0 * f);
        float a = lerp(lerp(h(i), h(i + float3(1, 0, 0)), f.x), lerp(h(i + float3(0, 1, 0)), h(i + float3(1, 1, 0)), f.x), f.y);
        float b = lerp(lerp(h(i + float3(0, 0, 1)), h(i + float3(1, 0, 1)), f.x), lerp(h(i + float3(0, 1, 1)), h(i + float3(1, 1, 1)), f.x), f.y);
        return lerp(a, b, f.z);
    }
    float fbm(float3 x)
    {
        float v = 0.0;
        float a = 0.5;
        for (int o = 0; o < 4; ++o)
        {
            v += a * noise(x);
            x = x * 2.03 + 17.1;
            a *= 0.5;
        }
        return v / 0.9375;
    }
    float3 cells(float3 x)
    {
        float3 i = floor(x);
        float3 f = frac(x);
        float d1 = 8.0;
        float d2 = 8.0;
        float id = 0.0;
        for (int z = -1; z <= 1; ++z)
        for (int y = -1; y <= 1; ++y)
        for (int k = -1; k <= 1; ++k)
        {
            float3 g = float3(k, y, z);
            float3 o = float3(h(i + g), h(i + g + 31.7), h(i + g + 71.3));
            float d = length(g + o - f);
            if (d < d1) { d2 = d1; d1 = d; id = h(i + g + 5.3); }
            else if (d < d2) { d2 = d; }
        }
        return float3(d1, d2, id);
    }
};
Fn fn;
float3 p = P * Scale;
float3 d = normalize(Dir.xyz + float3(1e-5, 0.0, 0.0));
float t = 0.0;
float c = 0.0;
float glow = 0.0;
int mode = (int)round(Pattern);
if (mode == 1)
{
    float n = fn.fbm(p + Warp * fn.fbm(p * 0.5 + 7.0));
    float w = fwidth(n) * Sharp + 1e-4;
    t = smoothstep(Balance - w, Balance + w, n);
    float m = fn.fbm(p * 1.9 + 41.0);
    float wm = fwidth(m) * Sharp + 1e-4;
    c = smoothstep(0.64 - wm, 0.64 + wm, m) * step(0.001, Bands);
}
else if (mode == 2)
{
    float s = dot(P, d) * Scale + Warp * fn.fbm(p * 0.6);
    float tri = abs(frac(s) - 0.5) * 2.0;
    float w = fwidth(s) * 2.0 * Sharp + 1e-4;
    t = smoothstep(Balance - w, Balance + w, tri);
}
else if (mode == 3)
{
    float3 v = fn.cells(p + Warp * fn.noise(p * 0.5));
    float edge = v.y - v.x;
    float w = fwidth(edge) * Sharp + 1e-4;
    glow = 1.0 - smoothstep(Balance - w, Balance + w, edge);
    t = v.z;
    c = glow;
}
else if (mode == 4)
{
    float s = dot(P, d) * Scale + Balance + Warp * (fn.fbm(p * 3.0) - 0.5);
    t = saturate(s);
    c = (1.0 - abs(t * 2.0 - 1.0)) * step(0.001, Bands);
}
else if (mode == 5)
{
    float n = fn.fbm(p + float3(0.0, 0.0, Clock * Flow));
    float v = n * Bands;
    float dl = abs(frac(v + 0.5) - 0.5);
    float w = fwidth(v) * Sharp + 1e-4;
    glow = 1.0 - smoothstep(Balance * w, (Balance + 1.0) * w, dl);
    t = saturate(floor(v) / max(Bands - 1.0, 1.0));
    c = glow;
}
else if (mode == 6)
{
    float3 q = p + Warp * float3(fn.fbm(p + Clock * Flow), fn.fbm(p + 5.2 - Clock * Flow), fn.fbm(p + 9.7));
    float n = fn.fbm(q);
    float w = 0.12 / max(Sharp, 0.05);
    t = smoothstep(Balance - w, Balance + w, n);
    float v = n * Bands * 3.0;
    float dl = abs(frac(v + 0.5) - 0.5);
    float lw = fwidth(v) + 1e-4;
    glow = (1.0 - smoothstep(lw * 0.5, lw * 1.8, dl)) * step(0.001, Bands);
    c = glow;
}
else if (mode == 7)
{
    float r = length(P - Dir.xyz) * Scale - Clock * Flow;
    float dl = abs(frac(r + 0.5) - 0.5);
    float w = fwidth(r) * 1.5 + 1e-4;
    glow = 1.0 - smoothstep(Balance * w, (Balance + 1.0) * w, dl);
    t = fn.fbm(p * 0.35);
    c = glow;
}
else if (mode == 8)
{
    float3 cell = floor(p);
    float v = lerp(fn.h(cell), fn.h(floor(p * 0.5) + 3.1), 0.6);
    t = step(Balance, v);
    c = step(0.84, fn.h(cell + 11.0)) * step(0.001, Bands);
}
return float3(t, c, glow);
'''

PATTERN_PARAMS = ['Pattern', 'Scale', 'Balance', 'Sharp', 'Warp', 'Flow', 'Bands']

# Worn spots show bare metal. Only the strongest wear reaches it, edges first.
WORN = 'float worn = saturate(W.r * Wear * 1.6 - 0.35);\n'


def pattern_node(g, position):
    inputs = {'P': position, 'Clock': g.node(unreal.MaterialExpressionTime), 'Dir': g.vector('Dir', unreal.LinearColor(1, 0, 0, 0), 'Pattern')}
    defaults = dict(Pattern=0.0, Scale=0.1, Balance=0.5, Sharp=1.0, Warp=0.0, Flow=0.0, Bands=0.0)
    for name in PATTERN_PARAMS:
        inputs[name] = g.scalar(name, defaults[name], 'Pattern')
    return g.custom(PATTERN, FLOAT3, inputs, 'SkinPattern')


def colors(g):
    return {'A': g.vector('ColorA', color('5A6470')), 'B': g.vector('ColorB', color('2C3238')), 'C': g.vector('ColorC', color('C8CCD0'))}


def build_masters():
    wear = load(TEX + '/T_Tac_Wear')

    log('M_Tac_Skin')
    g = Graph(MAT + '/M_Tac_Skin')
    m = pattern_node(g, g.node(unreal.MaterialExpressionLocalPosition))
    w = g.texture('WearMap', wear, SAMPLER.SAMPLERTYPE_MASKS, g.node(unreal.MaterialExpressionTextureCoordinate, u_tiling=2.0, v_tiling=2.0))
    amount = g.scalar('Wear', 0.35)
    base = g.custom(WORN + 'float3 c = lerp(A.rgb, B.rgb, M.x);\nc = lerp(c, C.rgb, saturate(M.y));\nc = lerp(c, float3(0.42, 0.44, 0.46), worn);\n'
                    'return c * (0.9 + 0.2 * W.g);', FLOAT3, dict(M=m, W=(w, 'RGB'), Wear=amount, **colors(g)), 'BaseColor')
    metal = g.custom(WORN + 'return lerp(lerp(MetalA, MetalB, M.x), 0.85, worn);', FLOAT1,
                     dict(M=m, W=(w, 'RGB'), Wear=amount, MetalA=g.scalar('MetalA', 0.05), MetalB=g.scalar('MetalB', 0.05)), 'Metallic')
    rough = g.custom(WORN + 'return saturate(lerp(lerp(RoughA, RoughB, M.x), 0.4, worn) + (W.g - 0.5) * 0.12);', FLOAT1,
                     dict(M=m, W=(w, 'RGB'), Wear=amount, RoughA=g.scalar('RoughA', 0.6), RoughB=g.scalar('RoughB', 0.6)), 'Roughness')
    glow = g.custom('return Glow.rgb * Strength * M.z * (1.0 + 0.35 * sin(Clock * Pulse * 6.2831853));', FLOAT3,
                    dict(M=m, Glow=g.vector('GlowColor', unreal.LinearColor(0, 0, 0, 1), 'Glow'), Strength=g.scalar('GlowStrength', 0.0, 'Glow'),
                         Pulse=g.scalar('Pulse', 0.0, 'Glow'), Clock=g.node(unreal.MaterialExpressionTime)), 'Emissive')
    g.output(base, MP.MP_BASE_COLOR)
    g.output(metal, MP.MP_METALLIC)
    g.output(rough, MP.MP_ROUGHNESS)
    g.output(glow, MP.MP_EMISSIVE_COLOR)
    g.done()

    # The icon is a side view: its UVs are mapped back to mesh centimetres with the frame recorded when it was drawn.
    # Grey levels of the icon tell the parts apart (see write_icon): only the body takes the pattern, the accent its colour.
    log('M_Tac_SkinIcon')
    g = Graph(MAT + '/M_Tac_SkinIcon', material_domain=unreal.MaterialDomain.MD_UI, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    frame = g.vector('IconFrame', unreal.LinearColor(-30, 15, 80, 30), 'Icon')
    position = g.custom('return float3(F.x + UV.x * F.z, 0.0, F.y - UV.y * F.w);', FLOAT3, {'UV': uv, 'F': (frame, 'RGBA')}, 'IconToMesh')
    m = pattern_node(g, position)
    silhouette = g.texture('Silhouette', load(ICONS + 'PetrelAR'), SAMPLER.SAMPLERTYPE_COLOR, uv)
    final = g.custom(
        'float s = S.r;\n'
        'float body = 1.0 - saturate(abs(s - 0.83) * 12.0);\n'
        'float accent = saturate((s - 0.93) * 14.0);\n'
        'float optic = 1.0 - saturate(abs(s - 0.644) * 14.0);\n'
        'float3 c = lerp(A.rgb, B.rgb, M.x);\nc = lerp(c, C.rgb, saturate(M.y));\n'
        'float3 part = s > 0.38 ? float3(0.34, 0.36, 0.38) : float3(0.07, 0.075, 0.08);\n'
        'part = lerp(part, float3(0.04, 0.11, 0.13), optic);\n'
        'c = lerp(part, c, body);\nc = lerp(c, Accent.rgb, accent);\n'
        'float light = 0.8 + 0.32 * (1.0 - UV.y);\n'
        'return c * light + Glow.rgb * Strength * 0.2 * M.z * body;',
        FLOAT3, dict(S=(silhouette, 'RGB'), M=m, UV=uv, Accent=g.vector('Accent', color('8A9096')), Glow=g.vector('GlowColor', unreal.LinearColor(0, 0, 0, 1), 'Glow'),
                     Strength=g.scalar('GlowStrength', 0.0, 'Glow'), **colors(g)), 'IconColor')
    g.output(final, MP.MP_EMISSIVE_COLOR)
    g.output(silhouette, MP.MP_OPACITY, 'A')
    g.done()


def instance(path, parent, vectors=None, scalars=None, textures=None):
    asset, _ = ensure_asset(path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL = unreal.MaterialEditingLibrary
    MEL.set_material_instance_parent(asset, load(parent))
    MEL.clear_all_material_instance_parameters(asset)
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(asset, key, value)
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(asset, key, value)
    for key, value in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(asset, key, value)
    MEL.update_material_instance(asset)
    save(asset)
    return asset


def pattern_values(entry):
    vectors = {'ColorA': color(entry['a']), 'ColorB': color(entry['b']), 'ColorC': color(entry['c']), 'Dir': unreal.LinearColor(*entry['dir'], 0)}
    if entry['glow']:
        vectors['GlowColor'] = color(entry['glow'])
    scalars = dict(Pattern=entry['pattern'], Scale=entry['scale'], Balance=entry['balance'], Sharp=entry['sharp'], Warp=entry['warp'], Flow=entry['flow'],
                   Bands=entry['bands'], GlowStrength=entry['strength'] if entry['glow'] else 0.0)
    return vectors, scalars


def build_finish(entry, facts):
    name, weapon = entry['id'], entry['weapon']
    vectors, scalars = pattern_values(entry)
    surface = instance('%s/MI_Skin_%s' % (SKIN_MI, name), MAT + '/M_Tac_Skin', vectors,
                       dict(scalars, MetalA=entry['metal'][0], MetalB=entry['metal'][1], RoughA=entry['rough'][0], RoughB=entry['rough'][1],
                            Wear=entry['wear'], Pulse=entry['pulse']))
    accent = None
    if entry['accent']:
        accent = instance('%s/MI_SkinAccent_%s' % (SKIN_MI, name), MAT + '/M_Tac_Object', {'Tint': color(entry['accent']), 'WearColor': color('7C8184')},
                          {'Roughness': 0.5, 'Metallic': 0.1, 'WearAmount': 0.25})
    x0, z0, du, dv = facts[weapon]['icon']
    swatch = instance('%s/MI_SkinIcon_%s' % (SKIN_MI, name), MAT + '/M_Tac_SkinIcon',
                      dict(vectors, IconFrame=unreal.LinearColor(x0, z0, du, dv), Accent=color(entry['accent'] or '8A9096')), scalars,
                      {'Silhouette': load(ICONS + weapon)})

    asset = ensure_data_asset('%s/Skins/DA_Skin_%s' % (DATA, name), unreal.TacSkinDefinition)
    rarity = getattr(unreal.TacRarity, entry['rarity'].upper())
    tint = color(entry['glow'] or (entry['b'] if entry['pattern'] in (1, 2, 4) else entry['a']))
    props(asset, display_name=entry['name'], description=entry['text'], weapon=load(ITEMS + weapon), rarity=rarity,
          materials=[surface, None, accent, None, None], swatch=swatch, tint=tint)
    save(asset)
    return asset


def build():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'models.json')) as source:
        facts = json.load(source)
    build_masters()
    skins = {}
    for entry in cosmetics.SKINS:
        log('finish ' + entry['id'])
        skins[entry['id']] = build_finish(entry, facts)

    cases = []
    for spec in cosmetics.CASES:
        asset = ensure_data_asset('%s/DA_Case_%s' % (DATA, spec['id']), unreal.TacCaseDefinition)
        contents = [skins[e['id']] for e in cosmetics.SKINS if e['case'] == spec['id']]
        props(asset, display_name=spec['name'], description=spec['text'], price=50, skins=contents, rarity_weights=cosmetics.WEIGHTS, color=color(spec['color']))
        save(asset)
        cases.append(asset)

    catalog = ensure_data_asset(DATA + '/DA_Cosmetics', unreal.TacCosmeticsCatalog)
    props(catalog, skins=[skins[e['id']] for e in cosmetics.SKINS], cases=cases, round_coins=5, coins_per_kill=2, max_round_coins=15,
          scrap_values=[4, 10, 22, 45, 120], bot_skin_chance=0.35, unseal_sound=load(SOUND + 'Case_Unseal'), tick_sound=load(SOUND + 'Case_Tick'),
          reveal_sounds=[load(SOUND + 'Reveal_' + r) for r in cosmetics.RARITIES], coin_sound=load(SOUND + 'Coins'))
    save(catalog)


if __name__ == '__main__':
    build()
