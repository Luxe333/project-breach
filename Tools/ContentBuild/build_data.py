"""Data assets: items and their balance, recoil patterns, animation sets, input, surfaces, factions, rules.

This file is the initial balance sheet. Assets are updated in place, so re-running it resets tuning done in the editor;
copy values you want to keep back here.
"""
import json
import os

import unreal

import build_characters
from tac_common import *

DATA = ROOT + '/Data'
ITEMS = DATA + '/Items'
WEAPONS = ROOT + '/Art/Weapons/SM_'
ICONS = ROOT + '/UI/Icons/T_Icon_'
SOUND = ROOT + '/Audio/MS_'
WAVE = ROOT + '/Audio/Waves/SW_'
EFFECT = ROOT + '/FX/NS_'
ANIMS = '/Game/Characters/Mannequins/Anims/'
MI = ROOT + '/Art/Materials/Instances/MI_'

CATEGORY, SLOT, STANCE, SIDE, MODE = unreal.TacItemCategory, unreal.TacEquipSlot, unreal.TacWeaponStance, unreal.TacSide, unreal.TacFireMode


def tag(name):
    value = unreal.GameplayTag()
    value.import_text('(TagName="%s")' % name)
    # An unknown name is silently turned into no tag at all, which nobody would notice before playing.
    if str(unreal.GameplayTagLibrary.get_tag_name(value)) != name:
        raise RuntimeError('gameplay tag %s is not registered' % name)
    return value


def input_tag(action):
    return tag('Input.' + action.replace('Slot', 'Slot.', 1))


def struct(kind, **values):
    return props(kind(), **values)


# ----------------------------------------------------------------------------------------------------------------------
# Recoil
# ----------------------------------------------------------------------------------------------------------------------

def pattern(count, keys):
    """Cumulative aim offset per round. keys: {round: (right, up)} in degrees, joined with smooth curves."""
    marks = sorted(keys.items())
    points = []
    for i in range(count):
        for (a, start), (b, end) in zip(marks, marks[1:]):
            if a <= i <= b:
                t = (i - a) / (b - a)
                # Horizontal swings ease in and out; the climb stays linear so the first rounds feel immediate.
                ease = t * t * (3 - 2 * t)
                points.append(unreal.Vector2D(start[0] + (end[0] - start[0]) * ease, start[1] + (end[1] - start[1]) * t))
                break
        else:
            points.append(unreal.Vector2D(*marks[-1][1]))
    return points


# One personality per weapon. The first entry is always zero: round one goes to the crosshair.
PATTERNS = {
    # Tall and straight, then a wide S. The pattern everybody learns first.
    'PetrelAR': {0: (0, 0), 1: (0.05, 0.4), 4: (-0.15, 2.4), 9: (0.25, 6.0), 13: (1.9, 7.0), 18: (-1.7, 7.5), 23: (-2.4, 7.2), 27: (0.9, 7.7), 29: (1.6, 7.6)},
    # Drifts sideways early; controlled by dragging diagonally, not down.
    'KittiwakeRF': {0: (0, 0), 2: (0.25, 0.9), 5: (0.9, 2.9), 8: (-0.2, 4.4), 13: (-2.3, 5.3), 19: (1.7, 6.0), 26: (2.9, 5.8), 34: (-1.3, 6.4)},
    # Heavy single kicks that must be timed.
    'CormorantBR': {0: (0, 0), 1: (0.15, 1.0), 3: (-0.25, 2.5), 6: (0.5, 4.1), 10: (-0.6, 5.2), 19: (0.4, 5.8)},
    # Short climb, late hook to the left. Forgiving through the optic.
    'OspreyTR': {0: (0, 0), 3: (0.15, 1.1), 8: (0.5, 3.5), 13: (-0.9, 4.6), 18: (-1.6, 4.9), 24: (0.7, 5.2)},
    'PloverC': {0: (0, 0), 2: (-0.1, 0.5), 6: (-0.5, 2.0), 11: (0.9, 3.0), 17: (-1.1, 3.5), 27: (1.0, 3.9)},
    # Rises slowly, then sways like a hose for as long as the magazine lasts.
    'Turnstone50': {0: (0, 0), 3: (0.2, 0.5), 8: (0.3, 2.0), 15: (-1.3, 3.0), 24: (1.4, 3.6), 35: (-1.6, 3.8), 49: (1.2, 4.1)},
    'BitternP12': {0: (0, 0), 1: (0.3, 2.2), 3: (-0.4, 4.0), 6: (0.3, 5.0)},
    'AlbatrossLR': {0: (0, 0), 1: (0.2, 3.5), 4: (0, 5.0)},
    'TernDM': {0: (0, 0), 1: (-0.2, 1.5), 3: (0.4, 3.0), 6: (-0.5, 4.2), 11: (0.4, 5.0)},
    'Sanderling9': {0: (0, 0), 1: (0.1, 0.5), 4: (-0.3, 1.8), 9: (0.5, 2.8), 14: (-0.4, 3.2)},
    'Gannet50': {0: (0, 0), 1: (0.4, 2.6), 3: (-0.6, 4.8), 6: (0.5, 6.0)},
    # Each burst climbs, and bursts stack.
    'DunlinB3': {0: (0, 0), 1: (0.0, 0.5), 2: (0.25, 1.1), 3: (0.1, 1.3), 8: (-0.6, 2.8), 17: (0.5, 3.6)},
}


