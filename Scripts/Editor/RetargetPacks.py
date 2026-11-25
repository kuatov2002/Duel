"""Retargets the two chosen packs onto the project's UE5 Manny (DECISIONS, D45).

  - player: Sword_Animations (one-handed sword pack, UE4 mannequin);
  - boss:   GreatSword (great sword pack, UE4 mannequin).

Both packs are on the UE4 mannequin skeleton. The engine's IK Retargeter does the work: an IK Rig is
auto-generated for each mesh (the engine recognises a mannequin biped and names its chains), the
retargeter maps chains by name and keeps root motion. Only clips the game can use are copied (combat
variants; the packs also carry unarmed "Common" sets and duplicates).

Run in the editor through the MCP Python tool (it awaits between batches so the editor stays alive):
    g = {'unreal': unreal}; exec(open(r'<repo>/Scripts/Editor/RetargetPacks.py', encoding='utf-8').read(), g)
    await g['run']()            # or await g['run'](['Player']) for one pack
Results land in /Game/Duel/Anims/<Player|Boss>, not committed: they are derived from pack content.
The log is returned and written to Saved/RetargetPacks.log.
"""
import asyncio
import os
import re

import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
tools = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()
OUT = '/Game/Duel/Anims'
MANNY = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
BATCH = 12

