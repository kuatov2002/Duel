"""Compares the bone hierarchies behind two animation clips and reports the difference.

Used to decide how clips from a pack get onto the project's Manny: identical bone names,
parents and reference pose mean the clips can simply be re-pointed at the project's skeleton;
anything else goes through an IK Retargeter.

Run inside the editor with A and B set to one clip from each side, e.g.
    A = '/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'
    B = '/Game/GDHAnimSample/OneHaned/Animation/RM/A_AwesomeSwordAnimationsV4_AttackCombo8_Stage1_RM'
    exec(open(r'<repo>/Scripts/Editor/CompareSkeletons.py', encoding='utf-8').read())
The text is left in `result`.
"""
import unreal

ape = unreal.AnimPoseExtensions
al = unreal.AnimationLibrary


def bones(clip_path):
    """(skeleton path, {bone: (parent, reference translation)}) for the skeleton of a clip."""
    clip = unreal.EditorAssetLibrary.load_asset(clip_path)
    skeleton = clip.get_editor_property('skeleton')
    pose = ape.get_reference_pose(skeleton)
    found = {}
    for name in ape.get_bone_names(pose):
        path = al.find_bone_path_to_root(clip, name)
        t = ape.get_bone_pose(pose, name, unreal.AnimPoseSpaces.LOCAL).translation
        found[str(name)] = (str(path[1]) if len(path) > 1 else '', (t.x, t.y, t.z))
    return skeleton.get_path_name(), found


a_skeleton, a_bones = bones(A)
b_skeleton, b_bones = bones(B)
lines = ['A %s: %d bones' % (a_skeleton, len(a_bones)), 'B %s: %d bones' % (b_skeleton, len(b_bones))]
only_a = sorted(set(a_bones) - set(b_bones))
only_b = sorted(set(b_bones) - set(a_bones))
lines.append('only in A (%d): %s' % (len(only_a), ', '.join(only_a)))
lines.append('only in B (%d): %s' % (len(only_b), ', '.join(only_b)))
reparented = [n for n in a_bones if n in b_bones and a_bones[n][0] != b_bones[n][0]]
lines.append('different parent (%d): %s' % (len(reparented), ', '.join(reparented)))
moved = []
for n in a_bones:
    if n in b_bones:
        d = sum((x - y) ** 2 for x, y in zip(a_bones[n][1], b_bones[n][1])) ** 0.5
        if d > 0.1:
            moved.append('%s %.1f cm' % (n, d))
lines.append('reference pose differs by more than 1 mm (%d): %s' % (len(moved), ', '.join(moved[:40])))
result = '\n'.join(lines)
