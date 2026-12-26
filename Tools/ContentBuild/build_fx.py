"""Niagara systems: muzzle flash, tracer, surface impacts, utility and the Core.

Systems are assembled from the engine's own modules through the Niagara toolset. Every emitter is a small burst or
stream of sprites using the two textureless particle materials of build_materials.py, so the whole set costs two
shaders and stays cheap in a ten-player fight.

Orientation: +X of the component is the surface normal (impacts) or the barrel (muzzle). Sizes are centimetres and
follow the component scale.
"""
import json

import unreal

from tac_common import *

FX = ROOT + '/FX'
GLOW = ROOT + '/Art/Materials/M_Tac_ParticleGlow'
SOFT = ROOT + '/Art/Materials/M_Tac_ParticleSoft'
TEMPLATE = '/Niagara/DefaultAssets/Templates/Emitters/OmnidirectionalBurst.OmnidirectionalBurst'
SPAWN_RATE = '/Niagara/Modules/Emitter/SpawnRate.SpawnRate'
TOOLSET = 'NiagaraToolsets.NiagaraToolset_System'


def call(tool, **arguments):
    result = unreal.ToolsetRegistry.execute_tool(TOOLSET, tool, json.dumps(arguments))
    if not result.is_complete:
        raise RuntimeError('Niagara %s did not complete' % tool)
    if result.error:
        raise RuntimeError('Niagara %s: %s' % (tool, result.error[:700]))
    return json.loads(result.value).get('returnValue') if result.value else None


def ref(path):
    return {'refPath': path}


def vector_text(values):
    return 'float%d(%s)' % (len(values), ', '.join('%.4f' % v for v in values))


def between(low, high):
    """Uniform random value, drawn once per particle where it is used in a spawn script."""
    return '%.4f' % low if low == high else 'lerp(%.4f, %.4f, rand(1.0))' % (low, high)


class System:
    def __init__(self, name):
        log('fx ' + name)
        self.path = '%s/NS_%s' % (FX, name)
        if EAL.does_asset_exist(self.path):
            EAL.delete_asset(self.path)
        # The toolset can only copy a template, and every template brings emitters along. The factory makes an empty one.
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        if not tools.create_asset('NS_' + name, FX, unreal.NiagaraSystem, unreal.NiagaraSystemFactoryNew()):
            raise RuntimeError('could not create ' + self.path)
        self.ref = ref('%s.NS_%s' % (self.path, name))
        self.emitters = []

    def summary(self):
        return [emitter['emitterName'] for emitter in call('GetSystemSummary', system=self.ref)['emitters']]

    def user_position(self, name):
        call('AddUserVariables', system=self.ref, variablesToAdd=[{
            'name': name, 'type': {'classStructOrEnum': ref('/Script/Niagara.NiagaraPosition')},
            'defaultValue': {'struct': ref('/Script/Niagara.NiagaraPosition'), 'value': {'x': 1000, 'y': 0, 'z': 0}}}])

    def done(self):
        if self.summary() != self.emitters:
            raise RuntimeError('%s contains %s instead of %s' % (self.path, self.summary(), self.emitters))
        # Compilation finishes in the background. The test FPSgame.Content.Effects waits for it and checks the result.
        save(load(self.path))