S = '/Game/Sword_Animations/Animations/Sequence/'
G = '/Game/GreatSword/GreatSword/'
# (name, source mesh, [(folder, regex of clip names to take)], output folder)
JOBS = [
    ('Player', '/Game/Sword_Animations/Demo/Mannequin/Character/Mesh/SK_Mannequin', [
        (S + '01_Idle', r'^Idle_Combat_Seq$'),
        (S + '02_Attack', r'^(Combo_Attack_0[1-4]_.*|Parry_Counter_Attack|Execution_0\d|Execution_Target_0\d|Power_Attack_.*|Run_Attack_0\d)_Seq$'),
        (S + '03_Walk/02_Walk_Combat', r'^Walk_Comb(at|o)_(Start|Loop|Stop)_[A-Z0-9_]+(?<!_RM)_Seq$'),
        (S + '03_Walk/03_Walk_Block', r'^Walk_Block_(Start|Loop|Stop)_[A-Z0-9_]+(?<!_RM)_Seq$'),
        (S + '04_Run/02_Run_Combat', r'^Run_Combat_(Start|Loop|Stop)_[A-Z0-9_]+(?<!_RM)_Seq$'),
        (S + '05_Jump/02_Jump_Combat', r'^Jump_Combat_.*_Seq$'),
        (S + '06_Dodge/02_Dodge_Combat', r'^Dodge_Combat_.*_Seq$'),
        (S + '07_Roll/02_Roll_Combat', r'^Roll_Combat_.*_Seq$'),
        (S + '08_Hit', r'^(Hit_Combat_.*|Hit_Large_Combat_.*|Get_Up_Combat|Knock_Down_Combat_.*|Block_.*)_Seq$'),
        (S + '09_Turn', r'^Turn_(Combat|Block)_.*_Seq$'),
    ], OUT + '/Player'),
    ('Boss', '/Game/GreatSword/Mannequin/Character/Mesh/SK_Mannequin', [
        (G + 'Battle/Inplace', r'^GreatSword_(Idle|Jump_.*)$'),
        (G + 'Battle/Root', r'^GreatSword_(Attack\d\d(_1)?|Combo_Attack.*|SPAttack.*|SP_Combo.*|FocusEnergy_.*|Whirlwind_.*|Dodge_.*|Attack_Executed\d|Attack_Execution\d)$'),
        (G + 'Hit/Root', r'^GreatSword_.*$'),
    ], OUT + '/Boss'),
    # Locomotion with root motion: the clips move the capsule (D46), so these are the versions the game plays.
    ('PlayerMove', '/Game/Sword_Animations/Demo/Mannequin/Character/Mesh/SK_Mannequin', [
        (S + '03_Walk/05_Walk_Combat_RM', r'^Walk_Comb(at|o)_(Start|Loop|Stop)_.*_RM_Seq$'),
        (S + '03_Walk/06_Walk_Block_RM', r'^Walk_Block_(Start|Loop|Stop)_.*_RM_Seq$'),
        (S + '04_Run/04_Run_Combat_RM', r'^Run_Combat_(Start|Loop|Stop)_.*_RM_Seq$'),
    ], OUT + '/Player'),
    ('BossMove', '/Game/GreatSword/Mannequin/Character/Mesh/SK_Mannequin', [
        (G + 'Battle/Root/Move', r'^GreatSword_(Strafe_.*|Turn_.*)$'),
    ], OUT + '/Boss'),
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
    controller.apply_auto_generated_retarget_definition()
    controller.apply_auto_fbik()
    eal.save_asset(rig.get_path_name())
    return rig


def root_travel(clip):
    options = unreal.AnimPoseEvaluationOptions()
    a = ape.get_bone_pose(ape.get_anim_pose_at_time(clip, 0.0, options), 'root', unreal.AnimPoseSpaces.WORLD).translation
    b = ape.get_bone_pose(ape.get_anim_pose_at_time(clip, clip.get_play_length(), options), 'root', unreal.AnimPoseSpaces.WORLD).translation
    return (b - a).length()


def pick(folder, pattern):
    rx = re.compile(pattern)
    out = []
    for data in reg.get_assets_by_path(folder, True):
        if str(data.asset_class_path.asset_name) == 'AnimSequence' and rx.match(str(data.asset_name)):
            # Combo_Sample holds the boss's combo pieces; Root/ (not Inplace/) the rest.
            out.append(data)
    return out


async def run(only=None, since=0.0):
    """since: a unix time; clips whose retargeted file is newer are kept (resume an interrupted run)."""
    target_mesh = eal.load_asset(MANNY)
    target_rig = make_rig('IK_Manny', target_mesh)
    for name, source_path, sources, out_folder in JOBS:
        if only and name not in only:
            continue
        source_mesh = eal.load_asset(source_path)
        source_rig = make_rig('IK_' + name + 'Pack', source_mesh)
        retargeter = fresh('%s/Rigs/RTG_%s_To_Manny' % (OUT, name), unreal.IKRetargeter, unreal.IKRetargetFactory())
        rc = unreal.IKRetargeterController.get_controller(retargeter)
        rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
        rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
        rc.add_default_ops()
        rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
        rc.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, target_rig)
        rc.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
        rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
        if name.startswith('Boss'):
            # The great sword is not held rigidly: the pack animates it on ik_hand_gun and the hands slide
            # along the long grip. That bone is in no chain, so it is pinned across: rotation as in the pack,
            # position scaled from the root like the rest of the body.
            index = rc.add_retarget_op('/Script/IKRig.IKRetargetPinBoneOp')
            pin = rc.get_op_controller(index)
            pin.set_bone_pair('ik_hand_gun', 'ik_hand_gun')
            settings = pin.get_settings()
            settings.set_editor_property('skeleton_to_copy_from', unreal.RetargetSourceOrTarget.SOURCE)
            settings.set_editor_property('copy_translation', True)
            settings.set_editor_property('copy_rotation', True)
            settings.set_editor_property('translation_mode', unreal.PinBoneTranslationMode.COPY_LOCAL_POSITION_RELATIVE_SCALED)
            settings.set_editor_property('rotation_mode', unreal.PinBoneRotationMode.COPY_GLOBAL_ROTATION)
            pin.set_settings(settings)
        eal.save_asset(retargeter.get_path_name())

        assets = []
        for folder, pattern in sources:
            assets += pick(folder, pattern)
        # The same name can sit in two folders (Root and Combo_Sample): keep one.
        seen = {}
        for data in assets:
            seen.setdefault(str(data.asset_name), data)
        assets = list(seen.values())
        if since:
            content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
            def done(data):
                short = str(data.asset_name).replace('_Seq', '').replace('GreatSword_', '')
                f = os.path.join(content, out_folder[len('/Game/'):], short + '.uasset')
                return os.path.exists(f) and os.path.getmtime(f) > since
            assets = [a for a in assets if not done(a)]
        log.append('%s: %d clips' % (name, len(assets)))
        for i in range(0, len(assets), BATCH):
            chunk = assets[i:i + BATCH]
            for data in chunk:
                short = str(data.asset_name).replace('_Seq', '').replace('GreatSword_', '')
                if eal.does_asset_exist('%s/%s' % (out_folder, short)):
                    eal.delete_asset('%s/%s' % (out_folder, short))
            made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(chunk, source_mesh, target_mesh, retargeter, '', '', '', '_Tmp')
            by_name = {str(d.asset_name)[:-len('_Tmp')]: d for d in made}
            for data in chunk:
                src_name = str(data.asset_name)
                short = src_name.replace('_Seq', '').replace('GreatSword_', '')
                d = by_name.get(src_name)
                if not d:
                    log.append('  %s: not retargeted' % src_name)
                    continue
                path = '%s/%s' % (out_folder, short)
                eal.rename_asset(str(d.package_name), path)
                copy = eal.load_asset(path)
                source = eal.load_asset(str(data.package_name))
                travel_src, travel_dst = root_travel(source), root_travel(copy)
                if travel_src > 5.0:
                    # The root bone carries the travel; the capsule takes it from montages.
                    copy.set_editor_property('enable_root_motion', True)
                    copy.set_editor_property('force_root_lock', False)
                log.append('  %s -> %s  %.3fs  root %.1f cm (source %.1f)' % (src_name, short, copy.get_play_length(), travel_dst, travel_src))
            eal.save_directory(out_folder)
            await asyncio.sleep(0.05)
    log.append('DONE')
    path = os.path.join(unreal.Paths.project_saved_dir(), 'RetargetPacks.log')
    with open(path, 'w', encoding='utf-8') as fh:
        fh.write('\n'.join(log))
    return '\n'.join(log[:3]) + '\n... %d lines in %s' % (len(log), path)
