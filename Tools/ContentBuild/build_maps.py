"""Maps: Industrial Divide (competitive), Dry Dock Range (practice) and the menu scene.

Plan of Industrial Divide. Metres, X = north (defenders), Y = east, street level = 0, channel floor = -2.5.

        Y -42        -20    -8  -4  4   8     18           42
   X 96  +------------------+--------------+----------------+
         |                  | CONTROL YARD |                |    defenders
   X 84  +------------------+---        ---+----------------+
         |              P E R I M E T E R   R O A D         |
   X 78  +---- door --------+--- forecourt ---+---- gate ---+
         |  PUMPHOUSE (P)   | west  SWITCH  east|  GANTRY (G) |
         |                  | link  HOUSE   link|             |
   X 62  |                  |      door     |    |             |
         |            drain <=== tunnel === |   |  platform   |
   X 52  +--gate------door--+      |        |   +--stairs-gate+
         |  CONTAINER ROW   |   T H E       |   | loading bay |
         |                cut   D I V I D E   pass  WAREHOUSE |
         |                  |  (dry lock)   |   |             |
   X 14  +--gate------door--+---- ramp -----+---+--gate--door-+
         |  WEST QUAY       |   QUAYSIDE    |    EAST QUAY    |    attackers
   X  0  +------------------+---------------+-----------------+
                               harbour

Three lanes, five ways into P and five into G, one fast rotation through the Switch House and one slow one around it.
"""
import math
import random

import unreal

import build_characters
import build_materials
from tac_common import *

MAPS = ROOT + '/Maps'
KIT = ROOT + '/Art/Kit/SM_'
PROP = ROOT + '/Art/Props/SM_'
MI = ROOT + '/Art/Materials/Instances/MI_'
WAVE = ROOT + '/Audio/Waves/SW_'
ACTORS = None
SIDE, ROLE = unreal.TacSide, unreal.TacPointRole


