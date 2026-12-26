"""Turns the bare mannequin into a dressed body.

The mannequin supplies proportions, skin weights and skeleton. Everything people see is added here:

  garments  The surface is smoothed, pushed outwards and folded near the joints. Where boots, gloves and trousers begin
            is written into the vertex colours and coloured by M_Tac_Cloth.
  gear      Rigid pieces are merged into the same mesh and follow a single bone. Ten players in full equipment are ten
            skinned meshes instead of eighty components.

Mesh space is that of the mannequin: +Y forward, -X right, +Z up. Gear pieces use the usual frame (+X forward,
+Y right) relative to their bone in the reference pose.
"""
import math

import unreal

from tac_common import *

QUERY, LIST, WEIGHTS = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_List, unreal.GeometryScript_BoneWeights
NORMALS, EDITS, MATERIAL = unreal.GeometryScript_Normals, unreal.GeometryScript_MeshEdits, unreal.GeometryScript_Materials

BOOT_TOP = 27.0         # cm above the ground
WAIST = 102.5
GLOVE_LENGTH = 6.0      # cm above the wrist

FINGERS = ('thumb', 'index', 'middle', 'ring', 'pinky')


def clamp(value, low=0.0, high=1.0):
    return max(low, min(high, value))


def bump(value, center, width):
    return math.exp(-((value - center) / width) ** 2)


def noise(x, y, z):
    """Cheap smooth noise in about -1..1. Only has to look irregular."""
    return (math.sin(0.31 * x + 1.7 * math.sin(0.11 * z + 0.4)) + math.sin(0.27 * y + 1.3 * math.sin(0.17 * x + 2.1)) + math.sin(0.23 * z + 1.9 * math.sin(0.13 * y + 1.2))) / 3.0


def reference(skeletal_mesh):
    """Bone name -> transform in the reference pose."""
    pose = unreal.AnimPoseExtensions.get_reference_pose(skeletal_mesh.skeleton)
    return lambda bone: unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)


def read_lod(skeletal_mesh, index):
    mesh = new_mesh()
    lod = unreal.GeometryScriptMeshReadLOD()
    props(lod, lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=index)
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(skeletal_mesh, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), lod)
    if mesh.get_triangle_count() < 1000:
        raise RuntimeError('could not read LOD %d of %s' % (index, skeletal_mesh.get_name()))
    return mesh


class Surface:
    """Vertices of a dynamic mesh as plain Python lists."""

    def __init__(self, mesh):
        self.mesh = mesh
        self.count = QUERY.get_num_vertex_i_ds(mesh)
        points = LIST.convert_vector_list_to_array(self._list(QUERY.get_all_vertex_positions(mesh, False)))
        self.points = [(p.x, p.y, p.z) for p in points]
        triangles = LIST.convert_triangle_list_to_array(self._list(QUERY.get_all_triangle_indices(mesh, True)))
        self.triangles = [(t.x, t.y, t.z) for t in triangles]
        _, bones = WEIGHTS.get_all_bones_info(mesh)
        self.bone_index = {str(bone.name): bone.index for bone in bones}
        names = {bone.index: str(bone.name) for bone in bones}
        self.bones = []
        for vertex in range(self.count):
            _, best, valid = WEIGHTS.get_largest_vertex_bone_weight(mesh, vertex)
            self.bones.append(names[best.bone_index] if valid else 'root')

        # Vertices are duplicated along UV seams. Treating them as one keeps the seams closed.
        welded = {}
        self.weld = [welded.setdefault((round(p[0], 3), round(p[1], 3), round(p[2], 3)), len(welded)) for p in self.points]
        self.welds = len(welded)

    @staticmethod
    def _list(result):
        for item in result if isinstance(result, (tuple, list)) else (result,):
            if not isinstance(item, (unreal.DynamicMesh, bool)):
                return item
        raise RuntimeError('unexpected result')

    def normals(self):
        """Area weighted normal per welded vertex."""
        sums = [[0.0, 0.0, 0.0] for _ in range(self.welds)]
        for a, b, c in self.triangles:
            pa, pb, pc = self.points[a], self.points[b], self.points[c]
            ux, uy, uz = pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]
            vx, vy, vz = pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]
            n = (vy * uz - vz * uy, vz * ux - vx * uz, vx * uy - vy * ux)      # Left-handed winding.
            for vertex in (a, b, c):
                s = sums[self.weld[vertex]]
                s[0] += n[0]
                s[1] += n[1]
                s[2] += n[2]
        result = []
        for s in sums:
            length = math.sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]) or 1.0
            result.append((s[0] / length, s[1] / length, s[2] / length))
        return result

    def smooth(self, amounts, rounds):
        """Laplacian smoothing. amounts: 0..1 per vertex. Takes the muscles out of the mannequin."""
        around = [set() for _ in range(self.welds)]
        for triangle in self.triangles:
            a, b, c = (self.weld[v] for v in triangle)
            around[a].update((b, c))
            around[b].update((a, c))
            around[c].update((a, b))
        place, amount = [None] * self.welds, [0.0] * self.welds
        for vertex, weld in enumerate(self.weld):
            place[weld] = self.points[vertex]
            amount[weld] = max(amount[weld], amounts[vertex])
        active = [w for w in range(self.welds) if amount[w] > 0.0 and around[w]]
        for _ in range(rounds):
            moved = {}
            for w in active:
                ring = around[w]
                scale = amount[w] * 0.6
                mean = [sum(place[n][axis] for n in ring) / len(ring) for axis in range(3)]
                moved[w] = tuple(place[w][axis] + (mean[axis] - place[w][axis]) * scale for axis in range(3))
            for w, p in moved.items():
                place[w] = p
        self.points = [place[w] for w in self.weld]

    def write(self, colors=None):
        EDITS.set_all_mesh_vertex_positions(self.mesh, LIST.convert_array_to_vector_list([vec(*p) for p in self.points]))
        if colors:
            unreal.GeometryScript_VertexColors.set_mesh_per_vertex_colors(self.mesh, LIST.convert_array_to_color_list(colors))


