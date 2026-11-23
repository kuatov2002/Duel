"""Removes one dead node from the Paragon Greystone sample character Blueprint. Run once after installing the pack.

Run through the editor's MCP Python tool (it uses `await call_tool`).

Why: GreystonePlayerCharacter calls "Reset Orientation and Position", a VR function that no
longer exists in this engine version. The Blueprint fails to compile every time it loads, and
it loads whenever Greystone's AnimBlueprint does, so every run logged two errors. The game
does not use this sample character at all; only its AnimBlueprint references it.
"""
BLUEPRINT = '/Game/ParagonGreystone/Characters/Heroes/Greystone/GreystonePlayerCharacter'
DEAD_NODE_TITLE = 'Reset Orientation and Position'

def resolve(reference):
    """Tools return object references as {'refPath': ...}; turn them back into objects."""
    return unreal.load_object(None, reference['refPath']) if isinstance(reference, dict) else reference


blueprint = unreal.EditorAssetLibrary.load_asset(BLUEPRINT)
removed = 0
for graph in await call_tool('BlueprintToolsets.BlueprintToolset.ListGraphs', blueprint=blueprint):
    for node in await call_tool('BlueprintToolsets.BlueprintToolset.FindNodes', graph=resolve(graph), title=DEAD_NODE_TITLE):
        await call_tool('BlueprintToolsets.BlueprintToolset.DeleteNode', node=resolve(node))
        removed += 1
await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint=blueprint)
unreal.EditorAssetLibrary.save_asset(BLUEPRINT, only_if_is_dirty=False)
result = 'removed %d node(s)' % removed
