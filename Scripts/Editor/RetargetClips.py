"""Copies clips from the packs onto the project's Manny through IK Retargeters.

Every fighter in the game is the UE5 Manny (DECISIONS, D27). Clips come from three places:
  - GDH Anim Sample: sword combos. Its skeleton is bone-for-bone the project's Manny
    (Scripts/Editor/CompareSkeletons.py), so the retarget is a plain copy;
  - Paragon Twinblast: the four evades; Paragon Greystone: stagger and the heal stand-in. These
    are different proportions and do need the retarget.

Run inside the editor after the packs are installed:
    exec(open(r'<repo>/Scripts/Editor/RetargetClips.py', encoding='utf-8').read())
Results land in /Game/Duel/Animations, which is not committed: it is derived from pack content
(DECISIONS, D13) and this script rebuilds it. The log is left in `result`.
"""
import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
tools = unreal.AssetToolsHelpers.get_asset_tools()
registry = unreal.AssetRegistryHelpers.get_asset_registry()

OUT = '/Game/Duel/Animations'
MANNY = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
GDH = '/Game/GDHAnimSample/'
ONE_HAND = 'A_AwesomeSwordAnimationsV4_AttackCombo8_'
TWO_HAND = 'A_TwoHandedSwordAnimationV1_AttackCombo10_'
# (name, source mesh, source clip folder, clips, output folder, clips carry root motion)
JOBS = [
    ('GdhOneHand', GDH + 'Demo/Character/Characters_OneHandedSword/Mannequins/Meshes/SKM_Manny_Sword', GDH + 'OneHaned/Animation/RM/',
     [ONE_HAND + s + '_RM' for s in ('Stage1', 'Stage2', 'Stage3', 'Stage1_Back', 'Stage2_Back', 'Stage3_Back')], OUT + '/Player', True),
    ('GdhTwoHand', GDH + 'Demo/Character/Character_TwoHandedSword/Mannequins/Meshes/SKM_Manny', GDH + 'TwoHandSword/Animation/RM/',
     [TWO_HAND + s + '_RM' for s in ('Stage1', 'Stage1_Back', 'Stage1_Complete', 'Stage2', 'Stage2_Complete')], OUT + '/Boss', True),
    ('Twinblast', '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Meshes/TwinBlast', '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Animations/',
     ['Evade_Fwd', 'Evade_Bwd', 'Evade_Left', 'Evade_Right'], OUT + '/Player', False),
    ('Greystone', '/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone', '/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/',
     ['Stun_Start', 'Recall'], OUT + '/Shared', False),
]
log = []


def fresh(path, asset_class, factory):
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    folder, name = path.rsplit('/', 1)
    return tools.create_asset(name, folder, asset_class, factory)


def make_rig(name, mesh):
    rig = fresh('%s/Rigs/%s' % (OUT, name), unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    controller = unreal.IKRigController.get_controller(rig)
    controller.set_skeletal_mesh(mesh)
    # Recognises a mannequin-like biped and names its chains (spine, arms, legs...).
    controller.apply_auto_generated_retarget_definition()
    controller.apply_auto_fbik()
    eal.save_asset(rig.get_path_name())
    return rig


def root_travel(clip):
    options = unreal.AnimPoseEvaluationOptions()
    first = ape.get_bone_pose(ape.get_anim_pose_at_time(clip, 0.0, options), 'root', unreal.AnimPoseSpaces.WORLD).translation
    last = ape.get_bone_pose(ape.get_anim_pose_at_time(clip, clip.get_play_length(), options), 'root', unreal.AnimPoseSpaces.WORLD).translation
    return (last - first).length()


target_mesh = eal.load_asset(MANNY)
target_rig = make_rig('IK_Manny', target_mesh)
for name, source_mesh_path, folder, clips, out_folder, has_root_motion in JOBS:
    source_mesh = eal.load_asset(source_mesh_path)
    if not source_mesh:
        log.append('%s: pack not installed, skipped' % name)
        continue
    source_rig = make_rig('IK_' + name, source_mesh)
    retargeter = fresh('%s/Rigs/RTG_%s_To_Manny' % (OUT, name), unreal.IKRetargeter, unreal.IKRetargetFactory())
    controller = unreal.IKRetargeterController.get_controller(retargeter)
    controller.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
    controller.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
    controller.add_default_ops()
    controller.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
    controller.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, target_rig)
    controller.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    eal.save_asset(retargeter.get_path_name())

    sources = []
    for clip in clips:
        short = clip.replace(ONE_HAND, 'Attack_').replace(TWO_HAND, 'Boss_').replace('_RM', '')
        if eal.does_asset_exist('%s/%s' % (out_folder, short)):
            eal.delete_asset('%s/%s' % (out_folder, short))
        sources.append((clip, short))
    assets = [registry.get_asset_by_object_path(folder + clip + '.' + clip) for clip, _ in sources]
    made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(assets, source_mesh, target_mesh, retargeter, '', '', '', '_Tmp')
    by_name = {str(data.asset_name)[:-len('_Tmp')]: data for data in made}
    for clip, short in sources:
        data = by_name.get(clip)
        if not data:
            log.append('%s: %s was not retargeted' % (name, clip))
            continue
        path = '%s/%s' % (out_folder, short)
        eal.rename_asset(str(data.package_name), path)
        copy = eal.load_asset(path)
        if has_root_motion:
            # The root bone carries the travel; the capsule takes it at run time.
            copy.set_editor_property('enable_root_motion', True)
            copy.set_editor_property('force_root_lock', False)
        source = eal.load_asset(folder + clip)
        log.append('%s: %s -> %s, %.3f s, root travel %.1f cm (source %.1f)' % (name, clip, short, copy.get_play_length(), root_travel(copy), root_travel(source)))
eal.save_directory(OUT)
result = '\n'.join(log)