class Emitter:
    """One group of particles. Arguments that accept a pair are random ranges.

    count      particles of a burst           rate      particles per second of an endless stream
    life       seconds                        size      sprite size
    color      linear RGB, may exceed 1       alpha     opacity at birth
    speed      cm/s along a cone              cone      full cone angle in degrees, 360 = all directions
    axis       cone axis in component space   gravity   cm/s^2 downwards
    grow       size factor at birth and death stretch   length factor along the direction of travel
    radius     spawn inside a sphere          delay     seconds before the burst
    """

    def __init__(self, system, name, material, count=1, rate=None, life=(0.1, 0.1), size=(10, 10), color=(1, 1, 1), alpha=1.0,
                 speed=(0, 0), cone=0.0, axis=(1, 0, 0), gravity=0.0, drag=0.0, grow=(1.0, 1.0), stretch=0.0, radius=1.0, delay=0.0,
                 local=False, light=0.0, lifetime=None, velocity=None):
        self.system, self.name = system, name
        self.base = {'system': system.ref, 'emitterName': name}
        topology = call('AddEmitter', system=system.ref, templateEmitter=ref(TEMPLATE), emitterName=name)
        system.emitters.append(name)
        self.scripts = {}
        for stage in ('emitterSpawnScript', 'emitterUpdateScript', 'particleSpawnScript', 'particleUpdateScript'):
            stack = topology.get(stage) or {}
            for module in stack.get('modules', []):
                self.scripts[module['moduleName']] = stack['scriptName']

        if rate:
            self.enum('EmitterState', 'Loop Behavior', '/Niagara/Enums/ENiagara_EmitterStateOptions', 0)
            call('RemoveModule', moduleRef=self.module('SpawnBurst_Instantaneous'))
            added = call('AddModule', moduleLocationRef=dict(self.base, scriptName=self.scripts['EmitterState']), moduleAsset=ref(SPAWN_RATE))
            self.scripts[added['moduleName']] = self.scripts['EmitterState']
            self.number(added['moduleName'], 'SpawnRate', rate)
        else:
            self.value('SpawnBurst_Instantaneous', 'Spawn Count', 'NiagaraInt32', {'value': count})
            self.number('SpawnBurst_Instantaneous', 'Spawn Time', delay)

        init = 'InitializeParticle'
        if lifetime:
            self.enum(init, 'Lifetime Mode', '/Niagara/Enums/ENiagara_LifetimeMode', 0)
            self.hlsl(init, 'Lifetime', lifetime)
        else:
            self.number(init, 'Lifetime Min', life[0])
            self.number(init, 'Lifetime Max', life[1])
        self.hlsl(init, 'Color', 'float4(%s, %.4f)' % (', '.join('%.4f' % c for c in color), alpha))
        self.hlsl(init, 'Uniform Sprite Size Min', '%.3f * Engine.Owner.Scale.x' % size[0])
        self.hlsl(init, 'Uniform Sprite Size Max', '%.3f * Engine.Owner.Scale.x' % size[1])
        self.number('ShapeLocation', 'Sphere Radius', max(radius, 0.01))

        mode = '/Niagara/Enums/Utility/ENiagara_VelocityMode'
        if velocity:
            self.enum('AddVelocity', 'Velocity Mode', mode, 0)
            self.hlsl('AddVelocity', 'Velocity', velocity)
            self.enum('AddVelocity', 'Rotation Coordinate Space', '/Script/Niagara.ENiagaraCoordinateSpace', 'World', optional=True)
        elif cone >= 360:
            self.hlsl('AddVelocity', 'Velocity Speed', between(*speed))
            self.value('AddVelocity', 'Origin Offset', 'Vector3f', {'x': 0, 'y': 0, 'z': 0}, '/Script/CoreUObject.')
        else:
            self.enum('AddVelocity', 'Velocity Mode', mode, 2)
            self.hlsl('AddVelocity', 'Velocity Speed', between(*speed))
            self.value('AddVelocity', 'Cone Axis', 'Vector3f', dict(zip('xyz', axis)), '/Script/CoreUObject.')
            self.number('AddVelocity', 'Cone Angle', max(cone, 0.1))
        self.value('GravityForce', 'Gravity', 'Vector3f', {'x': 0, 'y': 0, 'z': -gravity}, '/Script/CoreUObject.')
        self.number('Drag', 'Drag', drag)

        age = 'Particles.NormalizedAge'
        factor = 'lerp(%.3f, %.3f, 1.0 - pow(1.0 - %s, 2.0))' % (grow[0], grow[1], age)
        self.hlsl('ScaleSpriteSize', 'Scale Factor', 'float2(1.0, %.3f) * %s' % (stretch, factor) if stretch else 'float2(1.0, 1.0) * ' + factor)
        self.hlsl('ScaleColor', 'Scale Alpha', 'saturate(%s * 14.0 + 0.25) * pow(1.0 - %s, 1.4)' % (age, age) if grow[1] > 1.5 else 'pow(1.0 - %s, 0.8)' % age)

        renderer = {'Material': ref('%s.%s' % (material, split(material)[1])), 'bCastShadows': False}
        if stretch:
            renderer['Alignment'] = 'VelocityAligned'
        call('SetRendererData', rendererRef=dict(self.base, rendererIndex=0), rendererData={'propertyValues': json.dumps(renderer)})
        if light:
            added = call('AddRenderer', newRendererLocation=self.base, rendererClass=ref('/Script/Niagara.NiagaraLightRendererProperties'))
            call('SetRendererData', rendererRef=dict(self.base, rendererIndex=added.get('index', 1) if isinstance(added, dict) else 1),
                 rendererData={'propertyValues': json.dumps({'RadiusScale': light, 'bAffectsTranslucency': False})})
        if local:
            call('SetEmitterData', emitterRef=self.base, emitterData={'propertyValues': json.dumps({'bLocalSpace': True})})

    def module(self, module):
        return dict(self.base, scriptName=self.scripts[module], moduleName=module)

    def _set(self, module, name, data):
        call('SetStackInputData', stackInputRef=dict(self.module(module), inputNameStack=[name]), inputData=data)

    def value(self, module, name, kind, value, package='/Script/Niagara.'):
        self._set(module, name, {'struct': ref(package + kind), 'value': value})

    def number(self, module, name, value):
        self.value(module, name, 'NiagaraFloat', {'value': value})

    def hlsl(self, module, name, text):
        self._set(module, name, {'struct': ref('/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'), 'value': {'hlslExpression': text}})

    def enum(self, module, name, path, entry, optional=False):
        short = path.rsplit('/', 1)[1].rsplit('.', 1)[-1]
        full = path if path.startswith('/Script') else '%s.%s' % (path, short)
        label = '%s::%s' % (short, entry if isinstance(entry, str) else 'NewEnumerator%d' % entry)
        try:
            self._set(module, name, {'struct': ref('/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'), 'value': {'enum': ref(full), 'enumName': label}})
        except RuntimeError:
            if not optional:
                raise


