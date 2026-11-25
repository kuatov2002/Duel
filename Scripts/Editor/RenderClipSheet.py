"""Renders frames of animation clips in the editor, for contact sheets (Docs/PackComparison and checks
of retargeted clips). Run through the MCP Python tool; it uses the open editor world, so open an empty
level first (OpenStudio below does that) and never save it.

    exec(open(r'<repo>/Scripts/Editor/RenderClipSheet.py', encoding='utf-8').read(), g)
    g['open_studio']()
    g['render_clip'](mesh, clip, out_dir, weapon=(static_mesh_path, bone_or_socket), frames=16, view='side')

The camera follows the root bone (clips with root motion travel), looks at the body from the side
(or 'front' / 'three_quarter') and keeps the whole body in frame. Frames land as frame_NN.png;
Scripts/MakeClipSheet.py lays them out.
"""
import asyncio
import os

import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
OPT = unreal.AnimPoseEvaluationOptions()
STUDIO = '/Game/Duel/Maps/L_ClipStudio'
SIZE = 384
EXPOSURE = 0.0


def world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def open_studio():
    """An empty lit level with a floor. Created once; it holds nothing the game uses."""
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if eal.does_asset_exist(STUDIO):
        les.load_level(STUDIO)
        return
    les.new_level(STUDIO)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0.0, pitch=-40.0, yaw=30.0))
    sun.light_component.set_intensity(6.0)
    actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 600))
    floor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    floor.static_mesh_component.set_static_mesh(eal.load_asset('/Engine/BasicShapes/Plane'))
    floor.set_actor_scale3d(unreal.Vector(80, 80, 1))
    floor.static_mesh_component.set_material(0, eal.load_asset('/Engine/EngineMaterials/WorldGridMaterial'))
    les.save_current_level()


def _spawn_figure(mesh, weapon):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    figure = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
    skc = figure.skeletal_mesh_component
    skc.set_skeletal_mesh_asset(eal.load_asset(mesh))
    skc.set_update_animation_in_editor(True)
    blade = None
    if weapon:
        asset = eal.load_asset(weapon[0])
        if isinstance(asset, unreal.SkeletalMesh):
            blade = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
            blade.skeletal_mesh_component.set_skeletal_mesh_asset(asset)
        else:
            blade = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
            blade.static_mesh_component.set_static_mesh(asset)
            blade.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        blade.attach_to_component(skc, weapon[1], unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.KEEP_WORLD, False)
        if len(weapon) > 2:
            blade.root_component.set_editor_property('relative_location', weapon[2].translation)
            blade.root_component.set_editor_property('relative_rotation', weapon[2].rotation.rotator())
    return figure, blade


async def render_clip(mesh, clip_path, out_dir, weapon=None, frames=16, view='side', start=0.0, end=None, distance=520.0):
    clip = eal.load_asset(clip_path)
    os.makedirs(out_dir, exist_ok=True)
    for f in os.listdir(out_dir):
        if f.startswith('frame_'):
            os.remove(os.path.join(out_dir, f))
    # The editor world ticks only while a viewport is realtime: without it the pose never updates.
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_set_viewport_realtime(True)
    figure, blade = _spawn_figure(mesh, weapon)
    skc = figure.skeletal_mesh_component
    skc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    skc.set_animation(clip)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    cam = actors.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0))
    cap = cam.capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(world(), SIZE, SIZE, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property('texture_target', rt)
    cap.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property('capture_every_frame', False)
    cap.set_editor_property('fov_angle', 50.0)
    # The figure faces +Y. The camera stands on the named side and looks back at it.
    yaw = {'side': 180.0, 'front': -90.0, 'three_quarter': -135.0, 'left': 0.0}[view]
    pps = cap.get_editor_property('post_process_settings')
    pps.set_editor_property('override_auto_exposure_method', True)
    pps.set_editor_property('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
    pps.set_editor_property('override_auto_exposure_apply_physical_camera_exposure', True)
    pps.set_editor_property('auto_exposure_apply_physical_camera_exposure', False)
    pps.set_editor_property('override_auto_exposure_bias', True)
    pps.set_editor_property('auto_exposure_bias', EXPOSURE)
    cap.set_editor_property('post_process_settings', pps)
    skc.set_play_rate(0.0)
    scale = skc.get_owner().get_actor_scale3d().z
    sun = next((a for a in actors.get_all_level_actors() if isinstance(a, unreal.DirectionalLight)), None)
    end = clip.get_play_length() if end is None else end
    times = [start + (end - start) * i / max(frames - 1, 1) for i in range(frames)]
    for i, t in enumerate(times):
        before = skc.get_socket_location('hand_r')
        skc.set_position(t, False)
        # The editor world has to tick for the pose to be evaluated: real time, not a yield. A
        # background editor ticks slowly, so wait until the hand has moved (or a second has gone).
        for _ in range(10):
            await asyncio.sleep(0.12)
            if i == 0 or (skc.get_socket_location('hand_r') - before).length() > 0.01:
                break
        # Follow the body as drawn: the root's travel shows on the mesh.
        root = skc.get_socket_location('pelvis')
        look = unreal.Vector(root.x, root.y, 90.0 * scale)
        rot = unreal.Rotator(roll=0.0, pitch=-8.0, yaw=yaw)
        forward = rot.get_forward_vector()
        cam.set_actor_location_and_rotation(look - forward * distance * scale, rot, False, False)
        if sun:
            # Light from over the camera's shoulder, so the figure is never a silhouette.
            sun.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-35.0, yaw=yaw + 35.0), False)
        cap.capture_scene()
        unreal.RenderingLibrary.export_render_target(world(), rt, out_dir, 'frame_%02d' % i)
    names = sorted(os.listdir(out_dir))
    for a in [figure, blade, cam]:
        if a:
            a.destroy_actor()
    return [round(t, 3) for t in times], names


async def render_jobs(jobs, root):
    """jobs: (name, mesh, clip, weapon or None, frames, view). Returns {name: times}."""
    done = {}
    for name, mesh, clip, weapon, frames, view in jobs:
        times, _ = await render_clip(mesh, clip, os.path.join(root, name), weapon=weapon, frames=frames, view=view)
        done[name] = times
    return done