# ----------------------------------------------------------------------------------------------------------------------
# Firearms. Health is 100. A vest halves what penetration does not carry through.
# ----------------------------------------------------------------------------------------------------------------------

FIREARMS = [
    dict(id='Sanderling9', name='SANDERLING 9', group='Sidearm', price=200, reward=300, speed=1.0, equip=0.42,
         text='Service sidearm. Accurate while still, cheap, always in the holster.',
         fire=dict(mode='SEMI_AUTO', rpm=400), damage=(29, 3.6, 0.50, 0.90, 900, 12), ammo=(15, 45, 1.9, 2.25),
         spread=(0.28, 0.42, 1.5, 5.5, 0.28, 1.4, 6.5), recoil=(8.5, 13.0), camera=(0.4, 0.22, 0.2), view=(1.8, 0.3, 3.4), effect=0.65),
    dict(id='DunlinB3', name='DUNLIN B3', group='Sidearm', price=500, reward=300, speed=0.99, equip=0.48,
         text='Three-round burst. Deadly up close if the whole burst lands.',
         fire=dict(mode='BURST', rpm=900, burst=3, cooldown=0.30), damage=(24, 3.5, 0.56, 0.87, 800, 12), ammo=(18, 54, 2.1, 2.5),
         spread=(0.35, 0.5, 1.6, 6.0, 0.16, 1.2, 7.0), recoil=(8.0, 14.0), camera=(0.4, 0.16, 0.2), view=(1.5, 0.25, 2.4), effect=0.65),
    dict(id='Gannet50', name='GANNET .50', group='Sidearm', price=700, reward=300, speed=0.96, equip=0.62,
         text='Heavy calibre. Kills with one round to the head at any range, punishes every miss.',
         fire=dict(mode='SEMI_AUTO', rpm=165), damage=(58, 3.3, 0.88, 0.90, 1200, 34), ammo=(7, 21, 2.2, 2.6),
         spread=(0.22, 0.5, 3.6, 9.0, 1.3, 3.4, 4.4), recoil=(5.0, 6.0), camera=(0.45, 0.9, 0.8), view=(4.2, 1.0, 8.5), effect=1.1),

    dict(id='PloverC', name='PLOVER C', group='SMG', price=1100, reward=500, speed=0.98, equip=0.5,
         text='Compact. Fires on the move better than anything else and earns more per elimination.',
         fire=dict(mode='AUTOMATIC', rpm=860), damage=(23, 3.3, 0.50, 0.84, 900, 12), ammo=(28, 112, 2.0, 2.5),
         spread=(0.5, 0.6, 1.3, 5.0, 0.07, 0.8, 8.0), recoil=(10.0, 18.0), camera=(0.4, 0.12, 0.25), view=(1.3, 0.18, 1.2), effect=0.7),
    dict(id='Turnstone50', name='TURNSTONE 50', group='SMG', price=1900, reward=450, speed=0.95, equip=0.7,
         text='Fifty rounds in a flat top magazine. Holds a doorway by itself.',
         fire=dict(mode='AUTOMATIC', rpm=750), damage=(25, 3.3, 0.60, 0.87, 1000, 15), ammo=(50, 100, 2.9, 3.4),
         spread=(0.45, 0.55, 1.7, 5.5, 0.05, 0.75, 7.5), recoil=(9.5, 17.0), camera=(0.42, 0.13, 0.25), view=(1.5, 0.2, 1.3), effect=0.75),

    dict(id='BitternP12', name='BITTERN P12', group='Shotgun', price=1400, reward=800, speed=0.92, equip=0.75,
         text='Pump action. Nine pellets, one conversation. Shells load one at a time.',
         fire=dict(mode='SEMI_AUTO', rpm=68), damage=(15, 1.7, 0.50, 0.58, 500, 6), pellets=9, ammo=(7, 28, 0.6, 0.6), shells=0.5,
         spread=(0.6, 0.8, 1.4, 4.5, 0.6, 1.2, 3.5), pellet_spread=2.6, recoil=(5.0, 5.0), camera=(0.4, 1.3, 1.0), view=(6.0, 1.0, 7.5), effect=1.3),

    dict(id='KittiwakeRF', name='KITTIWAKE RF', group='Rifle', price=2700, reward=300, speed=0.91, equip=0.82,
         text='Very high rate of fire. Wins the first half-second, fights you after that.',
         fire=dict(mode='AUTOMATIC', rpm=800), damage=(29, 3.5, 0.70, 0.95, 1500, 24), ammo=(35, 105, 2.5, 3.1),
         spread=(0.12, 0.24, 3.2, 8.0, 0.055, 0.6, 7.0), recoil=(9.0, 15.0), camera=(0.45, 0.17, 0.35), view=(2.0, 0.28, 1.5), effect=0.95),
    dict(id='PetrelAR', name='PETREL AR', group='Rifle', price=2900, reward=300, speed=0.90, equip=0.85,
         text='The reference rifle. One round to the head ends it, helmet or not.',
         fire=dict(mode='AUTOMATIC', rpm=620), damage=(35, 3.85, 0.77, 0.97, 1500, 28), ammo=(30, 90, 2.4, 3.0),
         spread=(0.08, 0.2, 3.5, 8.5, 0.06, 0.6, 6.5), recoil=(8.5, 14.0), camera=(0.45, 0.24, 0.35), view=(2.6, 0.35, 2.0), effect=1.0),
    dict(id='OspreyTR', name='OSPREY TR', group='Rifle', price=3200, reward=300, speed=0.88, equip=0.88,
         text='Tactical rifle with a 2.2x optic. Calm, precise, slower to kill.',
         fire=dict(mode='AUTOMATIC', rpm=560), damage=(32, 3.7, 0.82, 0.98, 1800, 30), ammo=(25, 75, 2.6, 3.2),
         spread=(0.07, 0.2, 3.6, 8.5, 0.05, 0.5, 7.0), scope=dict(zoom=[2.2], time=0.18, move=0.62, scoped=0.85), recoil=(9.0, 14.0), camera=(0.5, 0.2, 0.3), view=(2.3, 0.3, 1.7), effect=0.8),
    dict(id='CormorantBR', name='CORMORANT BR', group='Rifle', price=3400, reward=300, speed=0.86, equip=0.95,
         text='Semi-automatic battle rifle with a low-power optic. Two to the chest, through thin walls if needed.',
         fire=dict(mode='SEMI_AUTO', rpm=310), damage=(51, 3.0, 0.86, 0.985, 2500, 45), ammo=(20, 60, 2.8, 3.4),
         spread=(0.05, 0.22, 4.4, 9.5, 0.28, 1.2, 5.5), scope=dict(zoom=[1.6], time=0.2, move=0.6, scoped=0.9), recoil=(6.5, 9.0), camera=(0.5, 0.5, 0.6), view=(4.2, 0.6, 4.2), effect=1.15),

    dict(id='TernDM', name='TERN DM', group='Precision', price=4200, reward=250, speed=0.80, equip=1.05,
         text='Semi-automatic marksman rifle. Follow-up shots forgive a missed first one.',
         fire=dict(mode='SEMI_AUTO', rpm=210), damage=(74, 2.6, 0.84, 0.99, 3000, 48), ammo=(12, 36, 2.9, 3.5),
         spread=(0.03, 0.3, 5.0, 11.0, 0.5, 1.8, 4.6), unscoped=4.2, scope=dict(zoom=[3.0, 6.0], time=0.26, move=0.5, scoped=0.8, overlay=True), recoil=(5.5, 7.0), camera=(0.5, 0.8, 0.6), view=(5.0, 0.8, 5.0), effect=1.2),
    dict(id='AlbatrossLR', name='ALBATROSS LR', group='Precision', price=4700, reward=150, speed=0.77, equip=1.2,
         text='Bolt action. One hit above the waist is enough. Make it count.',
         fire=dict(mode='SEMI_AUTO', rpm=42), damage=(116, 3.2, 0.96, 0.99, 3000, 62), ammo=(5, 20, 3.3, 3.9),
         spread=(0.015, 0.3, 5.5, 12.0, 0.6, 1.2, 3.2), unscoped=5.5, scope=dict(zoom=[3.5, 8.0], time=0.3, move=0.45, scoped=0.8, overlay=True, unscope=True), recoil=(5.0, 5.0), camera=(0.5, 1.6, 1.1), view=(7.5, 1.2, 8.0), effect=1.5),
]

