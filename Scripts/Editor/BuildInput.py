"""Adds the heal and lock-on input actions and their keys. Only adds what is missing.

Run inside the editor:
    exec(open(r'<repo>/Scripts/Editor/BuildInput.py', encoding='utf-8').read())
"""
import unreal

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = '/Game/Duel/Input'
# (config property, asset, keys)
ACTIONS = [
    ('heal_action', 'IA_Heal', ['R', 'Gamepad_DPad_Up']),
    ('lock_on_action', 'IA_LockOn', ['MiddleMouseButton', 'Q', 'Gamepad_RightThumbstick']),
]

config = eal.load_asset(FOLDER + '/DA_Input')
context = config.get_editor_property('mapping_context')
mapped = set()
for mapping in context.get_editor_property('default_key_mappings').get_editor_property('mappings'):
    action = mapping.get_editor_property('action')
    mapped.add((action.get_name() if action else '', str(mapping.get_editor_property('key').get_editor_property('key_name'))))

log = []
for prop, name, keys in ACTIONS:
    path = '%s/%s' % (FOLDER, name)
    action = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, FOLDER, unreal.InputAction, unreal.InputAction_Factory())
    eal.save_asset(path, False)
    config.set_editor_property(prop, action)
    for key_name in keys:
        if (name, key_name) not in mapped:
            key = unreal.Key()
            key.set_editor_property('key_name', key_name)
            context.map_key(action, key)
            log.append('%s on %s' % (name, key_name))
eal.save_asset(context.get_path_name(), False)
eal.save_asset(config.get_path_name(), False)
result = '\n'.join(log)