# ----------------------------------------------------------------------------------------------------------------------
# Systems
# ----------------------------------------------------------------------------------------------------------------------

def weapons():
    s = System('Muzzle')
    Emitter(s, 'Core', GLOW, 2, life=(0.035, 0.055), size=(11, 17), color=(14, 7.5, 2.6), speed=(80, 200), cone=10, grow=(0.7, 1.2), local=True, light=16.0)
    Emitter(s, 'Petals', GLOW, 6, life=(0.03, 0.05), size=(3.2, 4.8), color=(12, 5.5, 1.5), speed=(260, 620), cone=85, grow=(1.0, 0.5), stretch=4.5, local=True)
    Emitter(s, 'Wisp', SOFT, 2, life=(0.25, 0.45), size=(4, 7), color=(0.42, 0.43, 0.44), alpha=0.16, speed=(40, 120), cone=25, gravity=-70, drag=2.5, grow=(0.8, 3.0))
    s.done()

    s = System('Tracer')
    s.user_position('TracerEnd')
    path = '(User.TracerEnd - Engine.Owner.Position)'
    Emitter(s, 'Streak', GLOW, 1, size=(2.6, 3.2), color=(7.5, 5.0, 2.2), alpha=0.85, stretch=85.0, radius=0.01,
            lifetime='max(length(%s), 1.0) / 30000.0' % path, velocity='normalize(%s + float3(0.0, 0.0, 0.001)) * 30000.0' % path)
    s.done()