CATEGORIES = {'Sidearm': CATEGORY.SIDEARM, 'SMG': CATEGORY.SMG, 'Shotgun': CATEGORY.SHOTGUN, 'Rifle': CATEGORY.RIFLE, 'Precision': CATEGORY.PRECISION}


def build_firearm(spec, facts, sets):
    name = spec['id']
    model = facts[name]
    asset = ensure_data_asset(ITEMS + '/DA_' + name, unreal.TacFirearmDefinition)
    sidearm = spec['group'] == 'Sidearm'
    rifle = not sidearm

    base, head, armor, retention, falloff, depth = spec['damage']
    first, standing, moving, airborne, bloom, max_bloom, bloom_rate = spec['spread']
    magazine, reserve, reload, empty = spec['ammo']
    scope = spec.get('scope')
    count = magazine

    props(asset, item_tag=tag('Item.%s.%s' % (spec['group'], name)), display_name=spec['name'], description=spec['text'],
          category=CATEGORIES[spec['group']], slot=SLOT.SIDEARM if sidearm else SLOT.PRIMARY, price=spec['price'], elimination_reward=spec['reward'],
          icon=load(ICONS + name), weapon_class=unreal.TacFirearm.static_class(), stance=STANCE.PISTOL if sidearm else STANCE.RIFLE,
          equip_time=spec['equip'], move_speed_scale=spec['speed'], animations=sets['Pistol' if sidearm else 'Rifle'])

    fire = spec['fire']
    asset.set_editor_property('fire', struct(unreal.TacFireProfile, mode=getattr(MODE, fire['mode']), rounds_per_minute=fire['rpm'],
                                             burst_count=fire.get('burst', 3), burst_cooldown=fire.get('cooldown', 0.28)))
    asset.set_editor_property('damage', struct(unreal.TacDamageProfile, base_damage=base, head_multiplier=head, armor_penetration=armor,
                                               range_retention=retention, falloff_start=falloff, penetration_depth=depth, pellet_count=spec.get('pellets', 1)))
    asset.set_editor_property('accuracy', struct(unreal.TacAccuracyProfile, first_shot_spread=first, standing_spread=standing, moving_spread=moving,
                                                 airborne_spread=airborne, bloom_per_shot=bloom, max_bloom=max_bloom, bloom_recovery_rate=bloom_rate,
                                                 unscoped_spread=spec.get('unscoped', 0.0), pellet_spread=spec.get('pellet_spread', 0.0),
                                                 landing_spread=2.5 if rifle else 1.6, steady_speed_fraction=0.25 if rifle else 0.3))
    recovery, rewind = spec['recoil']
    follow, kick, roll = spec['camera']
    back, up, pitch = spec['view']
    asset.set_editor_property('recoil', struct(
        unreal.TacRecoilProfile, pattern=pattern(count, PATTERNS[name]), loop_start=count // 2, recovery_rate=recovery, spray_recovery_rate=rewind,
        scoped_scale=scope['scoped'] if scope else 1.0,
        camera=struct(unreal.TacCameraRecoil, follow_fraction=follow, kick_pitch=kick, kick_roll=roll),
        viewmodel=struct(unreal.TacViewmodelRecoil, kick_back=back, kick_up=up, pitch_up=pitch, yaw_jitter=pitch * 0.2, roll_jitter=pitch * 0.45)))
    asset.set_editor_property('ammo', struct(unreal.TacAmmoProfile, magazine_size=magazine, reserve_ammo=reserve, reload_time=reload, empty_reload_time=empty,
                                             shell_by_shell='shells' in spec, shell_insert_time=spec.get('shells', 0.5)))
    if scope:
        asset.set_editor_property('scope', struct(unreal.TacScopeProfile, has_scope=True, zoom_levels=scope['zoom'], scope_in_time=scope['time'],
                                                  scoped_move_speed_scale=scope['move'], full_overlay=scope.get('overlay', False), unscope_after_shot=scope.get('unscope', False)))

    # Where the grip sits in front of the camera. Telescopic sights are tall, so those weapons are carried lower.
    view = (44, 10.5, -15.5) if sidearm else ((33, 12.0, -20.0) if scope else (33, 11.0, -17.5))
    asset.set_editor_property('presentation', struct(
        unreal.TacWeaponPresentation, body_mesh=load(WEAPONS + name), magazine_mesh=load(WEAPONS + name + '_Mag') if model['magazine'] else None,
        muzzle_offset=vec(*model['muzzle']), ejection_offset=vec(*model['ejection']), support_point=vec(*model['support']), viewmodel_offset=vec(*view),
        fire_sound=load(SOUND + name + '_Fire'), distant_fire_sound=load(SOUND + name + '_Distant'), equip_sound=load(SOUND + name + '_Equip'),
        reload_out_sound=load(SOUND + name + '_Out'), reload_in_sound=load(SOUND + name + '_In'), reload_charge_sound=load(SOUND + name + '_Charge'),
        muzzle_effect=load(EFFECT + 'Muzzle'), effect_scale=spec['effect']))
    save(asset)
    return asset


