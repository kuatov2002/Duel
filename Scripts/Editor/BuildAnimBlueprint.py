"""Builds ABP_Duelist, the fighter Anim Blueprint. Run through the editor's MCP Python tool
(it uses `await call_tool`). Safe to re-run: it does nothing if the graph is already built.

The graph, from left to right:

    Direction, Speed -> strafing blend space --+
                                               +-> by bIsInAir ------------------> base  --+
    looping fall pose -------------------------+                                           |
                                                                                           +-> layered blend -> full-body slot -> output
    (the same locomotion again) -> by bIsInAir -> upper-body slot ---------------> upper --+      from spine_01

 - All three inputs (Direction, Speed, bIsInAir) come from the native parent UDuelAnimInstance;
   the Blueprint has no event graph logic.
 - DefaultSlot is the full-body slot every action montage plays in. It is last, so an action
   overrides everything. A montage in a slot this graph did not have was exactly the bug that
   made attacks invisible.
 - UpperBody plays a montage on the torso and arms only, leaving the legs to locomotion.
 - Locomotion is built twice instead of being cached and read twice: the tool this script
   drives cannot create "use cached pose" nodes. The two copies read the same variables, so
   they produce the same pose; the cost is one extra blend space evaluation.
 - There is no state machine: jump take-off and landing are montages played from code
   (ADuelPlayerCharacter::OnJumped / Landed), the time in the air is the looping fall pose here.
"""
T = 'BlueprintToolsets.BlueprintToolset.'
PATH = '/Game/Duel/Characters/ABP_Duelist'
SKELETON = '/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone_Skeleton'
eal = unreal.EditorAssetLibrary


def resolve(reference):
    return unreal.load_object(None, reference['refPath']) if isinstance(reference, dict) else reference


def pin(node, index, is_output):
    return {'node': node, 'indexId': index, 'direction': 'EGPD_Output' if is_output else 'EGPD_Input'}


async def create(graph, type_id, x, y):
    return resolve(await call_tool(T + 'CreateNode', graph=graph, typeId=type_id, pos={'x': x, 'y': y}))


async def connect(source, source_index, target, target_index):
    await call_tool(T + 'ConnectPins', outputPin=pin(source, source_index, True), inputPin=pin(target, target_index, False))


if not eal.does_asset_exist(PATH):
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property('target_skeleton', eal.load_asset(SKELETON))
    factory.set_editor_property('parent_class', unreal.DuelAnimInstance)
    unreal.AssetToolsHelpers.get_asset_tools().create_asset('ABP_Duelist', '/Game/Duel/Characters', unreal.AnimBlueprint, factory)

blueprint = eal.load_asset(PATH)
graphs = {g['refPath'].split(':')[-1]: resolve(g) for g in await call_tool(T + 'ListGraphs', blueprint=blueprint)}
graph = graphs['AnimGraph']
existing = [resolve(n) for n in await call_tool(T + 'FindNodes', graph=graph)]
root = [n for n in existing if n.get_class().get_name() == 'AnimGraphNode_Root'][0]

if len(existing) > 1:
    result = 'ABP_Duelist already has a graph; nothing done'
else:
    direction = await create(graph, 'Variables|Locomotion|GetDirection', -1500, 100)
    speed = await create(graph, 'Variables|Locomotion|GetSpeed', -1500, 180)
    in_air = await create(graph, 'Variables|Locomotion|GetIsinAir', -1500, 260)

    async def locomotion_pose(y):
        """Ground strafing blended with the fall pose by bIsInAir. Returns the blend node."""
        ground = await create(graph, "Animation|BlendSpaces|BlendspacePlayer'Greystone_Locomotion_BS'", -1150, y)
        falling = await create(graph, "Animation|Sequences|Play'Jump_Fall'", -1150, y + 220)
        blend = await create(graph, 'Animation|Blends|BlendPosesbybool', -800, y + 80)
        await connect(direction, 0, ground, 0)   # X = Direction
        await connect(speed, 0, ground, 1)       # Y = Speed
        await connect(falling, 0, blend, 0)      # true pose: in the air
        await connect(ground, 0, blend, 1)       # false pose: on the ground
        await connect(in_air, 0, blend, 4)
        for blend_time_pin in (2, 3):
            await call_tool(T + 'SetPinValue', pin=pin(blend, blend_time_pin, False), value='0.15')
        return blend

    base = await locomotion_pose(-150)
    for_upper = await locomotion_pose(400)
    upper_body = await create(graph, "Animation|Montage|Slot'DefaultSlot'", -500, 480)
    layered = await create(graph, 'Animation|Blends|Layeredblendperbone', -200, 100)
    full_body = await create(graph, "Animation|Montage|Slot'DefaultSlot'", 150, 100)

    await connect(base, 0, layered, 0)
    await connect(for_upper, 0, upper_body, 0)
    await connect(upper_body, 0, layered, 1)
    await connect(layered, 0, full_body, 0)
    await connect(full_body, 0, root, 0)

    # Node settings that are not pins.
    slot_node = upper_body.get_editor_property('node')
    slot_node.set_editor_property('slot_name', 'UpperBody')
    upper_body.set_editor_property('node', slot_node)

    blend_node = layered.get_editor_property('node')
    layers = blend_node.get_editor_property('layer_setup')
    branch = unreal.BranchFilter()
    branch.set_editor_property('bone_name', 'spine_01')
    branch.set_editor_property('blend_depth', 0)
    layer = layers[0]
    layer.set_editor_property('branch_filters', [branch])
    layers[0] = layer
    blend_node.set_editor_property('layer_setup', layers)
    blend_node.set_editor_property('mesh_space_rotation_blend', True)
    layered.set_editor_property('node', blend_node)

    await call_tool(T + 'CompileBlueprint', blueprint=blueprint)
    eal.save_asset(PATH, only_if_is_dirty=False)
    result = 'ABP_Duelist built'

# The player uses it; the pack's own Anim Blueprint is no longer referenced by anything of ours.
player = eal.load_asset('/Game/Duel/Data/DA_Player')
player.set_editor_property('anim_class', unreal.load_object(None, PATH + '.ABP_Duelist_C'))
eal.save_asset('/Game/Duel/Data/DA_Player')
