"""Foot slide of every locomotion clip both fighters play (the task, section 3: at most 10%).

The capsule moves by the clips' own root motion times the fighter's LocomotionTravelScale (DECISIONS,
D46 and D53), so on screen a foot slides as much as it does here, plus what cross-fades add.

Metric: frames in which a heel or ball joint is in its lowest quarter (bearing weight). For each such
frame, the joint's horizontal velocity on the ground, i.e. its velocity relative to the root plus the
capsule's velocity (root velocity times the travel scale); slide = the sum of those speeds over the sum
of the capsule's speed in the same frames. 0% = nailed to the floor.

Run with the pythonscript commandlet; writes Saved/FootSlide.txt.
"""
import unreal

eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
OPT = unreal.AnimPoseEvaluationOptions()
WORLD = unreal.AnimPoseSpaces.WORLD
P = '/Game/Duel/Anims/Player/'
B = '/Game/Duel/Anims/Boss/'
DIRS = ('F_0', 'F_R_45', 'F_R_90', 'B_R_45', 'B_180', 'B_L_45', 'F_L_90', 'F_L_45')
player_scale = eal.load_asset('/Game/Duel/Data/DA_Player').get_editor_property('anim_set').get_editor_property('locomotion_travel_scale')
boss_scale = eal.load_asset('/Game/Duel/Data/DA_SwordBoss').get_editor_property('anim_set').get_editor_property('locomotion_travel_scale')
CLIPS = []
for kind in ('Walk_Combat', 'Walk_Block'):
    for phase in ('Start', 'Loop', 'Stop'):
        CLIPS += [(P + '%s_%s_%s_RM' % (kind, phase, d), player_scale) for d in DIRS]
CLIPS += [(P + 'Run_Combat_%s_F_0_RM' % phase, player_scale) for phase in ('Start', 'Loop', 'Stop')]
CLIPS += [(B + 'Strafe_Walk_' + d, boss_scale) for d in ('F', 'FR', 'R', 'BR', 'B', 'BL', 'L', 'FL')]
CLIPS += [(B + 'Strafe_Walk_%s_%s' % (d, e), boss_scale) for d in ('F', 'R', 'B', 'L') for e in ('Start', 'End')]


def slide(seq, scale):
    n = int(seq.get_play_length() * 120)
    frames = [ape.get_anim_pose_at_time(seq, i / 120.0, OPT) for i in range(n + 1)]
    root = [ape.get_bone_pose(f, 'root', WORLD).translation for f in frames]
    ground = moved = 0.0
    for side in ('l', 'r'):
        for bone in ('foot_', 'ball_'):
            pos = [ape.get_bone_pose(f, bone + side, WORLD).translation for f in frames]
            cut = sorted(p.z for p in pos)[int(len(pos) * 0.25)]
            for i in range(n):
                if pos[i].z <= cut and pos[i + 1].z <= cut:
                    body = root[i + 1] - root[i]
                    on_ground = (pos[i + 1] - pos[i]) - body + body * scale
                    ground += (on_ground.x ** 2 + on_ground.y ** 2) ** 0.5
                    moved += (body.x ** 2 + body.y ** 2) ** 0.5 * scale
    return 100.0 * ground / moved if moved > 1.0 else None


rows = ['travel scale: player %.2f, boss %.2f' % (player_scale, boss_scale)]
for path, scale in CLIPS:
    seq = eal.load_asset(path)
    if not seq:
        rows.append('%-36s missing' % path.split('/')[-1])
        continue
    pct = slide(seq, scale)
    rows.append('%-36s %s' % (path.split('/')[-1], '%.1f%%' % pct if pct is not None else '-'))
open(unreal.Paths.project_saved_dir() + 'FootSlide.txt', 'w').write('\n'.join(rows))