# ----------------------------------------------------------------------------------------------------------------------
# Utility, device, gear
# ----------------------------------------------------------------------------------------------------------------------

UTILITY = [
    dict(id='Fogbank', name='FOGBANK', cls='TacSmokeProjectile', price=300, carried=1, radius=430, duration=16.0, fuse=1.3, sound='Smoke_Pop', effect='SmokePop',
         text='Smoke canister. The cloud fills the room it lands in, flows around corners and stops at walls.'),
    dict(id='Arcflash', name='ARCFLASH', cls='TacFlashProjectile', price=200, carried=2, radius=2600, duration=3.6, fuse=1.5, sound='Flash_Pop', effect='Flash',
         text='Flash device. Looking away helps, smoke and walls help more.'),
    dict(id='Rivet', name='RIVET', cls='TacFragProjectile', price=350, carried=1, radius=560, damage=112, armor=0.6, fuse=1.75, sound='Frag', effect='Frag',
         text='Fragmentation charge. Cover protects. Blows holes into smoke.'),
    dict(id='Slag', name='SLAG', cls='TacIncendiaryProjectile', price=500, carried=1, radius=330, damage=42, armor=1.0, duration=7.0, fuse=2.6, sound='Fire_Burst', effect='FireBurst', loop='Flame_Loop',
         text='Incendiary. Bursts on the first floor it touches and denies the area. Smoke puts it out.'),
    dict(id='EchoBuoy', name='ECHO BUOY', cls='TacDecoyProjectile', price=100, carried=1, radius=100, duration=12.0, fuse=1.6, sound='Buoy_Chirp', effect=None,
         text='Decoy. Repeats the voice of your primary weapon from wherever it lies.'),
]


