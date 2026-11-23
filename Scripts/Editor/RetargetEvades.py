"""Retargets the four directional evades of Paragon Twinblast onto Greystone.

Greystone has no dodge of his own. Twinblast (free on Fab, same licence) has Evade_Fwd/Bwd/Left/Right.
Both are Paragon skeletons with the same bone names but different proportions, so the clips go
through an IK Retargeter instead of being played as they are.

Run inside the editor after installing "Paragon: Twinblast" from Fab:
    exec(open(r'<repo>/Scripts/Editor/RetargetEvades.py', encoding='utf-8').read())
Then run BuildPlayerActions.py with REBUILD = {'StepFwd', 'StepBwd', 'StepLeft', 'StepRight'}.

The results land in /Game/Duel/Retargeted, which is not committed: they are derived from pack
content (DECISIONS, D13) and this script rebuilds them.
"""
import unreal

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

SOURCE_MESH = '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Meshes/TwinBlast'
TARGET_MESH = '/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone'
SOURCE_ANIMS = '/Game/ParagonTwinblast/Characters/Heroes/TwinBlast/Animations/'
OUT = '/Game/Duel/Retargeted'
CLIPS = ['Evade_Fwd', 'Evade_Bwd', 'Evade_Left', 'Evade_Right']
log = []


def fresh(path, asset_class, factory):
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    folder, name = path.rsplit('/', 1)
    return tools.create_asset(name, folder, asset_class, factory)


def make_rig(name, mesh):
    rig = fresh('%s/%s' % (OUT, name), unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    controller = unreal.IKRigController.get_controller(rig)
    controller.set_skeletal_mesh(mesh)
    # Recognises the Paragon skeleton as a UE4-mannequin biped and names its chains (spine, arms, legs...).
    controller.apply_auto_generated_retarget_definition()
    controller.apply_auto_fbik()
    log.append('%s: root %s, chains %s' % (name, controller.get_retarget_root(), [str(c.chain_name) for c in controller.get_retarget_chains()]))
    eal.save_asset(rig.get_path_name())
    return rig


source_mesh = eal.load_asset(SOURCE_MESH)
target_mesh = eal.load_asset(TARGET_MESH)
source_rig = make_rig('IK_Twinblast', source_mesh)
target_rig = make_rig('IK_Greystone', target_mesh)

retargeter = fresh(OUT + '/RTG_Twinblast_To_Greystone', unreal.IKRetargeter, unreal.IKRetargetFactory())
controller = unreal.IKRetargeterController.get_controller(retargeter)
controller.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
controller.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
controller.add_default_ops()
controller.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
controller.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, target_rig)
controller.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
# Both reference poses are A-poses of slightly different shape; line the target's limbs up with the source's.
controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
eal.save_asset(retargeter.get_path_name())

for clip in CLIPS:
    stale = '%s/%s' % (OUT, clip)
    if eal.does_asset_exist(stale):
        eal.delete_asset(stale)
assets = [unreal.AssetRegistryHelpers.get_asset_registry().get_asset_by_object_path(SOURCE_ANIMS + clip + '.' + clip) for clip in CLIPS]
made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(assets, source_mesh, target_mesh, retargeter, '', '', '', '_Tmp')
for data in made:
    name = str(data.asset_name)
    eal.rename_asset(str(data.package_name), '%s/%s' % (OUT, name[:-len('_Tmp')]))
    log.append('retargeted %s' % name)
eal.save_directory(OUT)
result = '\n'.join(log)