def dress(mesh, bone_at, detail=1.0):
    """Garments. detail scales the folds, coarse levels cannot show them."""
    surface = Surface(mesh)
    joints = {}
    for side in 'lr':
        shoulder, elbow, wrist = (bone_at(bone + side).translation for bone in ('upperarm_', 'lowerarm_', 'hand_'))
        along = (wrist - elbow).normal()
        joints[side] = (elbow, wrist, along)

    def part(bone):
        name = bone.rsplit('_', 1)[0]
        if name.startswith(FINGERS):
            return 'finger'
        if name.startswith('hand'):
            return 'hand'
        if name.startswith(('upperarm', 'lowerarm')):
            return 'arm'
        if name.startswith(('thigh', 'calf')):
            return 'leg'
        if name.startswith(('foot', 'ball')):
            return 'foot'
        if bone.startswith(('head', 'neck')):
            return 'head'
        return 'torso'

    parts = [part(bone) for bone in surface.bones]
    surface.smooth([{'torso': 1.0, 'leg': 0.9, 'arm': 0.6, 'foot': 0.5}.get(p, 0.0) for p in parts], 14)

    normals = surface.normals()
    colors, moved = [], []
    for vertex, (x, y, z) in enumerate(surface.points):
        kind = parts[vertex]
        boots = gloves = trousers = 0.0
        ripple = noise(x, y, z)
        swell = 0.0
        if kind in ('leg', 'foot', 'torso'):
            trousers = clamp(0.5 + (WAIST - z) / 8.0)
        if kind in ('leg', 'foot'):
            boots = clamp(0.5 + (BOOT_TOP - z) / 8.0)
        if kind in ('leg', 'foot'):
            if z < BOOT_TOP:
                swell = 1.15 + 0.5 * bump(z, BOOT_TOP - 1.5, 1.6) + 0.3 * bump(z, 2.0, 3.0)
            else:
                # Trousers: loose at the thigh, creased behind the knee, bloused over the boots.
                crease = 0.55 * bump(z, 49.0, 8.0) + 0.5 * bump(z, BOOT_TOP + 6.0, 5.0) + 0.22 * bump(z, 86.0, 8.0) + 0.1
                swell = 1.5 + 1.3 * bump(z, BOOT_TOP + 5.0, 5.5) + detail * crease * math.sin(z * 0.95 + 2.2 * ripple + 0.25 * x)
        elif kind == 'torso':
            crease = 0.4 * bump(z, 108.0, 7.0) + 0.12
            swell = 1.25 + detail * crease * math.sin(z * 0.9 + 2.6 * ripple)
        elif kind == 'head':
            swell = 0.25
        else:
            side = surface.bones[vertex][-1]
            elbow, wrist, along = joints[side]
            reach = (x - wrist.x) * along.x + (y - wrist.y) * along.y + (z - wrist.z) * along.z     # cm past the wrist
            bend = (x - elbow.x) * along.x + (y - elbow.y) * along.y + (z - elbow.z) * along.z
            gloves = clamp(0.5 + (reach + GLOVE_LENGTH) / 6.0)
            if reach > -GLOVE_LENGTH:
                # A wide gauntlet cuff over thin fingers.
                swell = {'finger': 0.22, 'hand': 0.42}.get(kind, 0.8) + 0.75 * clamp(1.0 - (reach + GLOVE_LENGTH) / 5.0)
            else:
                crease = 0.42 * bump(bend, 0.0, 6.0) + 0.3 * bump(reach, -GLOVE_LENGTH - 5.0, 4.0) + 0.08
                swell = 0.85 + detail * crease * math.sin(bend * 1.05 + 2.4 * ripple)
        nx, ny, nz = normals[surface.weld[vertex]]
        moved.append((x + nx * swell, y + ny * swell, z + nz * swell))
        colors.append(unreal.LinearColor(boots, gloves, trousers, 1.0))
    surface.points = moved
    surface.write(colors)
    return surface