def build_utility(spec, sets):
    asset = ensure_data_asset(ITEMS + '/DA_' + spec['id'], unreal.TacThrowableDefinition)
    props(asset, item_tag=tag('Item.Utility.' + spec['id']), display_name=spec['name'], description=spec['text'], category=CATEGORY.UTILITY, slot=SLOT.UTILITY,
          price=spec['price'], elimination_reward=300, max_carried=spec['carried'], icon=load(ICONS + spec['id']), weapon_class=unreal.TacThrowable.static_class(),
          stance=STANCE.THROWABLE, animations=sets['Throwable'], projectile_class=getattr(unreal, spec['cls']).static_class(), fuse_time=spec['fuse'],
          effect_radius=spec['radius'], effect_damage=spec.get('damage', 0.0), armor_penetration=spec.get('armor', 0.55), effect_duration=spec.get('duration', 0.0),
          activate_sound=load(SOUND + spec['sound']), loop_sound=load(WAVE + spec['loop']) if spec.get('loop') else None, bounce_sound=load(SOUND + 'Bounce'),
          activate_effect=load(EFFECT + spec['effect']) if spec['effect'] else None)
    asset.set_editor_property('presentation', struct(unreal.TacWeaponPresentation, body_mesh=load(WEAPONS + spec['id']), equip_sound=load(SOUND + 'Utility_Equip'),
                                                     muzzle_offset=vec(0, 0, 0), viewmodel_offset=vec(46, 13, -14)))
    save(asset)
    return asset


def build_knife(facts, sets):
    """SKUA: the knife everybody carries. Slashes repeat while held; the thrust is slow and decides a fight from behind."""
    asset = ensure_data_asset(ITEMS + '/DA_Skua', unreal.TacMeleeDefinition)
    props(asset, item_tag=tag('Item.Melee.Skua'), display_name='SKUA', category=CATEGORY.MELEE, slot=SLOT.MELEE, price=0, elimination_reward=1200,
          description='Dive knife. Primary fire slashes, alternate fire thrusts. Both hit far harder from behind. Always carried, never dropped.',
          icon=load(ICONS + 'Skua'), weapon_class=unreal.TacMelee.static_class(), stance=STANCE.MELEE, animations=sets['Melee'], equip_time=0.4,
          move_speed_scale=1.04, search_angle=10.0, back_angle=65.0, armor_penetration=0.85,
          body_hit_sound=load(SOUND + 'Knife_Body'), wall_hit_sound=load(SOUND + 'Knife_Wall'))
    asset.set_editor_property('slash', struct(unreal.TacMeleeAttack, damage=34.0, back_damage=85.0, range=150.0, wind_up=0.1, interval=0.48, swing_sound=load(SOUND + 'Knife_Slash')))
    asset.set_editor_property('thrust', struct(unreal.TacMeleeAttack, damage=58.0, back_damage=165.0, range=140.0, wind_up=0.24, interval=1.05, swing_sound=load(SOUND + 'Knife_Thrust')))
    model = facts['Skua']
    asset.set_editor_property('presentation', struct(unreal.TacWeaponPresentation, body_mesh=load(WEAPONS + 'Skua'), muzzle_offset=vec(*model['muzzle']),
                                                     grip_rotation=unreal.Rotator(roll=0.0, pitch=38.0, yaw=0.0), viewmodel_offset=vec(44, 13, -17),
                                                     equip_sound=load(SOUND + 'Skua_Equip')))
    save(asset)
    return asset


def build_items(facts, sets):
    items = [build_firearm(spec, facts, sets) for spec in FIREARMS]
    knife = build_knife(facts, sets)
    items += [knife] + [build_utility(spec, sets) for spec in UTILITY]

    core = ensure_data_asset(ITEMS + '/DA_BreachCore', unreal.TacDeviceDefinition)
    props(core, item_tag=tag('Item.Device.BreachCore'), display_name='BREACH CORE', description='Seat it in a facility, then keep it there.',
          side_restriction=SIDE.ATTACK, icon=load(ICONS + 'BreachCore'), weapon_class=unreal.TacCoreTool.static_class(), animations=sets['Device'])
    core.set_editor_property('presentation', struct(unreal.TacWeaponPresentation, body_mesh=load(WEAPONS + 'BreachCore'), equip_sound=load(SOUND + 'Utility_Equip'),
                                                    muzzle_offset=vec(0, 0, 0), viewmodel_offset=vec(58, 9, -34)))
    save(core)

    for name, title, text, price, kind, category, side in (
            ('HullVest', 'HULL VEST', 'Plates for torso and arms.', 650, unreal.TacGearType.VEST, CATEGORY.ARMOR, SIDE.NONE),
            ('HullVestHelm', 'HULL VEST + HELMET', 'Adds head protection against sidearms and light weapons.', 1000, unreal.TacGearType.VEST_AND_HELMET, CATEGORY.ARMOR, SIDE.NONE),
            ('PurgeKit', 'PURGE KIT', 'Halves the time needed to purge a seated Core.', 400, unreal.TacGearType.PURGE_KIT, CATEGORY.EQUIPMENT, SIDE.DEFENSE)):
        asset = ensure_data_asset(ITEMS + '/DA_' + name, unreal.TacGearDefinition)
        props(asset, item_tag=tag('Item.Gear.' + name), display_name=title, description=text, category=category, slot=SLOT.NONE, price=price,
              side_restriction=side, gear_type=kind, icon=load(ICONS + name))
        save(asset)
        items.append(asset)
    items.append(core)

    catalog = ensure_data_asset(DATA + '/DA_ItemCatalog', unreal.TacItemCatalog)
    props(catalog, items=items, starting_sidearm=items[0], breach_core=core, starting_melee=knife)
    save(catalog)