def impacts():
    def dusty(name, dust, chip, amount=1.0, chips=9):
        s = System('Impact_' + name)
        # Unlit, so it has to stay below the brightness of a wall in the shade.
        haze = tuple(c * 0.62 for c in dust)
        Emitter(s, 'Dust', SOFT, int(5 * amount), life=(0.3, 0.6), size=(5, 8), color=haze, alpha=0.3, speed=(60, 190), cone=70, gravity=60, drag=3.5, grow=(0.6, 2.8))
        Emitter(s, 'Jet', SOFT, 2, life=(0.18, 0.3), size=(3, 5), color=haze, alpha=0.45, speed=(260, 420), cone=16, drag=5.0, grow=(0.7, 2.6))
        Emitter(s, 'Chips', SOFT, chips, life=(0.35, 0.7), size=(0.8, 1.7), color=chip, speed=(140, 420), cone=95, gravity=980, drag=0.4, grow=(1.0, 0.8))
        s.done()

    def sparking(name, count, hot):
        s = System('Impact_' + name)
        Emitter(s, 'Flash', GLOW, 1, life=(0.05, 0.07), size=(13, 18), color=tuple(c * 0.6 for c in hot), grow=(1.0, 0.6))
        Emitter(s, 'Sparks', GLOW, count, life=(0.16, 0.42), size=(0.7, 1.2), color=hot, speed=(260, 820), cone=110, gravity=980, drag=0.8, grow=(1.0, 0.5), stretch=7.0)
        Emitter(s, 'Haze', SOFT, 2, life=(0.25, 0.45), size=(4, 7), color=(0.3, 0.31, 0.32), alpha=0.22, speed=(40, 110), cone=60, drag=3.0, grow=(0.7, 2.4))
        s.done()

    dusty('Concrete', (0.46, 0.45, 0.42), (0.3, 0.29, 0.27))
    dusty('Wood', (0.4, 0.3, 0.19), (0.32, 0.2, 0.1), 0.6, 13)
    dusty('Dirt', (0.27, 0.21, 0.14), (0.16, 0.12, 0.08), 1.4, 12)
    dusty('Rubber', (0.14, 0.14, 0.14), (0.05, 0.05, 0.05), 0.6, 5)
    sparking('Metal', 14, (14, 7.0, 2.0))
    sparking('Grate', 8, (11, 6.0, 2.4))

    s = System('Impact_Glass')
    Emitter(s, 'Shards', GLOW, 16, life=(0.3, 0.7), size=(0.8, 1.9), color=(0.9, 1.3, 1.5), speed=(100, 380), cone=120, gravity=980, drag=0.3, grow=(1.0, 0.7))
    Emitter(s, 'Powder', SOFT, 3, life=(0.2, 0.4), size=(4, 7), color=(0.6, 0.68, 0.72), alpha=0.3, speed=(50, 140), cone=80, drag=3.5, grow=(0.6, 2.2))
    s.done()

    s = System('Impact_Water')
    Emitter(s, 'Spray', SOFT, 14, life=(0.3, 0.6), size=(1.2, 2.6), color=(0.62, 0.72, 0.76), alpha=0.7, speed=(160, 460), cone=45, gravity=980, drag=0.3, grow=(1.0, 0.8))
    Emitter(s, 'Mist', SOFT, 3, life=(0.3, 0.5), size=(7, 12), color=(0.6, 0.68, 0.7), alpha=0.25, speed=(40, 110), cone=60, drag=2.5, grow=(0.6, 2.4))
    s.done()

    # Suits vent pressurised lining when pierced: reads instantly as a hit without gore.
    s = System('Impact_Suit')
    Emitter(s, 'Vent', SOFT, 4, life=(0.16, 0.32), size=(3.5, 6), color=(0.5, 0.1, 0.07), alpha=0.6, speed=(80, 260), cone=55, drag=4.0, grow=(0.6, 2.2))
    Emitter(s, 'Fleck', SOFT, 6, life=(0.2, 0.4), size=(0.8, 1.5), color=(0.32, 0.04, 0.03), speed=(120, 340), cone=80, gravity=800, grow=(1.0, 0.7))
    s.done()


