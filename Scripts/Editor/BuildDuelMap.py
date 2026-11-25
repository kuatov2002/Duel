"""Builds the arena of L_Duel: a round floor with a ring of walls (CombatDesign 12: a round arena),
so the fight cannot drift off the edge. Root motion pushes fighters around (the player's lunges, the
boss thrown back), and before the walls a fight walked off a 40 m floor in half a minute.

Run in the editor or the pythonscript commandlet. Safe to re-run: the walls are rebuilt each time.
"""
import math

import unreal

eal = unreal.EditorAssetLibrary
MAP = '/Game/Duel/Maps/L_Duel'
RADIUS = 1800.0
SEGMENTS = 36
HEIGHT = 350.0
THICK = 60.0

unreal.EditorLoadingAndSavingUtils.load_map(MAP)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
log = []
for actor in actors.get_all_level_actors():
    if actor.get_actor_label().startswith('ArenaWall'):
        actors.destroy_actor(actor)
    elif actor.get_actor_label() == 'Floor':
        # A floor wider than the ring, whatever it was before.
        actor.set_actor_scale3d(unreal.Vector(RADIUS * 2.4 / 100.0, RADIUS * 2.4 / 100.0, 1.0))
        log.append('floor %s' % actor.get_actor_scale3d())

cube = eal.load_asset('/Engine/BasicShapes/Cube')
material = eal.load_asset('/Game/Duel/Materials/MI_ArenaFloor')
length = 2.0 * math.pi * RADIUS / SEGMENTS * 1.05
for i in range(SEGMENTS):
    angle = 2.0 * math.pi * i / SEGMENTS
    location = unreal.Vector(RADIUS * math.cos(angle), RADIUS * math.sin(angle), HEIGHT / 2.0)
    wall = actors.spawn_actor_from_class(unreal.StaticMeshActor, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=math.degrees(angle)))
    wall.set_actor_label('ArenaWall_%02d' % i)
    mesh = wall.static_mesh_component
    mesh.set_static_mesh(cube)
    if material:
        mesh.set_material(0, material)
    # The cube is 100 cm: thickness along the radius, length along the ring.
    wall.set_actor_scale3d(unreal.Vector(THICK / 100.0, length / 100.0, HEIGHT / 100.0))
log.append('%d wall segments at %.0f cm' % (SEGMENTS, RADIUS))
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
result = '\n'.join(log)
