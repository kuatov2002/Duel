"""Builds L_Duel: the greybox arena with the sword boss standing where the cube stood.

Run inside the editor (or the pythonscript commandlet). Safe to re-run: it copies L_Greybox
once and swaps the cube for the boss only if a cube is still there. L_Greybox itself stays for the tests and bot runs written against the cube.
"""
import unreal

eal = unreal.EditorAssetLibrary
SOURCE = '/Game/Duel/Maps/L_Greybox'
MAP = '/Game/Duel/Maps/L_Duel'

if not eal.does_asset_exist(MAP):
    eal.duplicate_asset(SOURCE, MAP)
unreal.EditorLoadingAndSavingUtils.load_map(MAP)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
log = []
for actor in actors.get_all_level_actors():
    if isinstance(actor, unreal.GreyboxBoss):
        floor = actor.get_actor_location()
        rotation = actor.get_actor_rotation()
        actors.destroy_actor(actor)
        # The cube stood on the floor; a character's origin is the middle of its capsule
        # (half height 96 cm, and the boss is 1.2 times the size).
        boss = actors.spawn_actor_from_class(unreal.DuelBossCharacter, floor + unreal.Vector(0.0, 0.0, 96.0 * 1.2 + 2.0), rotation)
        log.append('boss at %s' % boss.get_actor_location())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
result = '\n'.join(log)