# ----------------------------------------------------------------------------------------------------------------------
# Animation sets
# ----------------------------------------------------------------------------------------------------------------------

def locomotion(prefix, speed):
    names = dict(forward='Fwd', forward_right='Fwd_Right', right='Right', backward_right='Bwd_Right', backward='Bwd', backward_left='Bwd_Left', left='Left', forward_left='Fwd_Left')
    return struct(unreal.TacLocomotionSet, authored_speed=speed, **{key: load(ANIMS + prefix + suffix) for key, suffix in names.items()})


def build_animation_sets():
    log('animation sets')
    death = dict(death_front=[load(ANIMS + 'Death/MM_Death_Front_0%d' % i) for i in (1, 2, 3)], death_back=[load(ANIMS + 'Death/MM_Death_Back_01')],
                 death_left=load(ANIMS + 'Death/MM_Death_Left_01'), death_right=load(ANIMS + 'Death/MM_Death_Right_01'))
    react = dict(hit_front=[load(ANIMS + 'Rifle/HitReact/MM_HitReact_Front_' + n) for n in ('Lgt_01', 'Lgt_02', 'Lgt_03', 'Med_01', 'Med_02')],
                 hit_back=[load(ANIMS + 'Rifle/HitReact/MM_HitReact_Back_Med_01')])
    throw = load(ANIMS + 'Unarmed/Attack/MM_Attack_01')
    # Speeds were measured from the root motion of the clips.
    rifle = dict(idle='Rifle/MF_Rifle_Idle_ADS', walk=locomotion('Rifle/Walk/MF_Rifle_Walk_', 304.0), jog=locomotion('Rifle/Jog/MF_Rifle_Jog_', 622.0),
                 fall='Rifle/Jump/MM_Rifle_Jump_Fall_Loop', up='Rifle/AIM/MM_Rifle_Idle_ADS_AO_CU', down='Rifle/AIM/MM_Rifle_Idle_ADS_AO_CD',
                 fire='Rifle/MM_Rifle_Fire', reload='Rifle/MM_Rifle_Reload', equip='Rifle/MM_Rifle_Equip')
    pistol = dict(idle='Pistol/MF_Pistol_Idle_ADS', walk=locomotion('Pistol/Walk/MF_Pistol_Walk_', 322.0), jog=locomotion('Pistol/Jog/MF_Pistol_Jog_', 599.0),
                  fall='Pistol/Jump/MM_Pistol_Jump_Fall_Loop', up='Pistol/Aim/MF_Pistol_Idle_ADS_AO_CU', down='Pistol/Aim/MF_Pistol_Idle_ADS_AO_CD',
                  fire='Pistol/MM_Pistol_Fire', reload='Pistol/MM_Pistol_Reload', equip='Pistol/MM_Pistol_Equip')
    sets = {}
    for name, clips in (('Rifle', rifle), ('Pistol', pistol), ('Throwable', pistol), ('Device', pistol), ('Melee', pistol)):
        asset = ensure_data_asset(DATA + '/Animation/DA_Anim_' + name, unreal.TacAnimationSet)
        armed = name in ('Rifle', 'Pistol')
        props(asset, idle=load(ANIMS + clips['idle']), walk=clips['walk'], jog=clips['jog'], fall_loop=load(ANIMS + clips['fall']), aim_up=load(ANIMS + clips['up']),
              aim_down=load(ANIMS + clips['down']), fire=load(ANIMS + clips['fire']) if armed else None, reload=load(ANIMS + clips['reload']) if armed else None,
              equip=load(ANIMS + clips['equip']), throw=throw, slash=[], thrust=None, **death, **react)
        save(asset)
        sets[name] = asset
    return sets


# ----------------------------------------------------------------------------------------------------------------------
# Input
# ----------------------------------------------------------------------------------------------------------------------

