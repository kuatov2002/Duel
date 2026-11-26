"""When does each attack clip of the boss carry its blade through a standing opponent?

For every clip: the stretch of clip time in which the blade (root motion and the body scale of 1.2
included) is within a hurtbox radius of an opponent standing ahead of the boss, the height at which
it crosses the body, and the speed of the tip. A damage window that does not overlap this stretch
never touches anyone (Docs/DESIGN_GAP.md). Run with the pythonscript commandlet; writes Saved/Reach.txt.
"""
import unreal, math
eal = unreal.EditorAssetLibrary
ape = unreal.AnimPoseExtensions
OPT = unreal.AnimPoseEvaluationOptions()
WORLD = unreal.AnimPoseSpaces.WORLD
B = '/Game/Duel/Anims/Boss/'
mesh = eal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
SOCKETS = {}
for i in range(mesh.num_sockets()):
    s = mesh.get_socket_by_index(i)
    SOCKETS[str(s.get_editor_property('socket_name'))] = (str(s.get_editor_property('bone_name')), unreal.Transform(location=s.get_editor_property('relative_location'), rotation=s.get_editor_property('relative_rotation')))
SCALE = 1.2
def world_point(pose, socket):
    bone, rel = SOCKETS[socket]
    return ape.get_bone_pose(pose, bone, WORLD).transform_location(rel.translation)
def seg_dist(p1, q1, p2, q2):
    # distance between segments p1q1 and p2q2 (tuples)
    def sub(a, b): return (a[0]-b[0], a[1]-b[1], a[2]-b[2])
    def dot(a, b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
    d1, d2, r = sub(q1, p1), sub(q2, p2), sub(p1, p2)
    a, e, f = dot(d1, d1), dot(d2, d2), dot(d2, r)
    c, b = dot(d1, r), dot(d1, d2)
    den = a*e - b*b
    s = min(max((b*f - c*e)/den, 0.0), 1.0) if den > 1e-9 else 0.0
    t = (b*s + f)/e if e > 1e-9 else 0.0
    if t < 0: t = 0.0; s = min(max(-c/a, 0.0), 1.0)
    elif t > 1: t = 1.0; s = min(max((b - c)/a, 0.0), 1.0)
    c1 = (p1[0]+d1[0]*s, p1[1]+d1[1]*s, p1[2]+d1[2]*s)
    c2 = (p2[0]+d2[0]*t, p2[1]+d2[1]*t, p2[2]+d2[2]*t)
    return math.sqrt(dot(sub(c1, c2), sub(c1, c2))), c2[2], s
out = []
names = ['Attack01','Attack02','Attack03','Combo_Attack03_1','Attack04','Attack05','Attack06','Attack07','Attack08','Attack09','Attack10','Attack11','Attack12','FocusEnergy_L_Attack01','FocusEnergy_R_Attack01','FocusEnergy_R_Attack02','FocusEnergy_R_Attack03','SPAttack1','SPAttack1_1','SPAttack2','Whirlwind_Start','Whirlwind_Loop','Whirlwind_End','Whirlwind_PowerEnd1','Whirlwind_PowerEnd2']
for n in names:
    seq = eal.load_asset(B + n)
    L = seq.get_play_length()
    step = 1 / 120.0
    N = int(L / step)
    frames = []
    for i in range(N + 1):
        pose = ape.get_anim_pose_at_time(seq, i * step, OPT)
        base, tip = world_point(pose, 'GreatSwordBase'), world_point(pose, 'GreatSwordTip')
        root = ape.get_bone_pose(pose, 'root', WORLD).translation
        frames.append(((base.x*SCALE, base.y*SCALE, base.z*SCALE), (tip.x*SCALE, tip.y*SCALE, tip.z*SCALE), (root.x*SCALE, root.y*SCALE)))
    lines = []
    # The player stands still in the world where the boss's reach puts him: G cm in front of where the boss ends up
    # at each moment is not right, so the target is fixed ahead of the START: start distance D, and the boss's root motion closes it.
    for D in (160, 220, 300):
        hits = []
        for i in range(1, N + 1):
            base, tip, root = frames[i]
            target_lo, target_hi = (0.0, D, 0.0), (0.0, D, 192.0)
            # the bodies cannot overlap: the target is pushed ahead of the boss's capsule (132 cm between centres)
            ty = max(D, root[1] + 132.0)
            target_lo, target_hi = (root[0] * 0.0, ty, 0.0), (0.0, ty, 192.0)
            d, z, s = seg_dist(base, tip, target_lo, target_hi)
            speed = math.sqrt(sum((frames[i][1][k] - frames[i-1][1][k])**2 for k in range(3))) / step
            if d < 56.0 and speed > 1500:
                hits.append((i * step, d, z, speed, s))
        # group into contiguous intervals
        groups = []
        for h in hits:
            if groups and h[0] - groups[-1][-1][0] < 0.05: groups[-1].append(h)
            else: groups.append([h])
        desc = []
        for g in groups:
            best = max(g, key=lambda h: h[3])
            desc.append('%.2f-%.2f (peak %.2f, %d cm/s, body z=%.0f, min gap %.0f)' % (g[0][0], g[-1][0], best[0], best[3], sum(h[2] for h in g)/len(g), min(h[1] for h in g)))
        lines.append('  start %d cm: %s' % (D, '; '.join(desc) if desc else 'never touches'))
    out.append('%s (%.2f s)\n%s' % (n, L, '\n'.join(lines)))
open(unreal.Paths.project_saved_dir() + 'Reach.txt', 'w').write('\n'.join(out))