def utility():
    def blast(name, scale, sparks, light):
        s = System(name)
        Emitter(s, 'Flash', GLOW, 1, life=(0.09, 0.12), size=(420 * scale, 480 * scale), color=(10, 6.5, 3.2), grow=(0.5, 1.2), light=light)
        Emitter(s, 'Fire', GLOW, 16, life=(0.18, 0.42), size=(70 * scale, 120 * scale), color=(5.0, 1.7, 0.35), speed=(200 * scale, 780 * scale), cone=360, drag=5.0, grow=(0.6, 1.4), radius=30 * scale)
        Emitter(s, 'Smoke', SOFT, 18, life=(0.8, 1.7), size=(80 * scale, 130 * scale), color=(0.13, 0.125, 0.12), alpha=0.62, speed=(120 * scale, 520 * scale), cone=360, gravity=-90, drag=3.2, grow=(0.5, 2.4), radius=40 * scale)
        Emitter(s, 'Dust', SOFT, 14, life=(0.7, 1.3), size=(60 * scale, 90 * scale), color=(0.34, 0.32, 0.28), alpha=0.34, speed=(500 * scale, 900 * scale), cone=178, axis=(0, 0, 1), gravity=200, drag=3.6, grow=(0.5, 2.6))
        Emitter(s, 'Sparks', GLOW, sparks, life=(0.35, 0.9), size=(2.0, 3.4), color=(12, 5.5, 1.4), speed=(700 * scale, 2100 * scale), cone=360, gravity=980, drag=1.1, grow=(1.0, 0.4), stretch=9.0)
        return s

    blast('Frag', 1.0, 46, 900.0).done()

    s = blast('CoreDetonation', 3.4, 90, 3600.0)
    Emitter(s, 'Afterglow', GLOW, 10, life=(0.8, 1.5), size=(260, 420), color=(2.6, 0.75, 0.16), speed=(80, 420), cone=360, gravity=-120, drag=1.6, grow=(0.8, 1.8), radius=160, delay=0.12)
    Emitter(s, 'Column', SOFT, 22, life=(2.2, 4.0), size=(260, 420), color=(0.1, 0.1, 0.105), alpha=0.7, speed=(300, 1100), cone=50, axis=(0, 0, 1), gravity=-140, drag=1.1, grow=(0.5, 2.3), radius=160, delay=0.1)
    s.done()

    s = System('Flash')
    Emitter(s, 'Burst', GLOW, 2, life=(0.08, 0.16), size=(380, 520), color=(16, 18, 20), grow=(0.6, 1.3), light=1400.0)
    Emitter(s, 'Arcs', GLOW, 34, life=(0.12, 0.34), size=(2.0, 3.6), color=(7, 11, 14), speed=(500, 1500), cone=360, drag=2.0, grow=(1.0, 0.3), stretch=12.0)
    Emitter(s, 'Residue', SOFT, 6, life=(0.6, 1.1), size=(26, 44), color=(0.55, 0.58, 0.6), alpha=0.3, speed=(40, 160), cone=360, gravity=-30, drag=2.0, grow=(0.6, 2.4))
    s.done()

    s = System('SmokePop')
    Emitter(s, 'Jet', SOFT, 12, life=(0.6, 1.2), size=(16, 30), color=(0.5, 0.52, 0.53), alpha=0.55, speed=(160, 460), cone=360, gravity=-40, drag=2.6, grow=(0.6, 3.0))
    s.done()

    s = System('FireBurst')
    Emitter(s, 'Flash', GLOW, 1, life=(0.12, 0.16), size=(260, 320), color=(8, 3.4, 0.8), grow=(0.6, 1.2), light=700.0)
    Emitter(s, 'Splash', GLOW, 26, life=(0.35, 0.8), size=(9, 18), color=(8, 2.7, 0.5), speed=(260, 720), cone=150, axis=(0, 0, 1), gravity=980, drag=0.7, grow=(1.0, 0.4))
    s.done()

    s = System('Fire')
    Emitter(s, 'Flames', GLOW, rate=24, life=(0.4, 0.85), size=(34, 58), color=(3.4, 1.05, 0.16), speed=(50, 150), cone=24, axis=(0, 0, 1), gravity=-190, drag=0.6, grow=(1.1, 0.35), radius=34)
    Emitter(s, 'Tongues', GLOW, rate=9, life=(0.3, 0.6), size=(14, 24), color=(7, 3.0, 0.6), speed=(90, 210), cone=16, axis=(0, 0, 1), gravity=-240, grow=(1.0, 0.3), stretch=2.2, radius=26)
    Emitter(s, 'Embers', GLOW, rate=5, life=(0.8, 1.6), size=(1.2, 2.2), color=(9, 3.2, 0.6), speed=(60, 200), cone=60, axis=(0, 0, 1), gravity=-90, drag=0.5, radius=40)
    Emitter(s, 'Smoke', SOFT, rate=3, life=(1.2, 2.1), size=(30, 50), color=(0.07, 0.07, 0.07), alpha=0.3, speed=(60, 130), cone=24, axis=(0, 0, 1), gravity=-90, grow=(0.7, 2.6), radius=30)
    s.done()


def build():
    weapons()
    impacts()
    utility()


if __name__ == '__main__':
    build()
