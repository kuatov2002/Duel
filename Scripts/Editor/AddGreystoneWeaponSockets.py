"""Adds the three weapon-trace sockets to Greystone's sword. Run once after installing the pack.

Run through the editor's MCP Python tool (it uses `await call_tool`, which is only available there).
The Paragon content is not in the repository, so this step has to be repeatable.

Blade geometry, measured from the pack's own FX sockets: the blade runs along +Z of the
sword_bottom bone from 18 cm (above the guard) to 125 cm (the point). sword_top is a second
bone 51.5 cm up the same axis.
"""
MESH = '/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone'
SOCKETS = [
    # name, bone, distance along the bone's Z axis in cm
    ('WeaponBase', 'sword_bottom', 18.0),
    ('WeaponMid', 'sword_top', 20.0),
    ('WeaponTip', 'sword_top', 73.0),
]

mesh = unreal.EditorAssetLibrary.load_asset(MESH)
existing = [str(n) for n in await call_tool('EditorToolset.SkeletalMeshToolset.GetSocketNames', mesh=mesh)]
for name, bone, height in SOCKETS:
    if name not in existing:
        await call_tool('EditorToolset.SkeletalMeshToolset.AddSocket', mesh=mesh, socketName=name, boneName=bone)
    await call_tool('EditorToolset.SkeletalMeshToolset.SetSocketTransform', mesh=mesh, socketName=name,
                    translation=unreal.Vector(0.0, 0.0, height))
unreal.EditorAssetLibrary.save_asset(MESH, only_if_is_dirty=False)
result = [str(n) for n in await call_tool('EditorToolset.SkeletalMeshToolset.GetSocketNames', mesh=mesh) if str(n).startswith('Weapon')]
