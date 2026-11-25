"""Prepares the project's Manny for the two packs (DECISIONS, D45-D46). Run through the MCP Python tool after
RetargetPacks.py (it awaits `call_tool` for the sockets). Safe to re-run.

1. Sockets on SKM_Manny_Simple: where each pack's weapon sits, and three points along each blade for the
   weapon trace. Measured, not guessed:
   - the sword pack hangs its sword off weapon_r, which never moves relative to hand_r; that offset is
     carried over to Manny's hand through the retargeted clips (spread over sampled frames: 0 cm, 0 deg);
   - the great sword pack animates its weapon on ik_hand_gun (the hands slide along the long grip), which
     the retarget pins across (RetargetPacks.py); the weapon sits on that bone with no offset, as it is
     skinned in the pack's own mesh.
2. Direction blend spaces (1D, wrapping at +-180) of the packs' 8-way root-motion loops: strafe walk and
   walk in guard for the player, strafe walk for the boss. One clip per direction, so each plays at the
   speed it was authored for.
"""
import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
tools = unreal.AssetToolsHelpers.get_asset_tools()
OPT = unreal.AnimPoseEvaluationOptions()
WORLD = unreal.AnimPoseSpaces.WORLD
MANNY = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
SKELETON = '/Game/Characters/Mannequins/Meshes/SK_Mannequin'
P = '/Game/Duel/Anims/Player/'
B = '/Game/Duel/Anims/Boss/'
log = []

# (grip socket, source clip, retargeted clip or None = no offset on GRIP_BONE, weapon mesh, axis, blade points (cm), trace prefix, bone)
WEAPONS = [
    ('SwordGrip', '/Game/Sword_Animations/Animations/Sequence/01_Idle/Idle_Combat_Seq', P + 'Idle_Combat',
     '/Game/Sword_Animations/Demo/Mannequin/Character/Mesh/Sword', unreal.Vector(0, 1, 0), (20.0, 93.0, 164.0), 'Sword', 'hand_r'),
    ('GreatSwordGrip', None, None,
     '/Game/GreatSword/GreatSword/Weapon/GreatSword_01', unreal.Vector(1, 0, 0), (33.0, 100.0, 166.0), 'GreatSword', 'ik_hand_gun'),
]


def bone(clip, t, name):
    return ape.get_bone_pose(ape.get_anim_pose_at_time(clip, t, OPT), name, WORLD)


mesh = eal.load_asset(MANNY)
existing = [str(n) for n in await call_tool('EditorToolset.SkeletalMeshToolset.GetSocketNames', mesh=mesh)]


async def socket(name, transform, bone_name):
    if name in existing:
        # The bone may have changed: start the socket afresh.
        await call_tool('EditorToolset.SkeletalMeshToolset.RemoveSocket', mesh=mesh, socketName=name)
        existing.remove(name)
    await call_tool('EditorToolset.SkeletalMeshToolset.AddSocket', mesh=mesh, socketName=name, boneName=bone_name)
    existing.append(name)
    await call_tool('EditorToolset.SkeletalMeshToolset.SetSocketTransform', mesh=mesh, socketName=name,
                    translation=transform.translation, rotation=transform.rotation.rotator())


for grip, source_path, target_path, weapon_mesh, axis, points, prefix, bone_name in WEAPONS:
    if source_path:
        source, target = eal.load_asset(source_path), eal.load_asset(target_path)
        ws, hs, ht = bone(source, 0.0, 'weapon_r'), bone(source, 0.0, 'hand_r'), bone(target, 0.0, 'hand_r')
        # The weapon where the pack holds it, moved onto Manny's hand: same world rotation, same offset from the hand.
        placed = unreal.Transform(location=ws.translation - hs.translation + ht.translation, rotation=ws.rotation.rotator())
        in_hand = placed.make_relative(ht)
    else:
        in_hand = unreal.Transform()
    await socket(grip, in_hand, bone_name)
    for label, d in zip(('Base', 'Mid', 'Tip'), points):
        await socket(prefix + label, unreal.Transform(location=unreal.MathLibrary.transform_location(in_hand, axis * d)), bone_name)
    log.append('%s: grip (%.1f %.1f %.1f), blade %.0f-%.0f cm along %s' % (grip, in_hand.translation.x, in_hand.translation.y, in_hand.translation.z, points[0], points[2], axis))
eal.save_asset(MANNY, only_if_is_dirty=False)

# ----- 2. Direction blend spaces
DIRS = [(-180.0, 'B_180'), (-135.0, 'B_L_45'), (-90.0, 'F_L_90'), (-45.0, 'F_L_45'), (0.0, 'F_0'), (45.0, 'F_R_45'), (90.0, 'F_R_90'), (135.0, 'B_R_45'), (180.0, 'B_180')]
BOSS_DIRS = [(-180.0, 'B'), (-135.0, 'BL'), (-90.0, 'L'), (-45.0, 'FL'), (0.0, 'F'), (45.0, 'FR'), (90.0, 'R'), (135.0, 'BR'), (180.0, 'B')]
SPACES = [
    ('/Game/Duel/Characters/BS_Player_Walk', [(x, P + 'Walk_Combat_Loop_%s_RM' % d) for x, d in DIRS]),
    ('/Game/Duel/Characters/BS_Player_GuardWalk', [(x, P + 'Walk_Block_Loop_%s_RM' % d) for x, d in DIRS]),
    ('/Game/Duel/Characters/BS_Player_Run', [(x, P + 'Run_Combat_Loop_%s_RM' % d) for x, d in DIRS]),
    ('/Game/Duel/Characters/BS_Boss_Walk', [(x, B + 'Strafe_Walk_%s' % d) for x, d in BOSS_DIRS]),
]
for path, samples in SPACES:
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    factory = unreal.BlendSpaceFactory1D()
    factory.set_editor_property('target_skeleton', eal.load_asset(SKELETON))
    folder, name = path.rsplit('/', 1)
    space = tools.create_asset(name, folder, unreal.BlendSpace1D, factory)
    params = space.get_editor_property('blend_parameters')
    axis = params[0]
    axis.set_editor_property('display_name', 'Direction')
    axis.set_editor_property('min', -180.0)
    axis.set_editor_property('max', 180.0)
    axis.set_editor_property('grid_num', 8)
    axis.set_editor_property('wrap_input', True)
    params[0] = axis
    space.set_editor_property('blend_parameters', params)
    data = []
    for x, clip_path in samples:
        clip = eal.load_asset(clip_path)
        if not clip:
            log.append('%s: missing %s' % (name, clip_path))
            continue
        sample = unreal.BlendSample()
        sample.set_editor_property('animation', clip)
        sample.set_editor_property('sample_value', unreal.Vector(x, 0.0, 0.0))
        sample.set_editor_property('rate_scale', 1.0)
        data.append(sample)
    space.set_editor_property('sample_data', data)
    space.set_editor_property('loop', True)
    eal.save_asset(path, only_if_is_dirty=False)
    log.append('%s: %d samples' % (name, len(space.get_editor_property('sample_data'))))

result = '\n'.join(log)
