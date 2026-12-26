"""Second pass of the map build: bakes navigation into the maps and proves that bots can use them.

Runs inside a ticking editor (see BuildContent.ps1), not in a commandlet: the navigation system collects its geometry
on editor ticks and waits for static meshes to finish compiling.

A map fails the build if any tactical point or objective site cannot be reached from every team start. The walking
distances it prints are the first thing to look at when a map feels unfair.
"""
import os
import time
import traceback

import unreal

MAPS = '/Game/Tac/Maps'
SETTLE_TICKS = 40      # Lets components register with the navigation octree after a load.
PATIENCE_SECONDS = 600    # A cold derived data cache compiles every mesh first.


def log(text):
    unreal.log('[content] ' + text)


class Bake:
    def __init__(self, paths):
        self.pending = paths
        self.current = None
        self.ticks = 0
        self.opened = 0.0
        self.failed = False
        self.handle = unreal.register_slate_post_tick_callback(self.tick)

    def tick(self, _):
        try:
            self.advance()
        except Exception:
            unreal.log_error('[content] navigation failed\n' + traceback.format_exc())
            self.failed = True
            self.finish()

    def advance(self):
        self.ticks += 1
        if self.current is None:
            if not self.pending:
                log('navigation finished')
                self.finish()
                return
            self.current = self.pending.pop(0)
            self.ticks = 0
            self.opened = time.monotonic()
            if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(self.current):
                raise RuntimeError('cannot open ' + self.current)
            return
        # The navigation system stays locked while meshes are compiling. Building earlier would silently see no geometry.
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            self.ticks = 0
            if time.monotonic() - self.opened > PATIENCE_SECONDS:
                raise RuntimeError('navigation stayed locked in ' + self.current)
            return
        if self.ticks < SETTLE_TICKS:
            return
        self.bake()
        self.current = None

    def bake(self):
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
        if not any(isinstance(a, unreal.NavMeshBoundsVolume) for a in actors):
            log('%s has no navigation volume, skipped' % self.current)
            return
        unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')    # Blocks until done.
        self.verify(world, actors)
        if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
            raise RuntimeError('cannot save ' + self.current)

    def verify(self, world, actors):
        def floor(actor):
            # Markers float at waist height; paths are queried near the ground.
            place = actor.get_actor_location()
            if isinstance(actor, unreal.TacObjectiveSite):
                origin, extent = actor.get_actor_bounds(False)
                return unreal.Vector(origin.x, origin.y, origin.z - extent.z + 20.0)
            return unreal.Vector(place.x, place.y, place.z - 70.0)
        starts = [a for a in actors if isinstance(a, unreal.TacTeamStart)]
        goals = [a for a in actors if isinstance(a, (unreal.TacTacticalPoint, unreal.TacObjectiveSite))]
        problems, distances = [], {}
        for goal in goals:
            for start in starts:
                path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, floor(start), floor(goal))
                if not path or not path.is_valid() or path.is_partial():
                    problems.append(goal.get_actor_label() + str(goal.get_actor_location().to_tuple()))
                elif isinstance(goal, unreal.TacObjectiveSite):
                    side = 'attack' if start.get_editor_property('side') == unreal.TacSide.ATTACK else 'defense'
                    distances.setdefault((goal.get_editor_property('site_id'), side), []).append(path.get_path_length() / 100.0)
        for (site, side), lengths in sorted(distances.items(), key=str):
            log('%s: %s spawn to site %s %.0f m' % (self.current.rsplit('/', 1)[1], side, site, sum(lengths) / len(lengths)))
        unreachable = sorted(set(problems))
        if unreachable:
            raise RuntimeError('%s: %d of %d goals unreachable: %s' % (self.current, len(unreachable), len(goals), ', '.join(unreachable[:12])))
        log('%s: navigation verified, %d goals from %d starts' % (self.current.rsplit('/', 1)[1], len(goals), len(starts)))

    def finish(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        unreal.SystemLibrary.quit_editor()


wanted = os.environ.get('TAC_MAPS_TO_BAKE', '').split()
paths = [str(p).split('.')[0] for p in unreal.EditorAssetLibrary.list_assets(MAPS, False, False)]
BAKE = Bake([p for p in paths if not wanted or p.rsplit('/', 1)[1] in wanted])