BINDINGS = [    # binding, label, action, key, axis, rebindable
    ('MoveForward', 'Move forward', 'Move', 'W', 'POSITIVE_Y', True), ('MoveBack', 'Move back', 'Move', 'S', 'NEGATIVE_Y', True),
    ('MoveLeft', 'Move left', 'Move', 'A', 'NEGATIVE_X', True), ('MoveRight', 'Move right', 'Move', 'D', 'POSITIVE_X', True),
    ('Look', 'Look', 'Look', 'Mouse2D', 'NONE', False), ('Jump', 'Jump', 'Jump', 'SpaceBar', 'NONE', True), ('JumpAlt', 'Jump (alternative, e.g. mouse wheel)', 'Jump', 'None', 'NONE', True),
    ('Crouch', 'Crouch', 'Crouch', 'LeftControl', 'NONE', True), ('Walk', 'Walk (silent)', 'Walk', 'LeftShift', 'NONE', True),
    ('Sprint', 'Sprint', 'Sprint', 'LeftAlt', 'NONE', True), ('Fire', 'Fire', 'Fire', 'LeftMouseButton', 'NONE', True),
    ('AltFire', 'Scope / lob', 'AltFire', 'RightMouseButton', 'NONE', True), ('Reload', 'Reload', 'Reload', 'R', 'NONE', True),
    ('Interact', 'Use / purge', 'Interact', 'E', 'NONE', True), ('Inspect', 'Inspect weapon', 'Inspect', 'F', 'NONE', True),
    ('Drop', 'Drop weapon', 'Drop', 'G', 'NONE', True), ('SlotPrimary', 'Primary weapon', 'SlotPrimary', 'One', 'NONE', True),
    ('SlotSidearm', 'Sidearm', 'SlotSidearm', 'Two', 'NONE', True), ('SlotMelee', 'Knife', 'SlotMelee', 'Three', 'NONE', True),
    ('SlotUtility', 'Utility', 'SlotUtility', 'Four', 'NONE', True), ('SlotDevice', 'Breach Core', 'SlotDevice', 'Five', 'NONE', True), ('NextWeapon', 'Next weapon', 'NextWeapon', 'MouseScrollDown', 'NONE', True),
    ('PrevWeapon', 'Previous weapon', 'PrevWeapon', 'MouseScrollUp', 'NONE', True), ('LastWeapon', 'Last weapon', 'LastWeapon', 'Q', 'NONE', True),
    ('BuyMenu', 'Supply menu', 'BuyMenu', 'B', 'NONE', True), ('Scoreboard', 'Scoreboard', 'Scoreboard', 'Tab', 'NONE', True),
    ('Pause', 'Menu', 'Pause', 'Escape', 'NONE', False), ('PauseAlt', 'Menu (alternative)', 'Pause', 'P', 'NONE', True),
]


def build_input():
    log('input')
    actions = []
    for name in dict.fromkeys(entry[2] for entry in BINDINGS):
        asset = ensure_asset(ROOT + '/Input/IA_Tac_' + name, unreal.InputAction, unreal.InputAction_Factory())[0]
        asset.set_editor_property('value_type', unreal.InputActionValueType.AXIS2D if name in ('Move', 'Look') else unreal.InputActionValueType.BOOLEAN)
        save(asset)
        actions.append(struct(unreal.TacInputActionEntry, tag=input_tag(name), action=asset))
    bindings = []
    for name, label, action, key_name, axis, rebindable in BINDINGS:
        key = unreal.Key()
        key.import_text(key_name)
        bindings.append(struct(unreal.TacKeyBinding, binding_name=name, display_name=label, action_tag=input_tag(action), default_key=key,
                               axis=getattr(unreal.TacKeyAxis, axis), rebindable=rebindable))
    config = ensure_data_asset(DATA + '/DA_InputConfig', unreal.TacInputConfig)
    props(config, actions=actions, bindings=bindings)
    save(config)


# ----------------------------------------------------------------------------------------------------------------------
# Surfaces, presentation, factions, rules
# ----------------------------------------------------------------------------------------------------------------------

def build_surfaces():
    log('surfaces')
    asset = ensure_data_asset(DATA + '/DA_Surfaces', unreal.TacSurfaceLibrary)
    names = ['Concrete', 'Concrete', 'SolidMetal', 'SheetMetal', 'Wood', 'Glass', 'Dirt', 'Water', 'Flesh', 'Rubber', 'Grate']
    effects = dict(SolidMetal='Metal', SheetMetal='Metal', Flesh='Suit')
    decal = load(ROOT + '/Art/Materials/M_Tac_BulletHole')
    # Ballistic values are the C++ defaults of the library; only looks and sounds are added.
    entries = unreal.get_default_object(unreal.TacSurfaceLibrary).get_editor_property('surfaces')
    if len(entries) != len(names):
        raise RuntimeError('surface list changed in C++')
    result = []
    for name, entry in zip(names, entries):
        props(entry, impact_effect=load(EFFECT + 'Impact_' + effects.get(name, name)), impact_decal=None if name in ('Water', 'Flesh', 'Grate') else decal,
              impact_sound=load(SOUND + 'Impact_' + name), footstep_sound=load(SOUND + 'Step_' + name))
        result.append(entry)
    asset.set_editor_property('surfaces', result)
    save(asset)


