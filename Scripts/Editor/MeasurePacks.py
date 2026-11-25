"""Measures the animation packs on their own UE4 skeletons, before any retarget (Docs/PackComparison).

Run in the editor (MCP Python tool or exec). Writes Saved/PackMeasure/<pack>.json and leaves a short
summary in `result`. What it measures, per pack:
  - foot slide of the root-motion locomotion loops: horizontal drift of a planted foot as a share of
    the distance the root travels (task: <= 10%);
  - wind-up of each attack: clip time of the fastest moment of the blade tip (relative to the root,
    so travel does not count) = when the blade arrives;
  - seams of the chains the pack's naming implies (start -> loop -> stop, combo step -> next step):
    mean distance of key points between the last frame of A and the first frame of B, in cm, with
    the root taken out;
  - the blade through the body: share of frames in which a point of the blade's outer 75% is inside
    a capsule around the legs, hips, torso or head (arms excluded: the hands hold it), or below the floor.
"""
import json
import os
import re

import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
reg = unreal.AssetRegistryHelpers.get_asset_registry()
OPT = unreal.AnimPoseEvaluationOptions()
WORLD = unreal.AnimPoseSpaces.WORLD
OUT = os.path.join(unreal.Paths.project_saved_dir(), 'PackMeasure')
STEP = 1.0 / 30.0
KEY_BONES = ['pelvis', 'head', 'hand_r', 'hand_l', 'foot_r', 'foot_l', 'spine_03']
# (from, to, radius cm): the body the blade must not enter.
CAPSULES = [('pelvis', 'spine_03', 16.0), ('spine_03', 'head', 11.0), ('thigh_l', 'calf_l', 8.0),
            ('thigh_r', 'calf_r', 8.0), ('calf_l', 'foot_l', 6.0), ('calf_r', 'foot_r', 6.0)]

