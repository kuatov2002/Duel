"""Does a fighter's own weapon pass through its own body or the floor? (the task, section 3)

For every clip of every action montage of both fighters (Content/Duel/Actions), every 1/30 s: points at
25, 50, 75 and 100% of the blade (from the weapon's trace sockets, i.e. where the weapon is drawn) against
capsules around the hips and torso, head and legs (arms excluded: they hold the weapon), and against the
floor. Writes Saved/BladeClip.txt: per clip, the share of frames with a point inside, and the deepest point.

Run with the pythonscript commandlet.
"""
import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
OPT = unreal.AnimPoseEvaluationOptions()
WORLD = unreal.AnimPoseSpaces.WORLD
reg = unreal.AssetRegistryHelpers.get_asset_registry()
mesh = eal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
SOCK = {}
for i in range(mesh.num_sockets()):
    s = mesh.get_socket_by_index(i)
    SOCK[str(s.get_editor_property('socket_name'))] = (str(s.get_editor_property('bone_name')), s.get_editor_property('relative_location'))
# (from, to, radius cm) on Manny.
CAPSULES = [('pelvis', 'spine_04', 14.0), ('spine_04', 'head', 9.0), ('thigh_l', 'calf_l', 7.0), ('thigh_r', 'calf_r', 7.0), ('calf_l', 'foot_l', 5.0), ('calf_r', 'foot_r', 5.0)]


def seg_dist(p, a, b):
    ab, ap = b - a, p - a
    den = ab.dot(ab)
    t = max(0.0, min(1.0, ap.dot(ab) / den)) if den > 0 else 0.0
    return (p - (a + ab * t)).length()


assert seg_dist(unreal.Vector(3, 0, 5), unreal.Vector(0, 0, 0), unreal.Vector(0, 0, 10)) == 3.0  # self-check of the capsule test


def check(seq, prefix):
    base_bone, base = SOCK[prefix + 'Base']
    tip_bone, tip = SOCK[prefix + 'Tip']
    n = int(seq.get_play_length() * 30)
    bad = floor = 0
    deepest = below = 0.0
    for i in range(n + 1):
        pose = ape.get_anim_pose_at_time(seq, i / 30.0, OPT)
        b = ape.get_bone_pose(pose, base_bone, WORLD).transform_location(base)
        t = ape.get_bone_pose(pose, tip_bone, WORLD).transform_location(tip)
        pts = [b + (t - b) * f for f in (0.25, 0.5, 0.75, 1.0)]
        caps = [(ape.get_bone_pose(pose, a, WORLD).translation, ape.get_bone_pose(pose, c, WORLD).translation, r) for a, c, r in CAPSULES]
        inside = [r - seg_dist(p, a, c) for p in pts for a, c, r in caps if seg_dist(p, a, c) < r]
        if inside:
            bad += 1
            deepest = max(deepest, max(inside))
        ground = ape.get_bone_pose(pose, 'root', WORLD).translation.z
        low = ground - min(p.z for p in pts)
        if low > 3.0:
            floor += 1
            below = max(below, low)
    return 100.0 * bad / (n + 1), deepest, 100.0 * floor / (n + 1), below


rows = []
seen = set()
for data in reg.get_assets_by_path('/Game/Duel/Actions', False):
    if str(data.asset_class_path.asset_name) != 'AnimMontage':
        continue
    montage = eal.load_asset(str(data.package_name))
    prefix = 'GreatSword' if montage.get_name().startswith('AM_Boss') else 'Sword'
    for track in montage.get_editor_property('slot_anim_tracks'):
        for segment in track.get_editor_property('anim_track').get_editor_property('anim_segments'):
            seq = segment.get_editor_property('anim_reference')
            if seq and (seq.get_name(), prefix) not in seen:
                seen.add((seq.get_name(), prefix))
                body, deep, flo, below = check(seq, prefix)
                rows.append('%-28s %-26s body %5.1f%% of frames (deepest %4.1f cm)  floor %5.1f%% (deepest %4.1f cm)' % (montage.get_name(), seq.get_name(), body, deep, flo, below))
box = eal.load_asset('/Game/GreatSword/GreatSword/Weapon/GreatSword_01').get_bounding_box()
rows.append('~ GreatSword_01 bounds %s .. %s' % (box.min, box.max))
open(unreal.Paths.project_saved_dir() + 'BladeClip.txt', 'w').write('\n'.join(sorted(rows)))
