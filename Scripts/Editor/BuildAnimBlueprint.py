"""Builds ABP_Fighter, the Anim Blueprint of both fighters (they share the Manny skeleton). Run through the editor's
MCP Python tool (it uses `await call_tool`). Rebuilds the graph from scratch on every run.

The graph:   Blend Stack  ->  Slot 'DefaultSlot'  ->  Output Pose

 - The Blend Stack node plays the base layer: the clip of the fighter's own pack that UDuelAnimInstance picks
   (start -> loop -> stop, guard start -> loop -> end, jump start -> loop -> land) and cross-fades from what
   played before. Its inputs are written by UDuelAnimInstance from C++ (FindBlendStack), not wired as pins.
 - DefaultSlot plays every action and reaction montage over the whole body.
 - Root motion is taken from everything (UDuelAnimInstance's constructor): the clips move the capsule.
No state machine, no procedural nodes (DECISIONS, D46).
"""
T = 'BlueprintToolsets.BlueprintToolset.'
PATH = '/Game/Duel/Characters/ABP_Fighter'
SKELETON = '/Game/Characters/Mannequins/Meshes/SK_Mannequin'
eal = unreal.EditorAssetLibrary


def resolve(reference):
    return unreal.load_object(None, reference['refPath']) if isinstance(reference, dict) else reference


def pin(node, index, is_output):
    return {'node': node, 'indexId': index, 'direction': 'EGPD_Output' if is_output else 'EGPD_Input'}


if not eal.does_asset_exist(PATH):
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property('target_skeleton', eal.load_asset(SKELETON))
    factory.set_editor_property('parent_class', unreal.DuelAnimInstance)
    unreal.AssetToolsHelpers.get_asset_tools().create_asset('ABP_Fighter', '/Game/Duel/Characters', unreal.AnimBlueprint, factory)

blueprint = eal.load_asset(PATH)
graph = resolve([g for g in await call_tool(T + 'ListGraphs', blueprint=blueprint) if g['refPath'].endswith(':AnimGraph')][0])
nodes = [resolve(n) for n in await call_tool(T + 'FindNodes', graph=graph)]
root = [n for n in nodes if n.get_class().get_name() == 'AnimGraphNode_Root'][0]
for node in nodes:
    if node != root:
        await call_tool(T + 'DeleteNode', node=node)
stack = resolve(await call_tool(T + 'CreateNode', graph=graph, typeId='Animation|BlendStack|BlendStack', pos={'x': -500, 'y': 0}))
slot = resolve(await call_tool(T + 'CreateNode', graph=graph, typeId="Animation|Montage|Slot'DefaultSlot'", pos={'x': -150, 'y': 0}))
await call_tool(T + 'ConnectPins', outputPin=pin(stack, 0, True), inputPin=pin(slot, 0, False))
await call_tool(T + 'ConnectPins', outputPin=pin(slot, 0, True), inputPin=pin(root, 0, False))
await call_tool(T + 'CompileBlueprint', blueprint=blueprint)
eal.save_asset(PATH, only_if_is_dirty=False)
result = 'ABP_Fighter built'