def keep_only(mesh, starts):
    """Deletes every triangle that is not driven by bones with one of these names."""
    surface = Surface(mesh)
    wanted = [bone.startswith(starts) for bone in surface.bones]
    triangles = LIST.convert_index_list_to_array(Surface._list(QUERY.get_all_triangle_i_ds(mesh)))
    doomed = [index for index, corners in zip(triangles, surface.triangles) if not all(wanted[v] for v in corners)]
    if len(doomed) == len(triangles):
        raise RuntimeError('nothing would be left')
    EDITS.delete_triangles_from_mesh(mesh, LIST.convert_array_to_index_list(doomed, unreal.GeometryScriptIndexType.TRIANGLE))
    unreal.GeometryScript_MeshRepair.compact_mesh(mesh)


def attach(mesh, builder, place, bone, bone_index, first_slot):
    """Merges a finished gear piece that follows exactly one bone. place: piece space -> mesh space."""
    before = QUERY.get_num_vertex_i_ds(mesh)
    part = new_mesh()
    EDITS.append_mesh(part, builder.mesh, unreal.Transform())
    total = MATERIAL.get_max_material_id(part)
    total = total[0] if isinstance(total, (tuple, list)) else total
    for slot in range(total, -1, -1):
        MATERIAL.remap_material_i_ds(part, slot, slot + first_slot)
    EDITS.append_mesh(mesh, part, place)
    after = QUERY.get_num_vertex_i_ds(mesh)
    weight = unreal.GeometryScriptBoneWeight()
    props(weight, bone_index=bone_index[bone], weight=1.0)
    for vertex in range(before, after):
        WEIGHTS.set_vertex_bone_weights(mesh, vertex, [weight])
    return after - before


def write_skeletal_mesh(levels, source, path, materials):
    """levels: dynamic meshes from near to far."""
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    split_options = unreal.GeometryScriptSplitNormalsOptions()
    props(split_options, split_by_opening_angle=True, opening_angle_deg=52.0, split_by_face_group=False)
    for mesh in levels:
        NORMALS.compute_split_normals(mesh, split_options, unreal.GeometryScriptCalculateNormalsOptions())
    options = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
    props(options, enable_recompute_normals=False, enable_recompute_tangents=True, use_mesh_bone_proportions=True,
          materials={'Slot%d' % index: material for index, material in enumerate(materials)})
    result = unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh_lods(levels, source.skeleton, path, options)
    asset = result[0] if isinstance(result, (tuple, list)) else result
    if not asset:
        raise RuntimeError('could not create ' + path)
    props(asset, physics_asset=source.physics_asset)
    save(asset)
    log('%s: %s triangles' % (asset.get_name(), ', '.join(str(mesh.get_triangle_count()) for mesh in levels)))
    return asset