def build_presentation():
    log('presentation')
    asset = ensure_data_asset(DATA + '/DA_Presentation', unreal.TacPresentationSet)
    cues = [struct(unreal.TacCue, tag=tag('Announce.' + n), sound=load(SOUND + 'A_' + n)) for n in (
        'RoundStart', 'RoundWon', 'RoundLost', 'CoreSeated', 'CorePurged', 'CoreDropped', 'CorePickedUp', 'TenSeconds', 'Halftime', 'MatchWon', 'MatchLost')]
    mix = ROOT + '/Audio/Mix/'
    props(asset, cues=cues, ui_click=load(SOUND + 'UI_Click'), ui_hover=load(SOUND + 'UI_Hover'), ui_purchase=load(SOUND + 'UI_Purchase'), ui_denied=load(SOUND + 'UI_Denied'),
          hit_confirm=load(SOUND + 'Hit'), headshot_confirm=load(SOUND + 'Headshot'), elimination_confirm=load(SOUND + 'Elimination'), dry_fire=load(SOUND + 'DryFire'),
          bullet_flyby=load(SOUND + 'Flyby'), tracer_effect=load(EFFECT + 'Tracer'), jump_sound=load(SOUND + 'Jump'), land_sound=load(SOUND + 'Land'), death_sound=load(SOUND + 'Death'),
          core_beep=load(SOUND + 'Core_Beep'), core_interact_loop=load(WAVE + 'Core_Interact'), core_detonation=load(SOUND + 'Core_Detonation'),
          core_detonation_effect=load(EFFECT + 'CoreDetonation'), core_mesh=load(WEAPONS + 'BreachCore'), smoke_material=load(ROOT + '/Art/Materials/M_Tac_Smoke'),
          smoke_puff_mesh=load(ROOT + '/Art/Props/SM_SmokePuff'), fire_effect=load(EFFECT + 'Fire'), flash_ring=load(SOUND + 'FlashRing'),
          footstep_attenuation=load(mix + 'SA_Footstep'), weapon_attenuation=load(mix + 'SA_Weapon'), distant_attenuation=load(mix + 'SA_Distant'), objective_attenuation=load(mix + 'SA_Objective'),
          volume_mix=load(mix + 'SMX_Tac_Volume'), master_class=load(mix + 'SC_Tac_Master'), effects_class=load(mix + 'SC_Tac_Effects'), interface_class=load(mix + 'SC_Tac_Interface'),
          announcer_class=load(mix + 'SC_Tac_Announcer'), ambience_class=load(mix + 'SC_Tac_Ambience'))
    save(asset)


def build_factions():
    log('factions')
    for name, side, title, hue, text, voice in (
            ('Cutwater', SIDE.ATTACK, 'CUTWATER', 'FF7A2E',
             'Salvage divers who lost the harbour to its insurers. They know every hull and drain of the port and intend to open what was sealed.',
             'Calm, short of breath, spoken through a regulator. Trade jargon instead of military codes. Dry humour under pressure. Mixed regional accents.'),
            ('Tidewall', SIDE.DEFENSE, 'TIDEWALL', '35D0C8',
             'The harbour guard. Contract officers paid to keep the gates shut, proud of a perimeter that has never been breached twice.',
             'Crisp, procedural, slightly tired. Full call-outs with place names first. Voices come over a clean radio with a short squelch tail.')):
        asset = ensure_data_asset('%s/Factions/DA_Faction_%s' % (DATA, name), unreal.TacFactionDefinition)
        body, arms = load(build_characters.body_path(name)), load(build_characters.arms_path(name))
        skins = [load(path) for path in build_characters.skin_paths(name)]
        props(asset, side=side, display_name=title, description=text, voice_direction=voice, primary_color=color(hue), body_mesh=body, body_materials=skins,
              arms_mesh=arms, arms_materials=skins, gear=build_characters.attachments(name))
        save(asset)


def build_rules():
    log('rules')
    for name, title, values, money in (
            ('Competitive', 'Competitive', dict(), dict()),
            ('Casual', 'Casual', dict(rounds_per_half=5, rounds_to_win=6, overtime_rounds_per_half=0, warmup_time=10.0, staging_time=10.0, friendly_fire_scale=0.0),
             dict(starting_funds=1500, round_win_reward=3400, loss_rewards=[2400, 2700, 3000])),
            ('Practice', 'Practice', dict(friendly_fire_scale=0.0, warmup_time=1.0), dict(starting_funds=15000))):
        asset = ensure_data_asset('%s/Rules/DA_Rules_%s' % (DATA, name), unreal.TacMatchRules)
        economy = unreal.TacEconomyRules()
        props(economy, **money)
        props(asset, display_name=title, economy=economy, **values)
        save(asset)
    save(ensure_data_asset(DATA + '/DA_Movement', unreal.TacMovementConfig))
    save(ensure_data_asset(DATA + '/DA_Hitboxes', unreal.TacHitboxSet))


def build_interface_set():
    log('interface set')
    glyphs = ['Headshot', 'Wall', 'Smoke', 'Skull', 'Helmet', 'Vest', 'PurgeKit', 'Core', 'Star', 'Chevron', 'Lock', 'Check', 'Cutwater', 'Tidewall', 'Mark', 'Coin', 'Case']
    asset = ensure_data_asset(DATA + '/DA_Interface', unreal.TacInterfaceSet)
    names = {'PurgeKit': 'PURGE_KIT'}
    props(asset, glyphs={getattr(unreal.TacGlyph, names.get(n, n.upper())): load(ROOT + '/UI/Glyphs/T_Glyph_' + n) for n in glyphs},
          hatch=load(ROOT + '/UI/Patterns/T_UI_Hatch'), fade=load(ROOT + '/UI/Patterns/T_UI_Fade'))
    save(asset)


def build():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'models.json')) as source:
        facts = json.load(source)
    build_rules()
    build_input()
    build_surfaces()
    sets = build_animation_sets()
    build_items(facts, sets)
    build_factions()
    build_presentation()
    build_interface_set()


if __name__ == '__main__':
    build()
