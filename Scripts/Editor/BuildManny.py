"""Prepares the project's Manny for sword fighting. Run through the editor's MCP Python tool
(it uses `await call_tool` for the sockets) after RetargetClips.py. Safe to re-run.

1. Sockets on the Manny mesh: where each sword is held, and the three points of each blade
   the weapon trace follows.
2. BS_Duel_Locomotion: a copy of the template's 8-way walk/jog blend space.
3. Root motion for the four evades: the clips are in place, so the travel is written into the
   root bone as a fast-start, soft-end curve (REFERENCE_SPEC, H).

The log is left in `result`.
"""
import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
log = []

MANNY = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
GDH = '/Game/GDHAnimSample/Demo/Character/'
# Sword mesh SM_Sword, measured: point at z = 0, guard at 66..75 cm, grip up to the pommel at 100.
BLADE_POINTS = (('Base', 60.0), ('Mid', 31.0), ('Tip', 2.0))
# (grip socket to create, pack mesh to copy its 'Weapon' socket from, sword scale, prefix of the blade sockets)
SWORDS = [
    ('Weapon', GDH + 'Characters_OneHandedSword/Mannequins/Meshes/SKM_Manny_Sword', 1.0, 'Weapon'),
    # The pack holds its two-handed sword 1.26 times further out; the same factor is the sword's size.
    ('Weapon2H', GDH + 'Character_TwoHandedSword/Mannequins/Meshes/SKM_Manny', 1.26, 'Weapon2H'),
]

mesh = eal.load_asset(MANNY)
existing = [str(n) for n in await call_tool('EditorToolset.SkeletalMeshToolset.GetSocketNames', mesh=mesh)]


async def socket(name, location, rotation=None):
    if name not in existing:
        await call_tool('EditorToolset.SkeletalMeshToolset.AddSocket', mesh=mesh, socketName=name, boneName='hand_r')
        existing.append(name)
    if rotation is None:
        await call_tool('EditorToolset.SkeletalMeshToolset.SetSocketTransform', mesh=mesh, socketName=name, translation=location)
    else:
        await call_tool('EditorToolset.SkeletalMeshToolset.SetSocketTransform', mesh=mesh, socketName=name, translation=location, rotation=rotation)


for grip, pack_mesh_path, scale, prefix in SWORDS:
    pack_mesh = eal.load_asset(pack_mesh_path)
    source = [pack_mesh.get_socket_by_index(i) for i in range(pack_mesh.num_sockets())]
    source = [s for s in source if str(s.get_editor_property('socket_name')) == 'Weapon'][0]
    location = source.get_editor_property('relative_location')
    rotation = source.get_editor_property('relative_rotation')
    await socket(grip, location, rotation)
    in_hand = unreal.Transform(location=location, rotation=rotation)
    for point, z in BLADE_POINTS:
        await socket(prefix + point, unreal.MathLibrary.transform_location(in_hand, unreal.Vector(0.0, 0.0, z * scale)))
    log.append('%s: grip at (%.1f %.1f %.1f), blade %.0f cm' % (grip, location.x, location.y, location.z, (BLADE_POINTS[0][1] - BLADE_POINTS[2][1]) * scale))
eal.save_asset(MANNY, only_if_is_dirty=False)

# ----- 2. Locomotion blend space
# A plain copy of the template's 8-way blend space: idle, walk at 300 cm/s, jog at 600 cm/s.
# Those are the speeds the clips' own root motion travels at (root travel over clip length), so
# the feet match the ground as shipped. An earlier version of this script re-placed the samples
# from a planted-foot estimate that was wrong by up to 30% and made the strafe slide.
SOURCE_BS = '/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run'
BS = '/Game/Duel/Characters/BS_Duel_Locomotion'
if not eal.does_asset_exist(BS):
    eal.duplicate_asset(SOURCE_BS, BS)
    eal.save_asset(BS, only_if_is_dirty=False)
    log.append('blend space copied from the template')

# ----- 3. Evade root motion
EVADE_CM = 300.0
# Mesh space: +Y is the character's front, +X its left.
EVADES = {'Evade_Fwd': (0.0, 1.0), 'Evade_Bwd': (0.0, -1.0), 'Evade_Left': (1.0, 0.0), 'Evade_Right': (-1.0, 0.0)}
for name, (x, y) in EVADES.items():
    clip = eal.load_asset('/Game/Duel/Animations/Player/' + name)
    if not clip:
        log.append(name + ': missing, run RetargetClips.py')
        continue
    frames = clip.get_editor_property('number_of_sampled_keys')
    length = clip.get_play_length()
    positions, rotations, scales = [], [], []
    for key in range(frames):
        # Cubic ease-out over the first 85% of the clip: most of the distance in the first third.
        alpha = min(1.0, (key / max(1, frames - 1)) / 0.85)
        travelled = EVADE_CM * (1.0 - (1.0 - alpha) ** 3)
        positions.append(unreal.Vector(x * travelled, y * travelled, 0.0))
        rotations.append(unreal.Quat(0.0, 0.0, 0.0, 1.0))
        scales.append(unreal.Vector(1.0, 1.0, 1.0))
    controller = clip.get_editor_property('controller') if hasattr(clip, 'controller') is False else clip.controller
    controller.open_bracket(unreal.Text('Evade root motion'))
    controller.set_bone_track_keys('root', positions, rotations, scales)
    controller.close_bracket()
    clip.set_editor_property('enable_root_motion', True)
    clip.set_editor_property('force_root_lock', False)
    eal.save_asset(clip.get_path_name(), only_if_is_dirty=False)
    options = unreal.AnimPoseEvaluationOptions()
    end = ape.get_bone_pose(ape.get_anim_pose_at_time(clip, length, options), 'root', unreal.AnimPoseSpaces.WORLD).translation
    third = ape.get_bone_pose(ape.get_anim_pose_at_time(clip, length / 3.0, options), 'root', unreal.AnimPoseSpaces.WORLD).translation
    log.append('%s: %d keys, root ends at (%.0f %.0f), %.0f%% of the way after a third of the clip' % (name, frames, end.x, end.y, 100.0 * third.length() / EVADE_CM))

result = '\n'.join(log)