PACKS = {
    'Sword_Animations': dict(weapon=('weapon_r', '/Game/Sword_Animations/Demo/Mannequin/Character/Mesh/Sword'),
        loops=['Walk_Combat_Loop_F_0_RM_Seq', 'Walk_Combat_Loop_L_90_RM_Seq', 'Walk_Combat_Loop_B_180_RM_Seq', 'Run_Combat_Loop_F_0_RM_Seq', 'Walk_Block_Loop_F_0_RM_Seq'],
        starts=['Walk_Combat_Start_F_0_RM_Seq', 'Walk_Combat_Stop_F_0_RM_Seq'],
        attacks=['Combo_Attack_01_01_Seq', 'Combo_Attack_01_02_Seq', 'Combo_Attack_01_03_Seq', 'Combo_Attack_01_04_Seq', 'Combo_Attack_02_01_Seq', 'Combo_Attack_03_01_Seq', 'Combo_Attack_04_01_Seq', 'Parry_Counter_Attack_Seq', 'Execution_01_Seq', 'Power_Attack_End_Seq'],
        chains=[('Idle_Combat_Seq', 'Combo_Attack_01_01_Seq'), ('Combo_Attack_01_01_Seq', 'Combo_Attack_01_02_Seq'), ('Combo_Attack_01_02_Seq', 'Combo_Attack_01_03_Seq'),
                ('Combo_Attack_01_03_Seq', 'Combo_Attack_01_04_Seq'), ('Combo_Attack_01_01_Seq', 'Idle_Combat_Seq'), ('Combo_Attack_01_04_Seq', 'Idle_Combat_Seq'),
                ('Walk_Combat_Start_F_0_Seq', 'Walk_Combat_Loop_F_0_Seq'), ('Walk_Combat_Loop_F_0_Seq', 'Walk_Combat_Stop_F_0_Seq'), ('Walk_Combat_Stop_F_0_Seq', 'Idle_Combat_Seq'),
                ('Idle_Combat_Seq', 'Block_Start_Seq'), ('Block_Start_Seq', 'Block_Loop_Seq'), ('Block_Loop_Seq', 'Block_End_Seq'), ('Block_End_Seq', 'Idle_Combat_Seq'),
                ('Block_Loop_Seq', 'Block_Hit_Seq'), ('Block_Hit_Seq', 'Block_Loop_Seq'), ('Jump_Combat_Start_0_Seq', 'Jump_Combat_Loop_0_Seq'), ('Jump_Combat_Loop_0_Seq', 'Jump_Combat_End_0_Seq'),
                ('Knock_Down_Combat_Start_Seq', 'Knock_Down_Combat_Loop_Seq'), ('Knock_Down_Combat_Loop_Seq', 'Knock_Down_Combat_End_Seq'), ('Idle_Combat_Seq', 'Dodge_Combat_F_Seq'), ('Dodge_Combat_F_Seq', 'Idle_Combat_Seq')]),
    'GreatSword': dict(weapon=('weapon_r', '/Game/GreatSword/GreatSword/Weapon/GreatSword_01'), prefer='/Root',
        loops=['GreatSword_Strafe_Walk_F', 'GreatSword_Strafe_Walk_L', 'GreatSword_Strafe_Walk_B', 'GreatSword_Strafe_Run_F'],
        starts=['GreatSword_Strafe_Walk_F_Start', 'GreatSword_Strafe_Walk_F_End'],
        attacks=['GreatSword_Attack01', 'GreatSword_Attack02', 'GreatSword_Attack03', 'GreatSword_Attack04', 'GreatSword_Attack05', 'GreatSword_Attack06', 'GreatSword_Attack07', 'GreatSword_Attack08',
                 'GreatSword_Attack09', 'GreatSword_Attack10', 'GreatSword_Attack11', 'GreatSword_Attack12', 'GreatSword_SPAttack1', 'GreatSword_SPAttack2', 'GreatSword_FocusEnergy_R_Attack01', 'GreatSword_Whirlwind_PowerEnd1', 'GreatSword_Attack_Execution1'],
        chains=[('GreatSword_Idle', 'GreatSword_Attack01'), ('GreatSword_Attack01', 'GreatSword_Idle'), ('GreatSword_Attack09', 'GreatSword_Attack10'), ('GreatSword_Attack10', 'GreatSword_Attack11'),
                ('GreatSword_Strafe_Walk_F_Start', 'GreatSword_Strafe_Walk_F'), ('GreatSword_Strafe_Walk_F', 'GreatSword_Strafe_Walk_F_End'), ('GreatSword_Strafe_Walk_F_End', 'GreatSword_Idle'),
                ('GreatSword_Idle', 'GreatSword_Defense_Start'), ('GreatSword_Defense_Start', 'GreatSword_Defense_Loop'), ('GreatSword_Defense_Loop', 'GreatSword_Defense_End'), ('GreatSword_Defense_End', 'GreatSword_Idle'),
                ('GreatSword_Defense_Loop', 'GreatSword_Defense_Hit'), ('GreatSword_Defense_Hit', 'GreatSword_Defense_Loop'), ('GreatSword_FocusEnergy_R_Start', 'GreatSword_FocusEnergy_R_Loop'), ('GreatSword_FocusEnergy_R_Loop', 'GreatSword_FocusEnergy_R_Attack01'),
                ('GreatSword_Whirlwind_Start', 'GreatSword_Whirlwind_Loop'), ('GreatSword_Whirlwind_Loop', 'GreatSword_Whirlwind_End'), ('GreatSword_Falldown_F_Start', 'GreatSword_Falldown_F_Loop'), ('GreatSword_Falldown_F_Loop', 'GreatSword_Falldown_F_End')]),
    'HammerAnimationSet': dict(weapon=('ik_hand_gun', '/Game/HammerAnimationSet/Meshes/SK_HammerMesh'), prefer='/RootMotion',
        loops=['WalkForward_Root', 'WalkLeft_Root', 'WalkBackward_Root', 'RunForward_Root'], starts=[],
        attacks=['Attack1_Root', 'Attack2_Root', 'Attack3_Root', 'HeavyAttack1_Root', 'HeavyAttack2_Root', 'LeapAttack_Root', 'Kick_Root'],
        chains=[('Idle_Root', 'Attack1_Root'), ('Attack1_Root', 'Idle_Root'), ('Attack1_Root', 'Attack2_Root'), ('Attack2_Root', 'Attack3_Root'), ('Idle_Root', 'BlockStart_Root'), ('BlockStart_Root', 'BlockLoop_Root'),
                ('BlockLoop_Root', 'BlockEnd_Root'), ('BlockLoop_Root', 'BlockImpact_Root'), ('BlockImpact_Root', 'BlockLoop_Root'), ('Idle_Root', 'WalkForward_Root')]),
    'KatanaAnimationSet': dict(weapon=('ik_hand_gun', '/Game/KatanaAnimationSet/Meshes/SK_Katana'), prefer='/RootMotion',
        loops=['WalkForward_Root', 'WalkLeft_Root', 'WalkBack_Root', 'RunForward_Root'], starts=[],
        attacks=['Attack1_Root', 'Attack2_Root', 'Attack3_Root', 'Combo1_Attack1_Root', 'Combo1_Attack2_Root', 'Combo1_Attack3_Root', 'Combo1_Attack4_Root', 'Combo2_Attack1_Root'],
        chains=[('Idle_Root', 'Attack1_Root'), ('Attack1_Root', 'Idle_Root'), ('Combo1_Attack1_Root', 'Combo1_Attack2_Root'), ('Combo1_Attack2_Root', 'Combo1_Attack3_Root'), ('Combo1_Attack3_Root', 'Combo1_Attack4_Root'),
                ('Idle_Root', 'BlockStart_Root'), ('BlockStart_Root', 'BlockLoop_Root'), ('BlockLoop_Root', 'BlockEnd_Root'), ('BlockLoop_Root', 'BlockHit_Root'), ('BlockHit_Root', 'BlockLoop_Root')]),
}