class Level:
    """Thin layer over the actor subsystem that works in metres and keeps the outliner tidy."""

    def __init__(self, name, game_mode):
        global ACTORS
        ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.path = MAPS + '/' + name
        levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if EAL.does_asset_exist(self.path):
            # Refill the existing asset: an open map can neither be deleted nor replaced, and references stay valid.
            if not levels.load_level(self.path):
                raise RuntimeError('cannot open ' + self.path)
            for actor in ACTORS.get_all_level_actors():
                ACTORS.destroy_actor(actor)
        elif not levels.new_level(self.path):
            raise RuntimeError('cannot create ' + self.path)
        self.levels = levels
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        self.world.get_world_settings().set_editor_property('default_game_mode', game_mode)
        self.folder = 'Misc'
        self.count = 0
        self.cache = {}

    def asset(self, path):
        if path not in self.cache:
            self.cache[path] = load(path)
        return self.cache[path]

    def spawn(self, kind, x, y, z, yaw=0.0, pitch=0.0, roll=0.0, label=None):
        actor = ACTORS.spawn_actor_from_class(kind, vec(x * 100, y * 100, z * 100), unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll))
        actor.set_folder_path(self.folder)
        if label:
            actor.set_actor_label(label)
        self.count += 1
        return actor

    def mesh(self, path, x, y, z, yaw=0.0, scale=(1, 1, 1), material=None, pitch=0.0, roll=0.0, collide=True, shadow=True, visible=True, label=None):
        actor = self.spawn(unreal.StaticMeshActor, x, y, z, yaw, pitch, roll, label or path.rsplit('_', 1)[-1])
        part = actor.static_mesh_component
        part.set_static_mesh(self.asset(path))
        actor.set_actor_scale3d(vec(*scale))
        if material:
            for slot in range(part.get_num_materials()):
                part.set_material(slot, self.asset(MI + material))
        if not collide:
            part.set_collision_profile_name('NoCollision')
            part.set_editor_property('can_ever_affect_navigation', False)
        part.set_editor_property('cast_shadow', shadow)
        if not visible:
            actor.set_actor_hidden_in_game(True)
        return actor

    def box(self, x0, x1, y0, y1, z0, z1, material, **options):
        """Solid block between two corners."""
        size = (abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))
        return self.mesh(KIT + 'Block', (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, scale=size, material=material, **options)

    def ramp(self, x0, x1, y0, y1, z0, z1, material, yaw=0):
        """Wedge that fills the given box and rises towards `yaw` (0 = north, 90 = east)."""
        run, width = (x1 - x0, y1 - y0) if yaw % 180 == 0 else (y1 - y0, x1 - x0)
        return self.mesh(KIT + 'Ramp', (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, yaw, (run, width, z1 - z0), material)

    def wall(self, axis, at, start, end, material, height=5.0, openings=(), thick=0.5, base=0.0, trim='SteelDark'):
        """Wall along X ('x', constant y) or Y ('y', constant x) with door openings (from, to, height[, sill])."""
        def piece(a, b, z0, z1, kind=material, grow=0.0):
            if b - a < 0.01 or z1 - z0 < 0.01:
                return
            half = thick / 2 + grow
            if axis == 'x':
                self.box(a, b, at - half, at + half, z0, z1, kind)
            else:
                self.box(at - half, at + half, a, b, z0, z1, kind)
        cursor = start
        for opening in sorted(openings):
            a, b, top = opening[:3]
            sill = opening[3] if len(opening) > 3 else 0.0
            piece(cursor, a, base, base + height)
            piece(a, b, base + top, base + height)
            piece(a, b, base, base + sill)
            if trim:
                piece(a - 0.12, a, base, base + top + 0.12, trim, 0.06)
                piece(b, b + 0.12, base, base + top + 0.12, trim, 0.06)
                piece(a, b, base + top, base + top + 0.12, trim, 0.06)
            cursor = b
        piece(cursor, end, base, base + height)

    def prop(self, name, x, y, z=0.0, yaw=0.0, **options):
        return self.mesh(PROP + name, x, y, z, yaw, label=name, **options)

    def lamp(self, x, y, z, yaw=0.0, kind='LampTube', warm=False, power=1.0, radius=11.0, shadows=False, pitch=0.0):
        """Fixture plus light. Only a few cast shadows; the rest fill."""
        self.prop(kind, x, y, z, yaw, pitch=pitch, collide=False, shadow=False)
        light = self.spawn(unreal.PointLight, x, y, z - (0.35 if kind == 'LampTube' else 0.0), label='Light')
        part = light.point_light_component
        props(part, mobility=unreal.ComponentMobility.MOVABLE, intensity_units=unreal.LightUnits.CANDELAS, intensity=9.0 * power, attenuation_radius=radius * 100,
              light_color=unreal.Color(r=255, g=214, b=170) if warm else unreal.Color(r=205, g=228, b=255), cast_shadows=shadows, source_radius=12.0, specular_scale=0.5)
        return light

    def sound(self, wave, x, y, z, volume=0.6, attenuation='SA_Ambient'):
        actor = self.spawn(unreal.AmbientSound, x, y, z, label='Amb ' + wave)
        part = actor.get_component_by_class(unreal.AudioComponent)
        props(part, sound=self.asset(WAVE + wave), volume_multiplier=volume)
        if attenuation:
            part.set_editor_property('attenuation_settings', self.asset(ROOT + '/Audio/Mix/' + attenuation))
        else:
            part.set_editor_property('allow_spatialization', False)
        return actor

    def environment(self, sun_pitch=-50.0, sun_yaw=52.0, sun=4.2, sky=3.6, exposure=0.35, fog=0.012):
        """The game runs without global illumination to reach high frame rates. The sky light therefore does the work of
        bounced light: warmer than the sky it captures, with light from below and never fully occluded, so that nobody
        can hide in a black corner."""
        self.folder = 'Environment'
        light = self.spawn(unreal.DirectionalLight, 0, 0, 40, sun_yaw, sun_pitch, label='Sun')
        props(light.get_component_by_class(unreal.DirectionalLightComponent), mobility=unreal.ComponentMobility.MOVABLE, intensity=sun, light_color=unreal.Color(r=255, g=240, b=220),
              atmosphere_sun_light=True, dynamic_shadow_distance_movable_light=9000.0, dynamic_shadow_cascades=3, cascade_distribution_exponent=2.4, light_source_angle=0.6)
        self.spawn(unreal.SkyAtmosphere, 0, 0, 0, label='Atmosphere')
        dome = self.spawn(unreal.SkyLight, 0, 0, 30, label='Sky')
        props(dome.light_component, mobility=unreal.ComponentMobility.MOVABLE, real_time_capture=True, intensity=sky, occlusion_max_distance=700.0, min_occlusion=0.5,
              light_color=unreal.Color(r=255, g=234, b=208), lower_hemisphere_is_black=False, lower_hemisphere_color=unreal.LinearColor(0.11, 0.1, 0.088, 1.0))
        haze = self.spawn(unreal.ExponentialHeightFog, 0, 0, -2, label='Haze')
        props(haze.component, fog_density=fog, fog_height_falloff=0.12, fog_max_opacity=0.75, start_distance=2500.0)
        volume = self.spawn(unreal.PostProcessVolume, 0, 0, 0, label='Grade')
        volume.set_editor_property('unbound', True)
        settings = volume.get_editor_property('settings')
        props(settings, override_auto_exposure_method=True, auto_exposure_method=unreal.AutoExposureMethod.AEM_MANUAL, override_auto_exposure_apply_physical_camera_exposure=True,
              auto_exposure_apply_physical_camera_exposure=False, override_auto_exposure_bias=True, auto_exposure_bias=exposure,
              override_bloom_intensity=True, bloom_intensity=0.35, override_vignette_intensity=True, vignette_intensity=0.15, override_motion_blur_amount=True, motion_blur_amount=0.0,
              override_ambient_occlusion_intensity=True, ambient_occlusion_intensity=0.6, override_ambient_occlusion_radius=True, ambient_occlusion_radius=120.0,
              override_film_grain_intensity=True, film_grain_intensity=0.0, override_lens_flare_intensity=True, lens_flare_intensity=0.0,
              override_color_contrast=True, color_contrast=unreal.Vector4(1.04, 1.04, 1.04, 1.0))
        volume.set_editor_property('settings', settings)

    def navigation(self, x0, x1, y0, y1, z0, z1):
        self.folder = 'Gameplay'
        volume = self.spawn(unreal.NavMeshBoundsVolume, (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, label='NavBounds')
        volume.set_actor_scale3d(vec((x1 - x0) / 2, (y1 - y0) / 2, (z1 - z0) / 2))    # The default brush is 2 m wide.
        return volume

    def start(self, side, x, y, yaw, z=0.0):
        actor = self.spawn(unreal.TacTeamStart, x, y, z + 1.0, yaw, label='Start_%s' % ('A' if side == SIDE.ATTACK else 'D'))
        actor.set_editor_property('side', side)

    def zone(self, kind, x0, x1, y0, y1, height, extent, label, **values):
        """Box actors have fixed extents and are sized by scale."""
        actor = self.spawn(kind, (x0 + x1) / 2, (y0 + y1) / 2, height / 2, label=label)
        actor.set_actor_scale3d(vec((x1 - x0) * 50 / extent[0], (y1 - y0) * 50 / extent[1], height * 50 / extent[2]))
        props(actor, **values)
        return actor

    def point(self, role, site, x, y, yaw=0.0, z=0.0):
        actor = self.spawn(unreal.TacTacticalPoint, x, y, z + 0.9, yaw, label='%s_%s' % (str(role.name).title(), site))
        props(actor, point_role=role, site_id=site)

    def save(self):
        if not self.levels.save_current_level():
            raise RuntimeError('cannot save ' + self.path)
        log('%s: %d actors' % (self.path, self.count))


def build_extra_materials():
    build_materials.world('SeaWater', '1C3238', 'Water', rough=0.12, strength=0.8, tiling=0.06, grime=0.15, streaks=0.0, grime_color='0E1C20', spec=0.6)
    build_materials.world('HullRed', '6E2A20', 'SolidMetal', rough=0.6, metal=0.2, strength=0.15, streaks=0.9, grime=0.6, grime_color='3A2A22')
    build_materials.world('Roof', '5B6165', 'SheetMetal', rough=0.6, metal=0.4, normal='T_Tac_Ribs_N', tiling=0.25, strength=0.8, grime=0.6)
    build_materials.world('Brick', '7A5A4C', 'Concrete', rough=0.88, tiling=0.9, strength=1.0, grime=0.6, grime_color='3A302C')


# ----------------------------------------------------------------------------------------------------------------------
# Industrial Divide
# ----------------------------------------------------------------------------------------------------------------------

def ground(l):
    l.folder = 'Ground'
    def slab(x0, x1, y0, y1, material, top=0.0, bottom=-3.0):
        l.box(x0, x1, y0, y1, bottom, top, material)
    # West side. The tunnel (x 53..56, y -18..-4) is left open.
    slab(-2, 14, -44, -4, 'Yard')
    slab(14, 52, -44, -8, 'Asphalt')
    slab(14, 53, -8, -4, 'ConcreteMid')
    slab(52, 80, -44, -18, 'ConcreteDark')
    slab(52, 53, -18, -8, 'ConcreteDark')
    slab(56, 80, -18, -4, 'ConcreteMid')
    # East side.
    slab(-2, 14, 4, 46, 'Yard')
    slab(14, 62, 4, 8, 'ConcreteMid')
    slab(14, 52, 8, 46, 'Concrete')
    slab(62, 80, 4, 18, 'ConcreteMid')
    slab(52, 62, 8, 18, 'ConcreteMid')
    slab(52, 80, 18, 46, 'Yard')
    # Centre line and north.
    slab(-2, 12, -4, 4, 'Yard')
    slab(62, 80, -4, 4, 'ConcreteMid')
    slab(80, 98, -44, 46, 'Asphalt')
    # Channel.
    slab(18, 56, -4, 4, 'ConcreteDark', -2.5, -3.4)
    l.ramp(12, 18, -4, 4, -2.5, 0.0, 'Concrete', yaw=180)
    slab(12, 18, -4, 4, 'ConcreteDark', -2.5, -3.4)
    l.ramp(56, 62, -4, 4, -2.5, 0.0, 'Concrete')
    slab(56, 62, -4, 4, 'ConcreteDark', -2.5, -3.4)
    # Tunnel floor and its climb to the Pumphouse.
    slab(53, 56, -11, -4, 'ConcreteDark', -2.5, -3.4)
    l.ramp(53, 56, -18, -11, -2.5, 0.0, 'Concrete', yaw=-90)
    slab(53, 56, -18, -11, 'ConcreteDark', -2.5, -3.4)
    slab(53, 56, -8, -4, 'ConcreteMid', 0.0, -0.3)
    # Channel dressing: a gutter line and worn kerbs show the edge of the drop.
    l.box(18, 56, -0.35, 0.35, -2.5, -2.47, 'Tread', shadow=False)
    for y in (-4.0, 4.0):
        for x0, x1 in ((14, 34), (38, 50)):
            l.box(x0, x1, y - 0.18, y + 0.18, 0.0, 0.14, 'PaintAmber')


def shell(l):
    """Outer boundary and the building masses that separate the lanes."""
    l.folder = 'Boundary'
    l.box(-2, 98, -44, -38, 0, 8, 'Brick')
    l.box(-2, 98, 42, 46, 0, 8, 'Brick')
    l.box(96, 98, -38, 42, 0, 8, 'CladdingDark')
    for x in range(4, 96, 8):
        l.box(x, x + 0.6, -38.0, -37.7, 0, 8.3, 'ConcreteDark')
        l.box(x, x + 0.6, 41.7, 42.0, 0, 8.3, 'ConcreteDark')
    # Quay edge: waist-high sea wall, harbour view, invisible barrier above.
    l.box(-2, -0.2, -38, 42, 0, 1.15, 'ConcreteLight')
    l.box(-1.2, -0.8, -38, 42, 1.15, 12, 'Concrete', visible=False, shadow=False)

    l.folder = 'Buildings'
    def mass(x0, x1, y0, y1, height, material, base=0.0, cap=True):
        l.box(x0, x1, y0, y1, base, height, material)
        if cap:
            l.box(x0 - 0.15, x1 + 0.15, y0 - 0.15, y1 + 0.15, height, height + 0.25, 'SteelDark')
    mass(14, 30, -20, -8, 6.0, 'Cladding')
    mass(33, 53, -20, -8, 6.4, 'Brick')
    mass(56, 68, -18, -8, 6.8, 'ConcreteMid')
    mass(50, 62, -8, -4.5, 5.2, 'ConcreteDark')
    mass(50, 62, 4.5, 8, 5.2, 'ConcreteDark')
    mass(72.5, 78, -18, -8, 6.0, 'Cladding')
    mass(14, 28, 8, 16, 6.2, 'Brick')
    mass(30.5, 66, 8, 16, 6.0, 'Cladding')
    mass(52, 66, 16, 18, 6.0, 'Cladding')
    mass(71, 78, 8, 18, 6.0, 'CladdingDark')
    mass(84, 96, -38, -14, 7.0, 'Brick')
    mass(84, 96, 14, 42, 7.0, 'Cladding')
    # Roof over the tunnel, stepped so nobody bumps their head on the climb.
    l.box(53, 56, -11, -8, 0.0, 6.4, 'Brick')
    l.box(53, 56, -14, -11, 1.3, 6.4, 'Brick')
    l.box(53, 56, -18, -14, 2.6, 6.4, 'Brick')

    # Line between the quays and the lanes.
    l.folder = 'Buildings/South Line'
    l.wall('y', 14, -38, -8, 'ConcreteMid', 5.0, [(-34, -29, 3.4), (-24, -21.6, 2.5)])
    l.wall('y', 14, 8, 42, 'ConcreteMid', 5.0, [(22, 27, 3.4), (35, 37.4, 2.5)])
    l.wall('y', 13.2, -8, -4, 'ConcreteMid', 5.0)
    l.wall('y', 13.2, 4, 8, 'ConcreteMid', 5.0)
    l.wall('x', -12, 0, 14, 'ConcreteLight', 4.2, [(4, 9, 3.2)])
    l.wall('x', 12, 0, 14, 'ConcreteLight', 4.2, [(4, 9, 3.2)])


def quays(l):
    l.folder = 'Quayside'
    for y in (-34, -26, -18, -6, 0, 6, 18, 26, 34):
        l.prop('Bollard', 0.6, y)
    l.prop('Container_Navy', 3.6, -35.4, 0, 0)
    l.prop('Container_Bone', 3.4, -35.6, 2.6, 3)
    l.prop('Container_Rust', 3.6, 39.2, 0, 0)
    l.prop('CableReel', 11.5, -15.0, 0, 30)
    l.prop('CrateLong', 11.8, -18.4, 0, 90)
    l.prop('Crate', 2.2, -22.0, 0, 12)
    l.prop('Crate', 2.4, -23.4, 0, 80)
    l.prop('CrateSteel', 11.9, 16.2, 0, 90)
    l.prop('Barrel', 12.8, 18.6)
    l.prop('Barrel', 12.2, 19.2)
    l.prop('Crate', 2.4, 24.0, 0, 20)
    l.prop('Pallet', 2.5, 28.0, 0, 8)
    # Spawn pocket: cover against the slipway so the round cannot be decided from the channel.
    l.prop('Container_Teal', 9.6, -7.6, 0, 90)
    l.prop('Container_Ochre', 9.6, 7.6, 0, 90)
    l.prop('Barrier', 11.2, -2.4, 0, 90)
    l.prop('FloodMast', 1.8, -11.0, 0, 20)
    l.prop('FloodMast', 1.8, 11.0, 0, -20)
    l.lamp(13.6, -31.5, 4.0, 180, 'LampWall', True, 1.0)
    l.lamp(13.6, 24.5, 4.0, 180, 'LampWall', True, 1.0)


def container_row(l):
    l.folder = 'Container Row'
    # Central spine with one gap: two sub-lanes that can see each other only at the break.
    l.prop('Container_Rust', 20.2, -29.2)
    l.prop('Container_Navy', 26.5, -29.2)
    l.prop('Container_Ochre', 21.4, -29.3, 2.59, 2)
    l.prop('Container_Moss', 37.4, -29.2)
    l.prop('Container_Teal', 43.6, -29.2)
    l.prop('Container_Bone', 42.6, -29.1, 2.59, -2)
    # West sub-lane: an open container to fight through or around.
    l.prop('ContainerOpen_Rust', 26.0, -34.8)
    l.prop('Crate', 33.2, -36.6, 0, 8)
    l.prop('Crate', 34.6, -36.9, 0, -6)
    l.prop('Crate', 33.9, -36.8, 1.2, 14)
    l.prop('CrateSteel', 40.6, -33.6, 0, 90)
    l.prop('Barrel', 45.4, -37.0)
    l.prop('Barrel', 46.1, -36.6)
    # East sub-lane.
    l.prop('Container_Moss', 20.6, -21.6)
    l.prop('CrateLong', 28.6, -24.2, 0, 0)
    l.prop('Crate', 28.0, -24.2, 1.0, 10)
    l.prop('CableReel', 36.4, -21.4, 0, 70)
    l.prop('Barrier', 41.5, -24.6, 0, 90)
    l.prop('CrateSteel', 47.6, -21.2, 0, 0)
    l.prop('Barrier', 47.8, -31.6, 0, 90)
    l.prop('Pallet', 31.4, -27.4, 0, 15)
    l.prop('FloodMast', 32.6, -37.0, 0, 90)
    # The cut to the channel.
    l.folder = 'Cut'
    l.box(30, 33, -20, -19.5, 3.0, 6.0, 'Brick')
    l.box(30, 33, -8.5, -8, 3.0, 6.0, 'Brick')
    l.prop('PipeThin', 30.3, -14.0, 2.6, 90, collide=False)
    l.prop('PipeThin', 30.3, -14.0, 2.35, 90, collide=False)
    l.prop('Crate', 32.3, -15.6, 0, 5)
    l.lamp(31.5, -14.0, 3.6, 90, 'LampTube', False, 0.8, 9)
    l.box(30, 33, -19.5, -8.5, 3.7, 3.9, 'Roof')


def divide(l):
    l.folder = 'The Divide'
    # Bridge at street level.
    l.box(34, 38, -4.2, 4.2, -0.3, 0.0, 'Tread')
    for x in (34.15, 37.85):
        l.box(x - 0.1, x + 0.1, -4, 4, -0.5, 0.05, 'PaintAmber')
        for y in (-2, 2):
            l.prop('Railing_400', x, y, 0, 90)
    for y in (-3.8, 3.8):
        l.box(34.2, 37.8, y - 0.2, y + 0.2, -2.5, -0.3, 'SteelDark')
    # Railings on the banks, with gaps to drop down.
    for side in (-1, 1):
        for x in (16, 20, 28, 42):
            l.prop('Railing_400', x, side * 4.25, 0)
        l.wall('y', 50, min(side * 4.5, side * 8), max(side * 4.5, side * 8), 'ConcreteDark', 4.0)
        l.prop('Crate', 44.6, side * 7.2, 0, 10 * side)
        l.prop('Barrier', 24.5, side * 5.9, 0, 90)
        l.prop('Cabinet', 47.4, side * 7.6, 0, -90 * side)
    # Channel floor: staggered cover, the long line stays open along the east wall only.
    z = -2.5
    l.prop('Container_Navy', 27.5, -2.6, z)
    l.prop('CrateLong', 22.2, 2.9, z, 0)
    l.prop('Crate', 33.0, 3.2, z, 12)
    l.prop('CrateSteel', 42.0, -2.9, z, 0)
    l.prop('Crate', 43.6, -3.1, z, 8)
    l.prop('Barrier', 48.2, 1.6, z, 90)
    l.prop('Barrel', 52.2, 3.3, z)
    l.prop('Barrel', 51.6, 3.4, z)
    for x in (24, 46):
        l.prop('Pipe', x, 3.72, z + 0.6, collide=False)
        l.prop('Pipe', x, -3.72, z + 1.7, collide=False)
    for x in (20, 30, 41, 52):
        l.lamp(x, -3.9, -0.75, 90, 'LampWall', True, 0.5, 7)
    l.wall('x', -4.25, 52.4, 56.6, 'ConcreteDark', 2.5, [(53, 56, 2.2)], base=-2.5, trim='PaintTeal')
    # Passage to the warehouse.
    l.folder = 'Passage'
    l.box(28, 30.5, 8, 8.5, 3.0, 6.0, 'Brick')
    l.box(28, 30.5, 8.5, 16, 3.5, 3.7, 'Roof')
    l.prop('Barrel', 28.5, 12.4)
    l.lamp(29.25, 12.0, 3.4, 90, 'LampTube', False, 0.8, 8)
    # Tunnel.
    l.folder = 'Drain'
    l.lamp(54.5, -7.5, -0.35, 90, 'LampTube', False, 0.8, 7)
    l.lamp(54.5, -13.0, 1.2, 90, 'LampTube', False, 0.7, 7)
    l.prop('PipeThin', 53.15, -8.0, -0.6, 90, collide=False)
    l.prop('PipeThin', 53.15, -8.0, -0.85, 90, collide=False)


def pumphouse(l):
    """Site P. Indoor hall, heavy machinery, teal band."""
    l.folder = 'Pumphouse'
    m = 'ConcretePump'
    l.wall('y', 52, -38, -18, m, 7.0, [(-34, -30, 3.2), (-24, -21.6, 2.5)])
    l.prop('Shutter', 52.0, -32.0, 3.0)
    l.wall('x', -18, 52, 78, m, 7.0, [(53, 56, 2.5), (70, 72.5, 2.6)])
    l.wall('y', 78, -38, -18, m, 7.0, [(-32, -29, 2.8)])
    # Roof: solid around the edge, glazed strip missing over the centre.
    l.box(52, 78, -38, -35, 7.0, 7.3, 'Roof')
    l.box(52, 78, -22.5, -17.8, 7.0, 7.3, 'Roof')
    l.box(52, 57, -35, -22.5, 7.0, 7.3, 'Roof')
    l.box(74, 78, -35, -22.5, 7.0, 7.3, 'Roof')
    for x in (60.5, 65.5, 70.5):
        l.box(x - 0.2, x + 0.2, -38, -18, 6.5, 7.0, 'PaintTeal')
    for x, y in ((57, -35), (57, -22.5), (74, -35), (74, -22.5)):
        l.box(x - 0.35, x + 0.35, y - 0.35, y + 0.35, 0, 7, 'ConcreteLight')
    # Machinery along the west wall, tank in the corner.
    l.prop('Pump', 61.5, -36.2)
    l.prop('Pump', 67.5, -36.2)
    l.prop('Tank', 75.6, -36.0, 0, 90)
    l.prop('Pipe', 62.6, -37.4, 3.2, collide=False)
    l.prop('Pipe', 66.6, -37.4, 3.2, collide=False)
    l.prop('Pipe', 70.6, -37.4, 3.2, collide=False)
    # Cover in the seating area.
    l.box(60, 71, -33.6, -24.4, 0.0, 0.03, 'Tread', shadow=False)
    l.prop('CrateSteel', 61.6, -30.6, 0, 0)
    l.prop('CrateSteel', 69.6, -27.4, 0, 90)
    l.prop('Crate', 69.8, -25.6, 0, 8)
    l.prop('CrateTall', 63.2, -24.6, 0, 0)
    l.prop('CrateLong', 57.0, -27.2, 0, 90)
    l.prop('Crate', 55.0, -36.8, 0, 12)
    l.prop('Barrel', 53.2, -27.8)
    l.prop('Barrel', 53.0, -27.1)
    l.prop('Cabinet', 59.6, -18.6, 0, -90)
    l.prop('Cabinet', 60.6, -18.6, 0, -90)
    l.prop('ControlDesk', 65.0, -19.4, 0, -90)
    # Raised inspection deck in the north-east corner: strong, but open to two sides.
    l.box(72.6, 77.75, -27.5, -22.6, 1.35, 1.5, 'Tread')
    l.box(72.8, 77.75, -27.3, -22.8, 0, 1.35, 'ConcreteDark')
    l.mesh(KIT + 'Stairs_Low', 70.2, -23.7, 0)
    l.prop('Railing_400', 75.2, -27.4, 1.5)
    l.prop('Railing_200', 72.8, -26.4, 1.5, 90)
    l.prop('CrateLong', 76.6, -25.2, 1.5, 90)
    l.prop('SignC', 52.3, -29.6, 4.4, 180, collide=False)
    l.prop('SignC', 64.3, -18.35, 4.2, 90, collide=False)
    l.prop('Valve', 77.6, -34.2, 1.3, 180, collide=False)
    for x, y in ((56, -20.5), (64, -20.5), (72, -20.5), (56, -36.5), (64, -36.0), (71.5, -36.0)):
        l.lamp(x, y, 6.6, 0, 'LampTube', False, 2.4, 13)
    l.lamp(65.5, -29, 6.4, 0, 'LampTube', False, 2.6, 15, True)
    l.sound('Amb_Pumps', 64.5, -36.0, 1.5, 0.5)


def switch_house(l):
    """Centre. Rotation between the sites and overlook of the channel."""
    l.folder = 'Switch House'
    m = 'ConcreteMid'
    l.wall('y', 62, -8, 8, m, 5.0, [(-1.4, 1.4, 2.6), (2.6, 5.6, 2.35, 1.15)], trim='PaintAmber')
    l.prop('Window', 62.0, 4.1, 1.15)
    l.wall('y', 74, -8, 8, m, 5.0, [(-2.2, 0.8, 2.7)])
    l.wall('x', -8, 62, 74, m, 5.0, [(69, 71.5, 2.6)])
    l.wall('x', 8, 62, 74, m, 5.0, [(67, 69.5, 2.6)])
    l.box(62, 74, -8, 8, 5.0, 5.3, 'Roof')
    l.box(66.2, 66.6, -8, -2.2, 0, 3.2, 'Cladding')
    l.box(70.0, 70.4, 1.6, 8, 0, 3.2, 'Cladding')
    l.prop('ControlDesk', 63.6, 4.1, 0, 180)
    l.prop('Cabinet', 73.5, 4.4, 0, 180)
    l.prop('Cabinet', 73.5, 5.4, 0, 180)
    l.prop('Cabinet', 73.5, 6.4, 0, 180)
    l.prop('Cabinet', 64.4, -7.5, 0, 90)
    l.prop('Cabinet', 65.4, -7.5, 0, 90)
    l.prop('CrateSteel', 68.4, -0.6, 0, 90)
    for x, y in ((64.5, -4.5), (64.5, 4.5), (70.5, -4.0), (71.8, 4.5)):
        l.lamp(x, y, 4.6, 90, 'LampTube', False, 1.7, 10, y == 4.5 and x < 70)
    l.sound('Amb_Transformer', 73.0, 5.4, 1.5, 0.45)
    # Links.
    l.folder = 'Links'
    l.prop('Crate', 69.0, -16.8, 0, 6)
    l.prop('Barrel', 71.9, -10.0)
    l.wall('x', 18, 66, 71, 'ConcreteGantry', 5.0, [(68.2, 70.8, 2.6)])
    l.prop('Crate', 66.7, 14.6, 0, -8)
    l.prop('PipeThin', 66.2, 13.0, 3.0, 90, collide=False)
    l.lamp(70.2, -13.0, 4.2, 180, 'LampWall', True, 1.0)
    l.lamp(70.8, 13.0, 4.0, 180, 'LampWall', True, 1.0)
    # Forecourt.
    l.prop('Barrier', 76.6, -4.8, 0, 0)
    l.prop('Barrier', 76.6, 4.6, 0, 0)


def warehouse(l):
    l.folder = 'Warehouse'
    m = 'Cladding'
    l.wall('x', 16, 14, 52, 'Brick', 8.0, [(28, 30.5, 2.6)])
    l.wall('y', 46, 16, 42, m, 8.0, [(30, 35, 3.6)])
    l.box(45.75, 46.25, 17.0, 20.0, 5.6, 5.72, 'PaintAmber')
    l.wall('y', 14, 16, 42, m, 3.0, base=5.0)
    # Roof with two long light slots.
    for y0, y1 in ((16, 22), (24, 33), (35, 42)):
        l.box(14, 46, y0, y1, 8.0, 8.3, 'Roof')
    for x in (19, 27, 35, 43):
        l.box(x - 0.15, x + 0.15, 16, 42, 7.5, 8.0, 'SteelDark')
    # Racks make three aisles; the gaps are offset so there is no line from door to door.
    for x in (20, 24.2, 33.4):
        l.prop('Rack', x, 21.6)
    for x in (19, 28.4, 32.6, 41.0):
        l.prop('Rack', x, 28.8)
    for x in (23.4, 27.6, 37.0):
        l.prop('Rack', x, 36.0)
    rng = random.Random(8)
    for x, y in ((20, 21.6), (24.2, 21.6), (33.4, 21.6), (19, 28.8), (28.4, 28.8), (32.6, 28.8), (41, 28.8), (23.4, 36), (27.6, 36), (37, 36)):
        for shelf in (0.0, 1.42, 2.77):
            for offset in (-1.15, 0.2, 1.3):
                if rng.random() < (0.8 if shelf == 0 else 0.6):
                    l.mesh(PROP + 'Crate', x + offset, y, shelf, rng.uniform(-6, 6), (0.82, 0.72, rng.uniform(0.7, 0.95)), label='Goods')
    l.prop('CrateTall', 17.0, 33.4, 0, 4)
    l.prop('CrateSteel', 36.6, 32.4, 0, 0)
    l.prop('CrateLong', 43.2, 36.6, 0, 90)
    l.prop('Crate', 43.4, 39.2, 0, 14)
    l.prop('CableReel', 16.8, 39.0, 0, 20)
    l.prop('Pallet', 38.4, 24.6, 0, 4)
    l.prop('Crate', 38.4, 24.6, 0.13, 4)
    # Mezzanine and catwalk.
    l.box(38.0, 46.0, 16.25, 20.5, 2.85, 3.0, 'Tread')
    for x in (38.3, 42.0, 45.6):
        l.box(x - 0.12, x + 0.12, 20.2, 20.44, 0, 2.85, 'SteelDark')
    l.mesh(KIT + 'Stairs_High', 33.2, 18.2, 0)
    l.prop('Railing_400', 40.0, 20.4, 3.0)
    l.prop('Railing_400', 44.0, 20.4, 3.0)
    l.prop('CrateSteel', 43.6, 17.2, 3.0, 0)
    for x in (20, 29, 38):
        for y in (25.2, 32.4, 39.5):
            l.lamp(x, y, 7.2, 0, 'LampTube', False, 2.2, 13)
    l.lamp(41.5, 18.6, 6.6, 0, 'LampTube', True, 1.4, 10)

    l.folder = 'Loading Bay'
    # Solid dock under the catwalk; dropping off it is the fast way down.
    l.box(46.25, 52, 16.25, 21, 0, 3.0, 'ConcreteGantry')
    l.box(46.25, 52, 16.25, 21, 2.98, 3.02, 'Tread', shadow=False)
    l.prop('Railing_400', 48.3, 20.9, 3.0)
    l.prop('CrateLong', 48.4, 24.0, 0, 0)
    l.prop('Crate', 48.2, 24.1, 1.0, 12)
    l.prop('Barrier', 49.6, 37.6, 0, 90)
    l.prop('Barrel', 47.0, 40.8)
    l.prop('Barrel', 47.7, 41.0)
    l.prop('Shutter', 46.0, 32.5, 3.4)


def gantry(l):
    """Site G. Open yard under a crane, amber band."""
    l.folder = 'Gantry'
    m = 'ConcreteGantry'
    l.wall('y', 52, 21, 42, m, 5.0, [(30, 35, 3.4), (37.8, 40.2, 2.5)])
    l.wall('y', 52, 18, 21, m, 3.2, [(18.4, 20.6, 2.4)], base=3.0)
    l.wall('y', 78, 18, 42, m, 5.0, [(26, 30, 3.0)])
    # Crane.
    for y in (20.4, 39.8):
        l.prop('GantryLeg', 65.0, y)
    l.prop('GantryBeam', 65.0, 30.0, 9.3, 90)
    for y in (20.4, 39.8):
        l.box(53, 77.5, y - 0.08, y + 0.08, 0, 0.06, 'Steel', shadow=False)
    # Entry deck from the catwalk.
    l.box(52.25, 57.5, 18.25, 22.4, 2.8, 3.0, 'Tread')
    l.box(52.4, 57.3, 18.25, 22.2, 0, 2.8, 'ConcreteDark')
    l.mesh(KIT + 'Stairs_High', 62.3, 19.4, 0, 180)
    l.prop('Railing_400', 54.6, 22.3, 3.0)
    l.prop('CrateLong', 56.4, 21.6, 3.0, 0)
    # Cargo. Two heights, one boostable.
    l.prop('Container_Ochre', 57.4, 27.2, 0, 90)
    l.prop('Container_Rust', 73.6, 36.8, 0, 90)
    l.prop('Container_Navy', 73.4, 36.6, 2.59, 88)
    l.prop('Container_Teal', 74.6, 22.0, 0, 0)
    l.prop('ContainerOpen_Navy', 62.6, 38.2, 0, 0)
    l.box(60, 71, 25.0, 35.4, 0.0, 0.03, 'Tread', shadow=False)
    l.prop('CrateSteel', 61.4, 32.6, 0, 0)
    l.prop('CrateTall', 66.4, 34.2, 0, 10)
    l.prop('CrateSteel', 69.8, 27.0, 0, 90)
    l.prop('Crate', 68.4, 26.0, 0, 4)
    l.prop('Crate', 69.8, 25.4, 0, 12)
    l.prop('Crate', 64.0, 28.4, 0, -6)
    l.prop('Barrier', 55.4, 33.4, 0, 90)
    l.prop('Barrier', 74.8, 30.6, 0, 0)
    l.prop('CableReel', 54.2, 40.6, 0, 60)
    l.prop('Barrel', 76.9, 24.6)
    l.prop('Barrel', 76.4, 25.2)
    l.prop('SignD', 52.3, 35.6, 3.7, 180, collide=False)
    l.prop('SignD', 77.7, 31.2, 3.2, 0, collide=False)
    l.prop('FloodMast', 76.8, 41.0, 0, 200)
    l.prop('FloodMast', 53.4, 24.4, 0, 20)


def control_yard(l):
    l.folder = 'Perimeter'
    for y in (-34, -22, 22, 34):
        l.lamp(83.6, y, 4.4, 180, 'LampWall', True, 1.2, 12)
    l.prop('Container_Bone', 81.4, -36.4, 0, 90)
    l.prop('CrateLong', 79.4, -24.6, 0, 90)
    l.prop('Barrier', 81.5, -14.0, 0, 0)
    l.prop('Barrier', 81.0, 13.4, 0, 0)
    l.prop('CrateSteel', 79.2, 33.6, 0, 0)
    l.prop('Crate', 79.2, 35.0, 0, 9)
    l.prop('Container_Moss', 81.8, 39.4, 0, 90)
    l.folder = 'Control Yard'
    l.wall('y', 84, -14, 14, 'ConcreteLight', 4.2, [(-11, -6.5, 3.2), (6.5, 11, 3.2)])
    l.prop('Cabinet', 95.4, -4.0, 0, 180)
    l.prop('Cabinet', 95.4, -3.0, 0, 180)
    l.prop('ControlDesk', 94.8, 1.4, 0, 180)
    l.prop('CrateSteel', 85.4, 1.2, 0, 0)
    l.prop('CrateSteel', 85.4, -1.4, 0, 90)
    l.prop('Pallet', 86.6, 12.4, 0, 12)
    l.prop('FloodMast', 94.6, -12.6, 0, 160)
    l.prop('FloodMast', 94.6, 12.6, 0, 200)


def skyline(l):
    """Everything outside the walls. No collision, no navigation."""
    l.folder = 'Skyline'
    far = dict(collide=False, shadow=False)
    l.box(-900, 900, -900, 900, -5.2, -4.2, 'SeaWater', **far)
    l.box(-6, -2, -120, 124, -5, -0.4, 'ConcreteDark', **far)
    # A bulk carrier moored across the harbour mouth.
    l.box(-74, -52, -78, 64, -5, 9, 'HullRed', **far)
    l.box(-74.4, -51.6, -78.4, 64.4, 9, 10.4, 'SteelDark', **far)
    l.box(-72, -54, 40, 58, 10.4, 26, 'PaintWhite', **far)
    l.box(-69, -57, 44, 54, 26, 33, 'PaintWhite', **far)
    l.box(-66, -60, 47, 51, 33, 41, 'PaintAmber', **far)
    for y in (-62, -40, -18, 4, 24):
        l.box(-70, -56, y - 7, y + 7, 10.4, 12.6, 'ContainerMoss' if y % 4 else 'ContainerRust', **far)
    # Sheds and silos behind the walls.
    for x0, x1, y0, y1, height, paint in ((4, 40, -86, -50, 15, 'Cladding'), (46, 74, -92, -52, 22, 'Brick'), (80, 120, -80, -48, 13, 'CladdingDark'),
                                          (104, 140, -40, 8, 18, 'Brick'), (106, 130, 14, 50, 26, 'Cladding'), (60, 98, 52, 84, 14, 'CladdingDark'), (8, 48, 54, 90, 17, 'Brick')):
        l.box(x0, x1, y0, y1, -3, height, paint, **far)
        l.box(x0 - 0.5, x1 + 0.5, y0 - 0.5, y1 + 0.5, height, height + 0.8, 'SteelDark', **far)
    for i in range(4):
        l.mesh(KIT + 'Column', 112 + i * 11, 64, 13, scale=(9, 9, 34), material='ConcreteLight', **far)
    for x, y, yaw in ((-22, -70, 0), (-22, -96, 0), (-24, 88, 0), (150, -60, 40)):
        l.prop('GantryLeg', x, y - 14, -2, 90, scale=(3, 3, 3), **far)
        l.prop('GantryLeg', x, y + 14, -2, 90, scale=(3, 3, 3), **far)
        l.prop('GantryBeam', x, y, 26, yaw, scale=(3, 3, 3), **far)
    # Stacks that peek over the west and east walls.
    rng = random.Random(21)
    paints = ['Rust', 'Navy', 'Ochre', 'Moss', 'Bone', 'Teal']
    for x in range(2, 96, 7):
        for side, y in ((-1, -46.5), (1, 48.5)):
            for level in range(rng.randint(2, 4)):
                l.prop('Container_' + rng.choice(paints), x + 3.2, y, level * 2.6 + 0.2, rng.choice((0, 180)), **far)


def gameplay(l):
    l.folder = 'Gameplay/Spawns'
    for i, (x, y) in enumerate(((3.5, -3), (3.5, -1), (3.5, 1), (3.5, 3), (5.6, -2), (5.6, 0), (5.6, 2), (7.4, -1))):
        l.start(SIDE.ATTACK, x, y, 0)
    for x, y in ((92.5, -6), (92.5, -2), (92.5, 5), (92.5, 8), (90, -7.5), (90, -4), (90, 0), (90, 4)):
        l.start(SIDE.DEFENSE, x, y, 180)
    l.folder = 'Gameplay/Zones'
    l.zone(unreal.TacBuyZone, 0, 12.6, -12, 12, 4, (600, 600, 200), 'Buy_Attack', side=SIDE.ATTACK)
    l.zone(unreal.TacBuyZone, 84.5, 96, -14, 14, 4, (600, 600, 200), 'Buy_Defense', side=SIDE.DEFENSE)
    l.zone(unreal.TacObjectiveSite, 60, 71, -33.6, -24.4, 3, (400, 400, 150), 'Site_C', site_id='C', display_name='Pumphouse')
    l.zone(unreal.TacObjectiveSite, 60, 71, 25.0, 35.4, 3, (400, 400, 150), 'Site_D', site_id='D', display_name='Gantry')

    l.folder = 'Gameplay/Bots'
    hold, route, guard, smoke, choke = ROLE.HOLD, ROLE.ROUTE, ROLE.GUARD, ROLE.SMOKE_TARGET, ROLE.CHOKE
    for role, site, x, y, yaw, z in (
            # C (Pumphouse): gate, side door, drain, deck, link.
            (hold, 'C', 71.6, -31.6, 180, 0), (hold, 'C', 75.4, -24.2, 195, 1.5), (hold, 'C', 66.6, -20.6, 180, 0), (hold, 'C', 58.4, -36.6, 160, 0),
            (hold, 'C', 64.8, -25.4, 165, 0), (hold, 'C', 73.6, -20.2, 190, 0),
            (route, 'C', 48.6, -34.6, 0, 0), (route, 'C', 48.6, -22.8, 0, 0), (route, 'C', 36.0, -34.6, 0, 0), (route, 'C', 32.2, -24.6, 0, 0), (route, 'C', 50.0, -1.0, 0, -2.5),
            (guard, 'C', 58.4, -33.6, 20, 0), (guard, 'C', 54.6, -24.4, 10, 0), (guard, 'C', 71.4, -21.4, -100, 0), (guard, 'C', 63.0, -22.4, -60, 0), (guard, 'C', 58.4, -36.8, 40, 0),
            (smoke, 'C', 71.2, -20.6, 0, 0), (smoke, 'C', 74.5, -30.4, 0, 0), (smoke, 'C', 66.5, -25.0, 0, 0),
            (choke, 'C', 50.0, -32.0, 0, 0), (choke, 'C', 50.4, -22.8, 0, 0), (choke, 'C', 54.5, -15.0, 0, 0),
            # D (Gantry): gate, small door, catwalk, link.
            (hold, 'D', 71.2, 33.6, 190, 0), (hold, 'D', 72.0, 24.4, 160, 0), (hold, 'D', 76.0, 28.0, 175, 0), (hold, 'D', 66.6, 36.4, 200, 0),
            (hold, 'D', 65.0, 24.0, 150, 0), (hold, 'D', 60.2, 24.2, 200, 0),
            (route, 'D', 48.8, 32.6, 0, 0), (route, 'D', 48.8, 39.0, 0, 0), (route, 'D', 49.6, 18.6, 0, 3.0), (route, 'D', 30.4, 25.4, 0, 0), (route, 'D', 35.0, 39.6, 0, 0), (route, 'D', 50.0, 1.0, 0, -2.5),
            (guard, 'D', 59.4, 34.4, 10, 0), (guard, 'D', 55.2, 20.2, 40, 3.0), (guard, 'D', 71.6, 30.6, 5, 0), (guard, 'D', 62.4, 24.0, 60, 0), (guard, 'D', 68.0, 37.6, -30, 0),
            (smoke, 'D', 75.8, 28.0, 0, 0), (smoke, 'D', 69.5, 21.0, 0, 0), (smoke, 'D', 71.6, 33.0, 0, 0),
            (choke, 'D', 49.6, 32.5, 0, 0), (choke, 'D', 49.0, 39.0, 0, 0), (choke, 'D', 59.5, 19.6, 0, 1.6)):
        l.point(role, site, x, y, yaw, z)
    l.navigation(-1, 97, -39, 43, -4, 7)


def industrial_divide():
    log('Industrial Divide')
    l = Level('L_IndustrialDivide', unreal.TacGameMode)
    ground(l)
    shell(l)
    quays(l)
    container_row(l)
    divide(l)
    pumphouse(l)
    switch_house(l)
    warehouse(l)
    gantry(l)
    control_yard(l)
    skyline(l)
    gameplay(l)
    l.environment()
    l.folder = 'Audio'
    l.sound('Amb_Harbour', 20, 0, 6, 0.55, None)
    l.save()


# ----------------------------------------------------------------------------------------------------------------------
# Dry Dock Range
# ----------------------------------------------------------------------------------------------------------------------

def practice_range():
    log('Dry Dock Range')
    l = Level('L_DryDockRange', unreal.TacPracticeMode)
    l.folder = 'Structure'
    l.box(-4, 64, -16, 16, -1, 0, 'Concrete')
    l.wall('y', -4, -16, 16, 'ConcreteMid', 6)
    l.wall('y', 64, -16, 16, 'ConcreteMid', 6)
    l.wall('x', -16, -4, 64, 'ConcretePump', 6)
    l.wall('x', 16, -4, 64, 'ConcreteGantry', 6)
    l.box(5.8, 6.0, -16, 4, 0.0, 0.02, 'PaintAmber', shadow=False)
    # Distance marks every ten metres.
    for metres in (10, 20, 30, 40, 50):
        l.box(6 + metres - 0.06, 6 + metres + 0.06, -16, 4, 0.0, 0.02, 'PaintWhite', shadow=False)
    # Penetration wall: one panel per material, 15 cm thick, with a dummy behind each.
    l.folder = 'Penetration'
    for i, material in enumerate(('Wood', 'ContainerRust', 'Concrete', 'Tread', 'Steel')):
        l.box(18, 18.15, 5.2 + i * 2.1, 7.1 + i * 2.1, 0, 2.2, material)
    # Movement corner: stairs, deck, containers.
    l.folder = 'Movement'
    l.mesh(KIT + 'Stairs_High', 40, 12.5, 0)
    l.box(44.8, 52, 10.5, 14.5, 2.8, 3.0, 'Tread')
    l.box(45, 51.8, 10.7, 14.3, 0, 2.8, 'ConcreteDark')
    l.prop('Container_Teal', 34, 8, 0, 0)
    l.prop('Crate', 30, 8, 0, 5)
    l.prop('Crate', 38.6, 7.6, 0, 5)
    l.prop('Barrier', 26, 11, 0, 90)
    l.folder = 'Targets'

    def dummy(x, y, armor=False, patrol=0.0, side=SIDE.DEFENSE):
        actor = l.spawn(unreal.TacTrainingDummy, x, y, 0.95, 180, label='Dummy')
        props(actor, wears_armor=armor, patrol_distance=patrol, faction_look=side)
    for metres, y in ((10, -12), (20, -8), (30, -4), (50, 0)):
        dummy(6 + metres, y)
        dummy(6 + metres, y - 2.0, True, 0.0, SIDE.ATTACK)
    dummy(24, 1.5, False, 500)
    dummy(40, -12, True, 700)
    for i in range(5):
        dummy(20, 6.15 + i * 2.1)
    l.folder = 'Gameplay'
    for i in range(6):
        l.start(SIDE.ATTACK if i % 2 else SIDE.DEFENSE, 1, -10 + i * 2, 0)
    for side in (SIDE.ATTACK, SIDE.DEFENSE):
        l.zone(unreal.TacBuyZone, -4, 64, -16, 16, 6, (600, 600, 200), 'Buy', side=side)
    l.zone(unreal.TacObjectiveSite, 54, 62, 6, 14, 3, (400, 400, 150), 'Site_C', site_id='C', display_name='Training pad')
    for x in (4, 18, 32, 46, 58):
        for y in (-9, 8):
            l.lamp(x, y, 5.4, 0, 'LampTube', False, 2.0, 14)
    l.navigation(-4, 64, -16, 16, -1, 5)
    l.environment(sun_pitch=-58, sun_yaw=25)
    l.save()


# ----------------------------------------------------------------------------------------------------------------------
# Menu
# ----------------------------------------------------------------------------------------------------------------------

def figure(l, faction, x, y, yaw, weapon, clip):
    """Posed character with gear and weapon for the menu."""
    body = l.spawn(unreal.SkeletalMeshActor, x, y, 0, yaw - 90, label=faction)
    part = body.skeletal_mesh_component
    part.set_skeletal_mesh_asset(l.asset(build_characters.body_path(faction)))
    for slot, path in enumerate(build_characters.skin_paths(faction)):
        part.set_material(slot, l.asset(path))
    part.override_animation_data(l.asset('/Game/Characters/Mannequins/Anims/' + clip), True, True)
    keep = unreal.AttachmentRule.KEEP_RELATIVE

    def attach(mesh, socket, offset):
        piece = l.spawn(unreal.StaticMeshActor, 0, 0, 0, label=faction + ' gear')
        piece.static_mesh_component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
        piece.static_mesh_component.set_static_mesh(mesh)
        piece.static_mesh_component.set_collision_profile_name('NoCollision')
        piece.attach_to_component(part, socket, keep, keep, keep, False)
        piece.set_actor_relative_transform(offset, False, False)
    for gear in build_characters.attachments(faction):
        attach(gear.mesh, gear.bone, gear.offset)
    # Weapon space is +X forward, the grip socket points along +Y.
    grip = unreal.Transform(location=vec(0, 0, 0), rotation=unreal.Rotator(pitch=0, yaw=90, roll=0))
    for suffix in ('', '_Mag'):
        attach(l.asset(ROOT + '/Art/Weapons/SM_' + weapon + suffix), 'HandGrip_R', grip)


def menu():
    log('menu scene')
    l = Level('L_Menu', unreal.TacMenuMode)
    l.folder = 'Set'
    l.box(-8, 14, -12, 12, -0.5, 0, 'ConcreteDark')
    l.box(9, 10, -12, 12, 0, 7, 'ConcretePump')
    l.box(-8, 10, 8.5, 9, 0, 7, 'ConcreteMid')
    l.box(-8, 10, -9, -8.5, 0, 7, 'ConcreteMid')
    l.box(-8, 10, -9, 9, 6.6, 7, 'Roof')
    l.prop('Pump', 6.6, 4.6, 0, 90)
    l.prop('Tank', 6.4, -5.8, 0, 180)
    l.prop('Pipe', 8.7, 0, 3.0, 90)
    l.prop('Pipe', 8.7, 0, 3.6, 90)
    l.prop('CrateSteel', 3.0, 0.0, 0, 90)
    # The letters are read from their -X side.
    l.prop('SignC', 8.95, -0.6, 4.3, 0)
    l.mesh(ROOT + '/Art/Weapons/SM_BreachCore', 3.0, 0.0, 1.4, 20, (1.5, 1.5, 1.5), label='Core')
    figure(l, 'Cutwater', 2.6, -1.9, 168, 'PetrelAR', 'Rifle/MF_Rifle_Idle_ADS')
    figure(l, 'Tidewall', 2.4, 2.0, 196, 'KittiwakeRF', 'Rifle/MF_Rifle_Idle_ADS')
    l.folder = 'Light'
    core = l.spawn(unreal.PointLight, 2.2, 0.0, 2.1, label='CoreGlow')
    props(core.point_light_component, mobility=unreal.ComponentMobility.MOVABLE, intensity_units=unreal.LightUnits.CANDELAS, intensity=16.0, attenuation_radius=900.0,
          light_color=unreal.Color(r=255, g=120, b=50), cast_shadows=True)
    for x, y, red, green, blue, power in ((-1.5, -6.5, 255, 190, 140, 45.0), (-1.5, 6.5, 140, 220, 255, 45.0), (7.0, 0.0, 120, 200, 210, 30.0)):
        light = l.spawn(unreal.PointLight, x, y, 4.6, label='Fill')
        props(light.point_light_component, mobility=unreal.ComponentMobility.MOVABLE, intensity_units=unreal.LightUnits.CANDELAS, intensity=power, attenuation_radius=1500.0,
              light_color=unreal.Color(r=red, g=green, b=blue), cast_shadows=True, source_radius=30.0)
    # Off centre, so that the navigation on the left covers the wall instead of a figure.
    camera = l.spawn(unreal.CameraActor, -3.6, -1.15, 1.55, 0, 1.5, label='MenuCamera')
    props(camera.camera_component, field_of_view=68.0, constrain_aspect_ratio=False)
    l.environment(sun_pitch=-12, sun_yaw=180, sun=0.0, sky=0.15, exposure=0.0, fog=0.03)
    l.sound('Amb_Menu', 0, 0, 2, 0.8, None)
    l.sound('Amb_Pumps', 6, 4, 2, 0.15, None)
    l.save()


def build():
    build_extra_materials()
    wanted = __import__('os').environ.get('TAC_MAPS', 'divide range menu').split()
    if 'divide' in wanted:
        industrial_divide()
    if 'range' in wanted:
        practice_range()
    if 'menu' in wanted:
        menu()


if __name__ == '__main__':
    build()