def clip_index(pack, prefer):
    index = {}
    for data in reg.get_assets_by_path('/Game/' + pack, True):
        if str(data.asset_class_path.asset_name) != 'AnimSequence':
            continue
        name, path = str(data.asset_name), str(data.package_name)
        if name not in index or (prefer and prefer in path):
            index[name] = path
    return index


def v(t):
    return (t.x, t.y, t.z)


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def length(a):
    return (a[0] ** 2 + a[1] ** 2 + a[2] ** 2) ** 0.5


def seg_dist(p, a, b):
    ab, ap = sub(b, a), sub(p, a)
    den = ab[0] ** 2 + ab[1] ** 2 + ab[2] ** 2
    t = max(0.0, min(1.0, (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / den)) if den > 0 else 0.0
    return length(sub(p, (a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t)))


def blade_axis(mesh_path):
    """The weapon's long axis in its own space, from the grip (origin) to the far end."""
    mesh = eal.load_asset(mesh_path)
    if isinstance(mesh, unreal.StaticMesh):
        box = mesh.get_bounding_box()
        lo, hi = v(box.min), v(box.max)
    else:
        b = mesh.get_bounds()
        o, e = v(b.origin), v(b.box_extent)
        lo, hi = sub(o, e), (o[0] + e[0], o[1] + e[1], o[2] + e[2])
    axis = max(range(3), key=lambda i: hi[i] - lo[i])
    far = hi[axis] if abs(hi[axis]) > abs(lo[axis]) else lo[axis]
    tip = [0.0, 0.0, 0.0]
    tip[axis] = far
    return tuple(tip)


def sample(clip, t, bones):
    pose = ape.get_anim_pose_at_time(clip, t, OPT)
    return {b: ape.get_bone_pose(pose, b, WORLD) for b in bones}


def measure_pack(pack, cfg):
    index = clip_index(pack, cfg.get('prefer'))
    weapon_bone, weapon_mesh = cfg['weapon']
    tip_local = blade_axis(weapon_mesh)
    bones = sorted(set(KEY_BONES + [weapon_bone, 'root', 'ball_l', 'ball_r'] + [b for c in CAPSULES for b in c[:2]]))
    out = {'pack': pack, 'clips': len(index), 'blade_cm': round(length(tip_local), 1), 'loops': {}, 'attacks': {}, 'chains': {}, 'missing': []}

    def load(name):
        if name not in index:
            out['missing'].append(name)
            return None
        return eal.load_asset(index[name])

    def blade_points(frame):
        hand = frame[weapon_bone]
        return [v(hand.transform_location(unreal.Vector(tip_local[0] * s, tip_local[1] * s, tip_local[2] * s))) for s in (0.25, 0.5, 0.75, 1.0)]

    def penetration(clip):
        n = bad = floor = 0
        length_s = clip.get_play_length()
        t = 0.0
        while t <= length_s:
            f = sample(clip, t, bones)
            pts = blade_points(f)
            caps = [(v(f[a].translation), v(f[b].translation), r) for a, b, r in CAPSULES]
            ground = v(f['root'].translation)[2]
            if any(seg_dist(p, a, b) < r for p in pts for a, b, r in caps):
                bad += 1
            if any(p[2] < ground - 2.0 for p in pts):
                floor += 1
            n += 1
            t += STEP
        return round(100.0 * bad / max(n, 1), 1), round(100.0 * floor / max(n, 1), 1)

    for name in cfg['loops'] + cfg['starts']:
        clip = load(name)
        if not clip:
            continue
        L = clip.get_play_length()
        frames = [sample(clip, i * STEP, bones) for i in range(int(L / STEP) + 1)]
        root = [v(f['root'].translation) for f in frames]
        travel = sum(length(sub(root[i + 1], root[i])[:2] + (0,)) for i in range(len(root) - 1))
        # Stance: the 40% of frames in which a foot is lowest. Slide = its mean ground speed there
        # over the root's mean speed (0 = planted, 100% = skating along with the body).
        ratios = []
        mean_root = travel / L if L else 0.0
        for foot in ('ball_l', 'ball_r'):
            pos = [v(f[foot].translation) for f in frames]
            cut = sorted(p[2] for p in pos)[int(len(pos) * 0.4)]
            stance = [p[2] <= cut for p in pos]
            speeds = [length(sub(pos[i + 1], pos[i])[:2] + (0,)) / STEP for i in range(len(pos) - 1) if stance[i] and stance[i + 1]]
            if speeds and mean_root > 1:
                ratios.append(sum(speeds) / len(speeds) / mean_root)
        drift = (sum(ratios) / len(ratios)) * travel if ratios else 0.0
        out['loops'][name] = dict(seconds=round(L, 3), speed_cms=round(travel / L, 1) if L else 0, slide_pct=round(100.0 * drift / travel, 1) if travel > 1 else None)

    for name in cfg['attacks']:
        clip = load(name)
        if not clip:
            continue
        L = clip.get_play_length()
        prev, best, best_t, t = None, 0.0, 0.0, 0.0
        while t <= L:
            f = sample(clip, t, bones)
            tip = blade_points(f)[-1]
            rel = sub(tip, v(f['root'].translation))
            if prev is not None:
                speed = length(sub(rel, prev)) / STEP
                if speed > best:
                    best, best_t = speed, t
            prev, t = rel, t + STEP
        first = sample(clip, 0.0, ['root'])['root'].translation
        last = sample(clip, L, ['root'])['root'].translation
        body, floor = penetration(clip)
        out['attacks'][name] = dict(seconds=round(L, 3), contact_s=round(best_t, 3), tip_speed_ms=round(best / 100.0, 1),
                                    root_travel_cm=round(length(sub(v(last), v(first))), 1), blade_in_body_pct=body, blade_in_floor_pct=floor)

    for a_name, b_name in cfg['chains']:
        a, b = load(a_name), load(b_name)
        if not a or not b:
            continue
        fa = sample(a, a.get_play_length(), KEY_BONES + ['root'])
        fb = sample(b, 0.0, KEY_BONES + ['root'])
        ra, rb = fa['root'], fb['root']
        d = [length(sub(v(ra.inverse_transform_location(fa[k].translation)), v(rb.inverse_transform_location(fb[k].translation)))) for k in KEY_BONES]
        seam = round(sum(d) / len(d), 1)
        # Where in A the pose comes closest to B's first frame: the cut the author left for a chain.
        best, best_t, t = 1e9, 0.0, 0.0
        while seam > 5.0 and t <= a.get_play_length():
            fa = sample(a, t, KEY_BONES + ['root'])
            ra = fa['root']
            m = sum(length(sub(v(ra.inverse_transform_location(fa[k].translation)), v(rb.inverse_transform_location(fb[k].translation)))) for k in KEY_BONES) / len(KEY_BONES)
            if m < best:
                best, best_t = m, t
            t += STEP
        out['chains']['%s -> %s' % (a_name, b_name)] = seam if seam <= 5.0 else [seam, 'closest %.1f cm at %.2f s' % (best, best_t)]
    return out


os.makedirs(OUT, exist_ok=True)
summary = []
for pack, cfg in PACKS.items():
    if globals().get('ONLY') and pack not in ONLY:
        continue
    data = measure_pack(pack, cfg)
    with open(os.path.join(OUT, pack + '.json'), 'w', encoding='utf-8') as fh:
        json.dump(data, fh, indent=1)
    slides = [l['slide_pct'] for l in data['loops'].values() if l['slide_pct'] is not None]
    summary.append('%s: loops slide max %s%%, attacks %d, seams mean %.1f cm, blade-in-body max %s%%, missing %s' % (
        pack, max(slides) if slides else '-', len(data['attacks']), sum(c if not isinstance(c, list) else c[0] for c in data['chains'].values()) / max(len(data['chains']), 1),
        max([x['blade_in_body_pct'] for x in data['attacks'].values()] or [0]), data['missing']))
result = '\n'.join(summary)
