"""Builds every action, montage and both fighters' data from their own packs (DECISIONS, D45-D50).

Run in the editor through the MCP Python tool, after RetargetPacks.py and BuildFighters.py:
    g = {'unreal': unreal}; exec(open(r'<repo>/Scripts/Editor/BuildDuel.py', encoding='utf-8').read(), g); g['result']

Rules this script keeps (the task, section 0):
  - the player plays only clips of Sword_Animations, the boss only clips of GreatSword;
  - no frozen frames and no poses cut out of attacks: every montage plays whole clips, or the
    segments the pack's author joined into combos himself (GreatSword's Combo_Sample montages);
  - the wind-up is never cut; a clip's rate is changed by at most x1.25;
  - the timing windows are placed on the clips as they are: each damage window sits on the
    fastest moment of the blade tip, measured from the clip.
Montages and actions are regenerated on every run: this script is their source of truth.
"""
import unreal

eal = unreal.EditorAssetLibrary
al = unreal.AnimationLibrary
ape = unreal.AnimPoseExtensions
tools = unreal.AssetToolsHelpers.get_asset_tools()
OPT = unreal.AnimPoseEvaluationOptions()
WORLD = unreal.AnimPoseSpaces.WORLD

P = '/Game/Duel/Anims/Player/'
B = '/Game/Duel/Anims/Boss/'
OUT = '/Game/Duel/Actions'
CHARS = '/Game/Duel/Characters/'
MANNY = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
ANIM_CLASS = '/Game/Duel/Characters/ABP_Fighter.ABP_Fighter_C'
END = 99.0
ACTIVE = 4 / 60.0          # damage window: four frames around the fastest moment of the tip
PLAYER_LOCK = 0.12         # REFERENCE_SPEC, H: free turning stops this long before the blow
BOSS_LOCK = 0.15           # CombatDesign 9.3
PLAYER_COMBO = globals().get('PLAYER_COMBO', 3)
report = []

mesh = eal.load_asset(MANNY)
SOCKETS = {}
for i in range(mesh.num_sockets()):
    s = mesh.get_socket_by_index(i)
    SOCKETS[str(s.get_editor_property('socket_name'))] = (str(s.get_editor_property('bone_name')),
        unreal.Transform(location=s.get_editor_property('relative_location'), rotation=s.get_editor_property('relative_rotation')))


def tag(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="%s")' % name)
    return t


def clip(path):
    seq = eal.load_asset(path)
    assert seq, 'missing clip %s: run RetargetPacks.py' % path
    return seq


def load_or_create(path, asset_class, factory):
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    folder, name = path.rsplit('/', 1)
    return tools.create_asset(name, folder, asset_class, factory)


def tip_speeds(seq, socket, step=1.0 / 120.0):
    """Speed of a blade socket relative to the root (travel does not count), per step."""
    bone, rel = SOCKETS[socket]
    n = int(seq.get_play_length() / step)
    pts = []
    for i in range(n + 1):
        pose = ape.get_anim_pose_at_time(seq, i * step, OPT)
        tip = ape.get_bone_pose(pose, bone, WORLD).transform_location(rel.translation)
        pts.append(ape.get_bone_pose(pose, 'root', WORLD).inverse_transform_location(tip))
    return [(pts[i + 1] - pts[i]).length() / step for i in range(n)], step


def blows(seq, socket, share=0.45, separation=0.3, after=0.1, floor=2500.0):
    """Clip times of the blows: local maxima of tip speed above `share` of the clip's top speed
    and above `floor` cm/s (a weapon carried or dragged is not a blow), at least `separation`
    apart, not in the first `after` seconds (a blend from the stance)."""
    speeds, step = tip_speeds(seq, socket)
    top = max(speeds[int(after / step):]) if len(speeds) > after / step else max(speeds)
    found = []
    for i in range(1, len(speeds) - 1):
        t = (i + 0.5) * step
        if t < after or speeds[i] < max(share * top, floor) or speeds[i] < speeds[i - 1] or speeds[i] < speeds[i + 1]:
            continue
        if found and t - found[-1][0] < separation:
            if speeds[i] > found[-1][1]:
                found[-1] = (t, speeds[i])
            continue
        found.append((t, speeds[i]))
    return [t for t, _ in found]


def seam(a, b):
    """Clip time in A whose pose is closest to the first frame of B (the author's cut for a chain), and the distance in cm."""
    keys = ['pelvis', 'head', 'hand_r', 'hand_l', 'foot_r', 'foot_l']
    pb = ape.get_anim_pose_at_time(b, 0.0, OPT)
    rb = ape.get_bone_pose(pb, 'root', WORLD)
    target = [rb.inverse_transform_location(ape.get_bone_pose(pb, k, WORLD).translation) for k in keys]
    best, best_t, t = 1e9, 0.0, 0.0
    while t <= a.get_play_length():
        pa = ape.get_anim_pose_at_time(a, t, OPT)
        ra = ape.get_bone_pose(pa, 'root', WORLD)
        d = sum((ra.inverse_transform_location(ape.get_bone_pose(pa, k, WORLD).translation) - target[j]).length() for j, k in enumerate(keys)) / len(keys)
        if d < best:
            best, best_t = d, t
        t += 1.0 / 60.0
    return best_t, best


def first_motion(seq, socket, cm=3.0, step=1.0 / 120.0):
    """Clip time at which the blade tip has moved `cm` from where it starts (root taken out), one frame early."""
    bone, rel = SOCKETS[socket]
    start = None
    t = 0.0
    while t <= seq.get_play_length():
        pose = ape.get_anim_pose_at_time(seq, t, OPT)
        tip = ape.get_bone_pose(pose, 'root', WORLD).inverse_transform_location(ape.get_bone_pose(pose, bone, WORLD).transform_location(rel.translation))
        start = tip if start is None else start
        if (tip - start).length() >= cm:
            return max(0.0, t - 1.0 / 60.0)
        t += step
    return 0.0


def make_montage(name, pieces, windows, blend_in=0.08, blend_out=0.15, slot='DefaultSlot'):
    """pieces: [(clip, [(real s, clip s), ...]), ...], real times absolute. windows: (notify class, start, end, extra)."""
    path = '%s/AM_%s' % (OUT, name)
    first = pieces[0][0]
    if eal.does_asset_exist(path):
        montage = eal.load_asset(path)
    else:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', first)
        factory.set_editor_property('target_skeleton', first.get_editor_property('skeleton'))
        montage = tools.create_asset('AM_' + name, OUT, unreal.AnimMontage, factory)
    al.remove_all_animation_notify_tracks(montage)
    for prop, seconds in (('blend_in', blend_in), ('blend_out', blend_out)):
        blend = montage.get_editor_property(prop)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(prop, blend)
    for index, (piece, knots) in enumerate(pieces):
        unreal.MontageRetime.set_pieces(montage, piece, [unreal.Vector2D(r, c) for r, c in knots], index > 0)
    tracks = montage.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    track.set_editor_property('slot_name', slot)
    tracks[0] = track
    montage.set_editor_property('slot_anim_tracks', tracks)
    length = montage.get_play_length()
    counts = {}
    for notify_class, start, end, extra in windows:
        end = min(end, length)
        if end <= start:
            continue
        label = notify_class.static_class().get_name() + ('_' + extra if isinstance(extra, str) else '')
        counts[label] = counts.get(label, 0) + 1
        track_name = '%s_%d' % (label, counts[label])
        al.add_animation_notify_track(montage, track_name)
        state = al.add_animation_notify_state_event(montage, track_name, start, end - start, notify_class)
        if isinstance(extra, str):
            state.set_editor_property('cancel_into', tag('Window.Cancel.' + extra))
        elif extra is not None:
            state.set_editor_property('rate', extra)
    eal.save_asset(montage.get_path_name(), False)
    return montage


def add_warp_window(montage, end):
    """Motion Warping may close the distance to the target in the wind-up (ADuelFighter::AimAttack)."""
    if end <= 0.05:
        return
    al.add_animation_notify_track(montage, 'Warp')
    state = al.add_animation_notify_state_event(montage, 'Warp', 0.0, end, unreal.AnimNotifyState_MotionWarping)
    modifier = unreal.new_object(unreal.RootMotionModifier_SkewWarp, outer=state)
    modifier.set_editor_property('warp_target_name', 'AttackTarget')
    modifier.set_editor_property('ignore_z_axis', True)
    modifier.set_editor_property('warp_rotation', False)
    state.set_editor_property('root_motion_modifier', modifier)
    eal.save_asset(montage.get_path_name(), False)


# ----- Sounds (Docs/SOUND_LIST.md). Packs: Free Realistic Sword Sound Effects, Free Game Sound Effects
# Starter Pack, Free Game Sound Effects Sampler; none of the animation packs carries sound.
SND = {
    'swing_light': '/Game/FreeGameSoundsVol1/SFX/Sword_Swing_Fast_Light/Sword_Swing_Fast_Light_01',
    'swing_medium': '/Game/FreeGameSoundsVol1/SFX/Sword_Swing_Medium/Sword_Swing_Medium_01',
    'swing_heavy': '/Game/FreeGameSoundsVol1/SFX/Sword_Swing_Heavy/Sword_Swing_Heavy_01',
    'swing_overhead': '/Game/FreeGameSoundsVol1/SFX/Sword_Swing_Overhead/Sword_Swing_Overhead_01',
    'step': ['/Game/FreeGameSoundsVol1/SFX/Footsteps_Dry_Leaves/Footsteps_Dry_Leaves_0%d' % i for i in (1, 2, 3)],
}


def sound(path):
    found = unreal.EditorAssetLibrary.find_asset_data(path)
    if found.is_valid():
        return found.get_asset()
    for data in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(path.rsplit('/', 1)[0], False):
        if str(data.asset_name).lower() == path.rsplit('/', 1)[1].lower():
            return data.get_asset()
    report.append('sound missing: %s' % path)
    return None


def add_sound(anim, time, snd, volume=1.0, track='Sound'):
    """A sound fired by the animation itself, so it lands on the frame of the motion at any frame rate."""
    if snd is None:
        return
    if track not in [str(t) for t in al.get_animation_notify_track_names(anim)]:
        al.add_animation_notify_track(anim, track)
    notify = al.add_animation_notify_event(anim, track, max(0.0, time), unreal.AnimNotify_PlaySound)
    notify.set_editor_property('sound', snd)
    notify.set_editor_property('volume_multiplier', volume)
    notify.set_editor_property('follow', True)
    notify.set_editor_property('attach_name', 'hand_r')


def plain_montage(name, seq, rate=1.0, blend_in=0.08, blend_out=0.15, end=None):
    end = seq.get_play_length() if end is None else end
    return make_montage(name, [(seq, [(0.0, 0.0), (end / rate, end)])], [], blend_in, blend_out)


def make_action(name, montage, state_tag, damage=0.0, play_rate=1.0, **hit):
    path = '%s/DA_%s' % (OUT, name)
    if eal.does_asset_exist(path):
        action = eal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.ActionData)
        action = tools.create_asset('DA_' + name, OUT, unreal.ActionData, factory)
    action.set_editor_property('montage', montage)
    action.set_editor_property('play_rate', play_rate)
    action.set_editor_property('montage_start_time', 0.0)
    action.set_editor_property('montage_end_time', 0.0)
    action.set_editor_property('root_motion_scale', 1.0)
    action.set_editor_property('state_tag', tag(state_tag))
    action.set_editor_property('combo_next', None)
    action.set_editor_property('directional_variants', [])
    action.set_editor_property('heal_fraction', 0.0)
    data = action.get_editor_property('hit')
    data.set_editor_property('attack_id', name)
    data.set_editor_property('damage', damage)
    for key, value in (('heavy', False), ('can_guard', True), ('can_deflect', True), ('perilous_type', unreal.PerilousType.NONE)):
        data.set_editor_property(key, hit.get(key, value))
    action.set_editor_property('hit', data)
    eal.save_asset(action.get_path_name(), False)
    return action


def straight(seq, rate=1.0, start=0.0, end=None, at=0.0):
    """One piece: the clip from `start` to `end` at `rate`, beginning at real time `at`."""
    end = seq.get_play_length() if end is None else end
    return (seq, [(at, start), (at + (end - start) / rate, end)])


# =============================================================================================
# PLAYER: Sword_Animations
# =============================================================================================
def player_attack(name, seq, cut=None, damage=20.0):
    """One step of the pack's combo, whole. The combo window sits on the author's cut to the next
    step (where this step's pose meets the next one's first frame), so the chain is seamless."""
    contact = blows(seq, 'SwordTip')[0]
    hit_from, hit_to = contact - ACTIVE / 2, contact + ACTIVE / 2
    total = seq.get_play_length()
    recovery_heal = hit_to + (total - hit_to) * 0.5
    windows = [
        (unreal.ANS_HitWindow, hit_from, hit_to, None),
        (unreal.ANS_CancelWindow, 0.0, hit_from, 'Guard'),
        (unreal.ANS_CancelWindow, hit_to, END, 'Guard'),
        (unreal.ANS_CancelWindow, 0.0, hit_from, 'Dodge'),
        (unreal.ANS_CancelWindow, hit_to, END, 'Dodge'),
        (unreal.ANS_CancelWindow, hit_to, END, 'Jump'),
        (unreal.ANS_CancelWindow, recovery_heal, END, 'Heal'),
        (unreal.ANS_BufferOpen, hit_from, END, None),
        (unreal.ANS_Tracking, 0.0, hit_from - PLAYER_LOCK, 720.0),
        (unreal.ANS_Tracking, hit_from - PLAYER_LOCK, hit_to, 90.0),
    ]
    if cut is not None:
        windows.append((unreal.ANS_ComboWindow, max(hit_to + 0.02, cut - 0.03), cut + 0.15, None))
    montage = make_montage(name, [straight(seq)], windows, blend_in=0.08, blend_out=0.2)
    add_warp_window(montage, hit_from - PLAYER_LOCK)
    add_sound(montage, contact - 0.1, sound(SND['swing_light'] if damage < 25 else SND['swing_medium']), 0.8)
    eal.save_asset(montage.get_path_name(), False)
    report.append('%s: %s, blow at %.3f s, combo cut %s, %.2f s' % (name, seq.get_name(), contact, '%.3f' % cut if cut is not None else '-', total))
    return make_action(name, montage, 'State.Attacking', damage)


steps = [clip(P + 'Combo_Attack_%02d_%02d' % (PLAYER_COMBO, n)) for n in (1, 2, 3, 4)]
cuts = []
for a, b in zip(steps, steps[1:]):
    t, d = seam(a, b)
    cuts.append(t)
    report.append('combo seam %s -> %s at %.3f s, %.1f cm' % (a.get_name(), b.get_name(), t, d))
attacks = [player_attack('Attack%d' % (i + 1), seq, cuts[i] if i < len(cuts) else None, 20.0 if i < 3 else 28.0) for i, seq in enumerate(steps)]
for a, b in zip(attacks, attacks[1:]):
    a.set_editor_property('combo_next', b)
    eal.save_asset(a.get_path_name(), False)

# Dodge: the pack's combat dodge in four directions, cut to the design's step (CombatDesign 2.5,
# REFERENCE_SPEC H): i-frames on frames 2 to 10, guard after 0.2 s, attack after 0.3 s, another
# step after 0.35 s, over at 0.45 s. Only the clip's slow return to the stance is left out; its
# start, where the travel is, plays whole.
DODGE_SECONDS = 0.45
DODGE_WINDOWS = [
    (unreal.ANS_IFrames, 2 / 60.0, 10 / 60.0, None),
    (unreal.ANS_BufferOpen, 0.05, END, None),
    (unreal.ANS_CancelWindow, 0.20, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.30, END, 'Attack'),
    (unreal.ANS_CancelWindow, 0.35, END, 'Dodge'),
    (unreal.ANS_CancelWindow, 0.35, END, 'Jump'),
]
dodges = []
for suffix, clip_name in (('Fwd', 'Dodge_Combat_F'), ('Bwd', 'Dodge_Combat_B'), ('Left', 'Dodge_Combat_L'), ('Right', 'Dodge_Combat_R')):
    seq = clip(P + clip_name)
    dodge = make_action('Dodge' + suffix, make_montage('Dodge' + suffix, [straight(seq)], DODGE_WINDOWS, 0.05, 0.25), 'State.Dodging')
    dodge.set_editor_property('montage_end_time', DODGE_SECONDS)
    eal.save_asset(dodge.get_path_name(), False)
    dodges.append(dodge)
dodges[0].set_editor_property('directional_variants', dodges)
eal.save_asset(dodges[0].get_path_name(), False)

# Reactions (actions: they lock input). Flinch from four sides; guard may cut it after 0.15 s,
# a dodge after 0.25 s (cancel table, section 6).
FLINCH_WINDOWS = [(unreal.ANS_CancelWindow, 0.15, END, 'Guard'), (unreal.ANS_CancelWindow, 0.25, END, 'Dodge')]
flinches = []
for suffix, side in (('Front', 'F'), ('Back', 'B'), ('Left', 'L'), ('Right', 'R')):
    seq = clip(P + 'Hit_Combat_' + side)
    flinches.append(make_action('Flinch' + suffix, make_montage('Flinch' + suffix, [straight(seq)], FLINCH_WINDOWS, 0.05, 0.15), 'State.Flinching'))
flinches[0].set_editor_property('directional_variants', flinches)
eal.save_asset(flinches[0].get_path_name(), False)
knockdown = make_action('Knockdown', make_montage('Knockdown', [straight(clip(P + 'Hit_Large_Combat_F'))], [(unreal.ANS_CancelWindow, 0.6, END, 'Dodge')], 0.05, 0.2), 'State.Flinching')
repelled = make_action('Repelled', make_montage('Repelled', [straight(clip(P + 'Hit_Combat_F'))], [(unreal.ANS_CancelWindow, 0.35, END, 'Guard')], 0.05, 0.15), 'State.Flinching')

# Counter to a perilous thrust: the pack's parry and counter. Invulnerable up to just before its blow.
parry = clip(P + 'Parry_Counter_Attack')
parry_blows = blows(parry, 'SwordTip', after=0.25)
counter_hit = parry_blows[0]
counter_montage = None
counter = make_action('Counter', make_montage('Counter', [straight(parry)], [
    (unreal.ANS_IFrames, 0.0, counter_hit - 0.1, None),
    (unreal.ANS_HitWindow, counter_hit - ACTIVE / 2, counter_hit + ACTIVE / 2, None),
    (unreal.ANS_CancelWindow, counter_hit + 0.3, END, 'Guard'),
    (unreal.ANS_CancelWindow, counter_hit + 0.3, END, 'Dodge'),
], 0.03, 0.2), 'State.Attacking', 25.0)
report.append('Counter: Parry_Counter_Attack, blow at %.3f s (all %s)' % (counter_hit, ['%.2f' % t for t in parry_blows]))

# Deathblow: the pack's execution. Invulnerable for the whole action, no windows.
execution = clip(P + 'Execution_01')
deathblow = make_action('Deathblow', make_montage('Deathblow', [straight(execution)], [], 0.05, 0.2), 'State.Invulnerable')
exec_blows = blows(execution, 'SwordTip', after=0.15)
deathblow.set_editor_property('impact_time', exec_blows[0] if exec_blows else 0.3)
eal.save_asset(deathblow.get_path_name(), False)
report.append('Deathblow: Execution_01, blade arrives at %s s' % ['%.2f' % t for t in exec_blows])

# Heal: the pack has no drinking clip. The heal is the stance itself, held for 0.9 s (section 2.9),
# with its own sound and light (DuelPlayerCharacter::HandleActionStarted).
# The montage runs past 0.9 s by its blend-out: the action (and the heal) ends where the blend-out starts.
heal = make_action('Heal', make_montage('Heal', [straight(clip(P + 'Idle_Combat'), end=1.05)], [(unreal.ANS_BufferOpen, 0.65, END, None)], 0.15, 0.15), 'State.Healing')
heal.set_editor_property('heal_fraction', 0.4)
eal.save_asset(heal.get_path_name(), False)

block_hit = clip(P + 'Block_Hit')
player_guard_hit = plain_montage('GuardHit', block_hit, 1.0, 0.03, 0.15)
player_deflect = plain_montage('Deflect', block_hit, 1.25, 0.02, 0.15)
player_break = plain_montage('GuardBreak', clip(P + 'Block_Hit_Break'), 1.0, 0.03, 0.2)
player_death = plain_montage('Death', clip(P + 'Hit_Combat_Death'), 1.0, 0.05, 0.0)


MAX_SLIDE = 10.0  # the task, section 3


def foot_slide(seq, scale=1.0):
    """Scripts/Editor/MeasureFootSlide.py, same metric: weight-bearing heel and ball speed on the ground
    over the capsule's speed, in %. None if the body hardly moves."""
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
                    g = (pos[i + 1] - pos[i]) - body + body * scale
                    ground += (g.x ** 2 + g.y ** 2) ** 0.5
                    moved += (body.x ** 2 + body.y ** 2) ** 0.5 * scale
    return 100.0 * ground / moved if moved > 1.0 else None


def keep_if_planted(seq, scale=1.0):
    """A start or stop of the pack plays only if its feet hold (<= 10%); otherwise the loop is joined or left
    by a cross-fade (DECISIONS, D53)."""
    pct = foot_slide(seq, scale)
    ok = pct is not None and pct <= MAX_SLIDE
    report.append('  %s: slide %s -> %s' % (seq.get_name(), '%.1f%%' % pct if pct is not None else '-', 'kept' if ok else 'cross-fade instead'))
    return seq if ok else None


def dirs(prefix, suffix='_RM'):
    order = ('F_0', 'F_R_45', 'F_R_90', 'B_R_45', 'B_180', 'B_L_45', 'F_L_90', 'F_L_45')
    d = unreal.DirectionalClips()
    d.set_editor_property('clips', [keep_if_planted(clip(P + prefix + o + suffix)) for o in order])
    return d


player_set = unreal.FighterAnimSet()
for key, value in (
        ('idle', clip(P + 'Idle_Combat')),
        ('run_loop', clip(P + 'Run_Combat_Loop_F_0_RM')), ('run_start', keep_if_planted(clip(P + 'Run_Combat_Start_F_0_RM'))), ('run_stop', clip(P + 'Run_Combat_Stop_F_0_RM')),
        ('strafe_loop', eal.load_asset(CHARS + 'BS_Player_Walk')), ('strafe_starts', dirs('Walk_Combat_Start_')), ('strafe_stops', dirs('Walk_Combat_Stop_')),
        ('guard_start', clip(P + 'Block_Start')), ('guard_loop', clip(P + 'Block_Loop')), ('guard_end', clip(P + 'Block_End')),
        ('guard_move_loop', eal.load_asset(CHARS + 'BS_Player_GuardWalk')), ('guard_move_starts', dirs('Walk_Block_Start_')), ('guard_move_stops', dirs('Walk_Block_Stop_')),
        ('jump_start', clip(P + 'Jump_Combat_Start_0')), ('jump_loop', clip(P + 'Jump_Combat_Loop_0')), ('jump_land', clip(P + 'Jump_Combat_End_0')),
        ('guard_start_rate', 1.25), ('guard_blend_in', 0.05), ('blend_time', 0.15),
        ('guard_start_offset', first_motion(clip(P + 'Block_Start'), 'SwordTip'))):
    player_set.set_editor_property(key, value)
report.append('player guard start skips the still lead-in: %.3f s' % player_set.get_editor_property('guard_start_offset'))

player = eal.load_asset('/Game/Duel/Data/DA_Player')
for key, value in (
        ('body_mesh', mesh), ('anim_class', unreal.load_object(None, ANIM_CLASS)), ('body_materials', []), ('body_scale', 1.0),
        ('weapon_mesh', eal.load_asset('/Game/Sword_Animations/Demo/Mannequin/Character/Mesh/Sword')), ('weapon_socket', 'SwordGrip'), ('weapon_scale', 1.0),
        ('weapon_base_socket', 'SwordBase'), ('weapon_mid_socket', 'SwordMid'), ('weapon_tip_socket', 'SwordTip'), ('weapon_trace_radius', 10.0),
        ('anim_set', player_set),
        ('actions', {unreal.ActionInput.ATTACK: attacks[0], unreal.ActionInput.DODGE: dodges[0], unreal.ActionInput.HEAL: heal}),
        ('guard_hit_montage', player_guard_hit), ('deflect_montage', player_deflect), ('posture_break_montage', player_break),
        ('death_montage', player_death), ('life_lost_montage', None), ('hit_react_montage', None),
        ('flinch_action', flinches[0]), ('knockdown_action', knockdown), ('repelled_action', repelled),
        ('deathblow_action', deathblow), ('counter_action', counter), ('knockdown_damage', 30.0),
        ('posture_break_duration', player_break.get_play_length()),
        # TUNING_LOG, T9: a guard held through everything must break (Turtle lived 10 minutes on 12 per blow).
        ('posture_on_guard', 18.0), ('posture_on_guard_heavy', 32.0), ('guard_regen_multiplier', 1.0),
        # DECISIONS, D63: a swing is not a rest. Posture comes back only to a fighter who is not attacking.
        ('regen_while_attacking', False)):
    player.set_editor_property(key, value)
eal.save_asset(player.get_path_name(), False)

# =============================================================================================
# BOSS: GreatSword
# =============================================================================================
BOSS_SCALE = 1.2
HURT_RADIUS = 56.0  # the hurtbox's 42 cm and the trace's 14


def _segment_gap(p1, q1, p2, q2):
    """Distance between two segments, and the height on the second at which they are closest."""
    sub = lambda a, b: (a[0] - b[0], a[1] - b[1], a[2] - b[2])
    dot = lambda a, b: a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
    d1, d2, r = sub(q1, p1), sub(q2, p2), sub(p1, p2)
    a, e, f = dot(d1, d1), dot(d2, d2), dot(d2, r)
    c, b = dot(d1, r), dot(d1, d2)
    den = a * e - b * b
    u = min(max((b * f - c * e) / den, 0.0), 1.0) if den > 1e-9 else 0.0
    t = (b * u + f) / e if e > 1e-9 else 0.0
    if t < 0.0:
        t, u = 0.0, min(max(-c / a, 0.0), 1.0)
    elif t > 1.0:
        t, u = 1.0, min(max((b - c) / a, 0.0), 1.0)
    c1 = (p1[0] + d1[0] * u, p1[1] + d1[1] * u, p1[2] + d1[2] * u)
    c2 = (p2[0] + d2[0] * t, p2[1] + d2[1] * t, p2[2] + d2[2] * t)
    return dot(sub(c1, c2), sub(c1, c2)) ** 0.5, c2[2]


def blade_pass(seq, floor=3000.0, step=1.0 / 120.0):
    """Clip times at which the boss's blade goes through an opponent standing ahead of it, one (from, to,
    height) per swing: Scripts/Editor/MeasureReach.py. The damage window belongs here and not on the
    fastest moment of the tip: a two-handed swing is at its fastest after it has gone past the body, and
    a window put there touches nobody (Docs/DESIGN_GAP.md, cause 1). A blade carried or dragged through
    the same place slower than `floor` cm/s is not a blow."""
    n = int(seq.get_play_length() / step)
    frames = []
    for i in range(n + 1):
        pose = ape.get_anim_pose_at_time(seq, i * step, OPT)
        pts = []
        for socket in ('GreatSwordBase', 'GreatSwordTip'):
            bone, rel = SOCKETS[socket]
            v = ape.get_bone_pose(pose, bone, WORLD).transform_location(rel.translation)
            pts.append((v.x * BOSS_SCALE, v.y * BOSS_SCALE, v.z * BOSS_SCALE))
        frames.append((pts[0], pts[1], ape.get_bone_pose(pose, 'root', WORLD).translation.y * BOSS_SCALE))
    touched = {}
    for start_distance in (160.0, 220.0, 300.0):
        for i in range(1, n + 1):
            base, tip, root_y = frames[i]
            # The opponent stands where it stood; the bodies cannot overlap, so a boss that travels pushes it ahead.
            ahead = max(start_distance, root_y + 132.0)
            gap, height = _segment_gap(base, tip, (0.0, ahead, 0.0), (0.0, ahead, 192.0))
            speed = sum((frames[i][1][k] - frames[i - 1][1][k]) ** 2 for k in range(3)) ** 0.5 / step
            if gap < HURT_RADIUS and speed >= floor * 0.5:
                best = touched.get(i)
                touched[i] = (max(speed, best[0]) if best else speed, height)
    swings = []
    for i in sorted(touched):
        t = i * step
        if swings and t - swings[-1][1] < 0.05:
            swings[-1][1] = t
            swings[-1][2].append(touched[i])
        else:
            swings.append([t, t, [touched[i]]])
    return [(a, b, sum(h for _, h in pts) / len(pts)) for a, b, pts in swings if max(v for v, _ in pts) >= floor]


def boss_attack(name, clip_name, damage=0.0, windup_rate=1.0, **hit):
    """One clip of the pack, whole: a blow and its return to the stance, or (damage 0) a lead-in with no
    blow. The damage window is where the blade goes through the opponent. windup_rate slows (<1) the
    wind-up, within x1.25. Returns the action and the seconds the retiming added before the blow."""
    seq = clip(B + clip_name)
    length = seq.get_play_length()
    swings = blade_pass(seq) if damage > 0.0 else []
    assert damage <= 0.0 or swings, '%s: the blade of %s never goes through the opponent' % (name, clip_name)
    shift = 0.0
    knots = [(0.0, 0.0), (length, length)]
    if windup_rate != 1.0 and swings:
        first = swings[0][0]
        shift = first / windup_rate - first
        knots = [(0.0, 0.0), (first / windup_rate, first), (first / windup_rate + length - first, length)]
    contacts = []
    for a, b, _ in swings:
        # Open two frames before the blade reaches an opponent straight ahead (one standing off the line is
        # reached sooner), closed a frame after it has gone through; four frames at the least.
        opens = a + shift - 2.0 / 60.0
        contacts.append((opens, max(b + shift + 1.0 / 60.0, opens + ACTIVE)))
    if contacts:
        first_open, last_close = contacts[0][0], contacts[-1][1]
        windows = [(unreal.ANS_SuperArmor, 0.0, last_close, None),
                   (unreal.ANS_Tracking, 0.0, first_open - BOSS_LOCK, 540.0),
                   (unreal.ANS_Tracking, first_open - BOSS_LOCK, first_open, 60.0),
                   (unreal.ANS_Tracking, last_close, END, 90.0)]
        windows += [(unreal.ANS_HitWindow, a, b, None) for a, b in contacts]
        montage = make_montage(name, [(seq, knots)], windows, blend_in=0.15, blend_out=0.3)
        add_warp_window(montage, first_open - BOSS_LOCK)
        heavy = hit.get('heavy', False) or damage >= 25
        for a, b in contacts:
            add_sound(montage, (a + b) / 2 - 0.15, sound(SND['swing_heavy'] if heavy else SND['swing_overhead']), 1.0)
        eal.save_asset(montage.get_path_name(), False)
        report.append('%s: %s, blade through the body at %s s (height %s cm), %.2f s' % (
            name, clip_name, ', '.join('%.2f-%.2f' % (a + shift, b + shift) for a, b, _ in swings), ', '.join('%.0f' % h for _, _, h in swings), length + shift))
    else:
        # A lead-in: it tracks freely, is not flinched out of, and hands over to its release just before it ends.
        windows = [(unreal.ANS_SuperArmor, 0.0, END, None), (unreal.ANS_Tracking, 0.0, END, 540.0)]
        montage = make_montage(name, [(seq, knots)], windows, blend_in=0.15, blend_out=0.02)
        report.append('%s: %s, lead-in, %.2f s' % (name, clip_name, length))
    action = make_action(name, montage, 'State.Attacking', damage, **hit)
    # When the blade reaches an opponent straight ahead: the wind-up the player has to read (BossSeriesTests).
    action.set_editor_property('impact_time', swings[0][0] + shift if swings else 0.0)
    eal.save_asset(action.get_path_name(), False)
    return action, shift


PERILOUS = unreal.PerilousType
ATTACKS = globals().get('ATTACKS', {
    # name: (clip, damage, wind-up rate, hit settings). Heights and times are measured, see the report.
    'BossSlash': ('Attack01', 26.0, 1.0, {}),                    # diagonal, chest
    'BossLow': ('Attack02', 22.0, 1.0, {}),                      # flat, the second of the pack's first chain
    'BossOverhead': ('Attack03', 32.0, 1.0, {'heavy': True}),    # straight down
    'BossHigh': ('Attack04', 24.0, 1.0, {}),                     # flat at head height
    'BossDelayed': ('Attack05', 28.0, 1.0, {'heavy': True}),     # the same diagonal as BossQuick, held half a second longer
    'BossQuick': ('Attack06', 22.0, 1.0, {}),
    'BossRise': ('Attack08', 24.0, 1.0, {}),                     # out of the overhead
    # Perilous thrust: the point travels along the blade. Stepping into it is the counter; a deflect still works.
    'BossThrust': ('Attack11', 45.0, 1.0, {'heavy': True, 'can_guard': False, 'perilous_type': PERILOUS.THRUST}),
    # Perilous sweep: the dash and the flat cut at knee height, the lowest swing in the pack. Jumped.
    'BossSweep': ('SPAttack1', 45.0, 0.8, {'heavy': True, 'can_guard': False, 'can_deflect': False, 'perilous_type': PERILOUS.SWEEP}),
    # The pack's second cut out of the dash, at the waist: an ordinary blow.
    'BossFollow': ('SPAttack1_1', 26.0, 1.0, {}),
    # The charge and its two releases: let go at once it is a flat cut at head height, held it is the
    # perilous blow from above that no guard takes. Stepped out of.
    'BossRelease': ('FocusEnergy_R_Attack01', 28.0, 1.0, {'heavy': True}),
    'BossCrush': ('FocusEnergy_R_Attack02', 50.0, 1.0, {'heavy': True, 'can_guard': False, 'can_deflect': False, 'perilous_type': PERILOUS.CRUSH}),
})
LEAD_INS = globals().get('LEAD_INS', {'BossCharge': 'FocusEnergy_R_Start', 'BossChargeHold': 'FocusEnergy_R_Loop'})
# Where the pack's author leaves each clip for the next: the length of his own cut of it (Combo_*, SP_Combo_*).
CUTS = {'BossSlash': 'Combo_Attack01', 'BossLow': 'Combo_Attack02', 'BossOverhead': 'Combo_Attack03_2', 'BossHigh': 'Combo_Attack04',
        'BossDelayed': 'Combo_Attack05_1', 'BossQuick': 'Combo_Attack06_1', 'BossSweep': 'SP_Combo_1'}

A, SHIFT = {}, {}
for name, (clip_name, damage, rate, hit) in ATTACKS.items():
    A[name], SHIFT[name] = boss_attack(name, clip_name, damage, rate, **hit)
LEADS = {}
for name, clip_name in LEAD_INS.items():
    LEADS[name], _ = boss_attack(name, clip_name)
ALL = dict(A)
ALL.update(LEADS)


def cut_time(name):
    """Seconds into the attack at which the next one may take over."""
    if name in LEADS:
        return clip(B + LEAD_INS[name]).get_play_length() - 0.05
    return clip(B + CUTS[name]).get_play_length() + SHIFT[name]


def rule(action, lo, hi, weight=1.0, phase=0, opening=False, closer=False, breaker=False, delayed=False, angle=60.0, counter=False):
    r = unreal.BossAttackRule()
    for key, value in (('action', action), ('min_range', lo), ('max_range', hi), ('weight', weight), ('phase', phase), ('opening', opening),
                       ('closer', closer), ('guard_breaker', breaker), ('delayed', delayed), ('max_angle', angle), ('counter', counter)):
        r.set_editor_property(key, value)
    return r


def link(a, b, weight=1.0, phase=0, certain=False, chase=False, press=False):
    l = unreal.BossLink()
    for key, value in (('from_', ALL[a]), ('to', ALL[b]), ('at', cut_time(a)), ('weight', weight), ('phase', phase),
                       ('certain', certain), ('chase', chase), ('press', press)):
        l.set_editor_property(key, value)
    report.append('link %s -> %s at %.2f s' % (a, b, cut_time(a)))
    return l


# How a series may begin.
RULES = [
    rule(A['BossSlash'], 0, 420, 1.0, opening=True),
    rule(A['BossOverhead'], 0, 380, 0.8, opening=True, breaker=True, delayed=True),
    rule(A['BossHigh'], 0, 380, 1.0),
    rule(A['BossThrust'], 0, 600, 0.8, breaker=True, closer=True),
    rule(LEADS['BossCharge'], 0, 450, 0.9, breaker=True, delayed=True),
    # From any distance: up close the dash has nowhere to go and the cut comes at once (the bodies do not overlap).
    rule(A['BossSweep'], 0, 1000, 0.9, closer=True),
    # The answer to a blow turned away (DECISIONS, D61): always this cut, the quickest in the pack.
    rule(A['BossQuick'], 0, 420, 1.0, counter=True),
]
# How it may go on: the author's own joins (Scripts/Editor/MeasureReach.py's companion measure of the
# seams: 0 to 6 cm between the end of one cut and the first frame of the next).
LINKS = [
    link('BossSlash', 'BossLow'),
    link('BossLow', 'BossOverhead'),
    link('BossLow', 'BossThrust', 0.4, press=True),
    link('BossOverhead', 'BossRise', 0.5),
    link('BossHigh', 'BossQuick'),
    link('BossHigh', 'BossDelayed', 0.8, press=True),
    link('BossQuick', 'BossOverhead', 0.6),
    link('BossDelayed', 'BossOverhead', 0.5),
    link('BossCharge', 'BossRelease', 1.0, certain=True),
    link('BossCharge', 'BossChargeHold', 0.8, certain=True),
    link('BossChargeHold', 'BossCrush', 1.0, certain=True),
    link('BossChargeHold', 'BossRelease', 0.4, certain=True),
    link('BossSweep', 'BossFollow', 1.0, phase=2, chase=True),
    # The second phase: new ways out of the blows the first phase taught (RESEARCH, 18 and 35). The joins
    # are not the author's (17 to 34 cm between the poses), so they cross-fade like any attack out of the stance.
    link('BossSlash', 'BossQuick', 0.6, phase=2),
    link('BossSlash', 'BossDelayed', 0.5, phase=2, press=True),
    link('BossHigh', 'BossLow', 0.6, phase=2),
    link('BossQuick', 'BossCharge', 0.5, phase=2),
]

# Boss reactions, from its own pack.
boss_flinches = []
for suffix, side in (('Front', 'F'), ('Back', 'B'), ('Left', 'L'), ('Right', 'R')):
    seq = clip(B + 'Hit_' + side)
    boss_flinches.append(make_action('BossFlinch' + suffix, make_montage('BossFlinch' + suffix, [straight(seq)], [], 0.05, 0.25), 'State.Flinching'))
boss_flinches[0].set_editor_property('directional_variants', boss_flinches)
eal.save_asset(boss_flinches[0].get_path_name(), False)
boss_hit_react = plain_montage('BossHitReact', clip(B + 'Hit_F'), 1.0, 0.05, 0.25)
boss_repelled = make_action('BossRepelled', make_montage('BossRepelled', [straight(clip(B + 'Hit_F'))], [], 0.05, 0.25), 'State.Flinching')
defense_hit = clip(B + 'Defense_Hit')
boss_guard_hit = plain_montage('BossGuardHit', defense_hit, 1.0, 0.03, 0.15)
boss_deflect = plain_montage('BossDeflect', defense_hit, 1.25, 0.02, 0.15)
boss_break = plain_montage('BossGuardBreak', clip(B + 'Defense_Broken'), 1.0, 0.05, 0.25)
fall = [clip(B + n) for n in ('Falldown_F_Start', 'Falldown_F_Loop', 'Falldown_F_End')]
fall_pieces, at = [], 0.0
for seq in fall:
    fall_pieces.append(straight(seq, at=at))
    at = fall_pieces[-1][1][-1][0]
boss_life_lost = make_montage('BossLifeLost', fall_pieces, [], 0.1, 0.3)
# The leap back, whole: the pack's own dodge.
EVADE_WINDOWS = [(unreal.ANS_IFrames, 0.05, 0.45, None)]
boss_step_back = make_action('BossStepBack', make_montage('BossStepBack', [straight(clip(B + 'Dodge_B'))], EVADE_WINDOWS, 0.1, 0.2), 'State.Dodging')
boss_sidesteps = [make_action('BossStep' + side, make_montage('BossStep' + side, [straight(clip(B + 'Dodge_' + side[0]))], EVADE_WINDOWS, 0.1, 0.2), 'State.Dodging')
                  for side in ('Left', 'Right')]
boss_death = plain_montage('BossDeath', clip(B + 'Die_1'), 1.0, 0.1, 0.0)


def bdirs(prefix, suffix):
    d = unreal.DirectionalClips()
    d.set_editor_property('clips', [keep_if_planted(clip(B + prefix + o + suffix), BOSS_TRAVEL) for o in ('F', 'R', 'B', 'L')])
    return d


BOSS_TRAVEL = 0.87


boss_set = unreal.FighterAnimSet()
for key, value in (
        ('idle', clip(B + 'Idle')),
        ('run_loop', clip(B + 'Strafe_Run_F')), ('run_start', clip(B + 'Strafe_Run_F_Start')), ('run_stop', clip(B + 'Strafe_Run_F_End')),
        ('strafe_loop', eal.load_asset(CHARS + 'BS_Boss_Walk')), ('strafe_starts', bdirs('Strafe_Walk_', '_Start')), ('strafe_stops', bdirs('Strafe_Walk_', '_End')),
        ('guard_start', clip(B + 'Defense_Start')), ('guard_loop', clip(B + 'Defense_Loop')), ('guard_end', clip(B + 'Defense_End')),
        ('guard_move_loop', None), ('jump_start', clip(B + 'Jump_Start')), ('jump_loop', clip(B + 'Jump_Loop')), ('jump_land', clip(B + 'Jump_End')),
        ('guard_start_rate', 1.25), ('guard_blend_in', 0.05), ('blend_time', 0.2),
        # The pack's strafe walk carries the root 13% further than the feet step (MeasureFootSlide.py): D53.
        ('locomotion_travel_scale', BOSS_TRAVEL),
        ('guard_start_offset', first_motion(clip(B + 'Defense_Start'), 'GreatSwordTip'))):
    boss_set.set_editor_property(key, value)

boss = eal.load_asset('/Game/Duel/Data/DA_SwordBoss')
for key, value in (
        ('body_mesh', mesh), ('anim_class', unreal.load_object(None, ANIM_CLASS)), ('body_scale', 1.2),
        ('weapon_mesh', eal.load_asset('/Game/GreatSword/GreatSword/Weapon/GreatSword_01')), ('weapon_socket', 'GreatSwordGrip'), ('weapon_scale', 0.83),
        ('weapon_base_socket', 'GreatSwordBase'), ('weapon_mid_socket', 'GreatSwordMid'), ('weapon_tip_socket', 'GreatSwordTip'), ('weapon_trace_radius', 14.0),
        ('anim_set', boss_set),
        ('attack_set', list(A.values())), ('lead_ins', list(LEADS.values())), ('attack_rules', RULES), ('links', LINKS),
        ('step_back_action', boss_step_back), ('sidesteps', boss_sidesteps), ('phase_opener', A['BossThrust']),
        ('guard_hit_montage', boss_guard_hit), ('deflect_montage', boss_deflect), ('posture_break_montage', boss_break),
        ('death_montage', boss_death), ('life_lost_montage', boss_life_lost),
        # A blow that lands shows the pack's hit clip but locks nothing: the boss is not stun-locked by a
        # combo (Sekiro's bosses are not), its next attack cuts the clip short (DECISIONS, D52).
        ('flinch_action', None), ('hit_react_montage', boss_hit_react), ('knockdown_action', None), ('repelled_action', boss_repelled),
        ('posture_break_duration', boss_break.get_play_length() + 0.3),
        # TUNING_LOG, T9: 600 made a fight 2.5 minutes for the Perfect bot; the target is 3-5.
        ('max_health', 900.0),
        # DECISIONS, D63: posture as the rope both pull. Left alone for half a second the boss's bar runs down fast
        # (20 a second, times the health curve: 1.0 whole, 0.3 from half health down); a blade on its guard
        # every 0.4 s holds it. A blow the boss turns away costs the attacker 15.
        ('posture_regen_delay', 0.6), ('posture_regen_per_second', 16.0), ('attacker_posture_on_perfect_deflect', 15.0)):
    boss.set_editor_property(key, value)
eal.save_asset(boss.get_path_name(), False)

# The fixed series these single attacks replace (DECISIONS, D59).
for old in ('BossHeavy', 'BossCombo1', 'BossCombo3', 'BossCombo4', 'BossCloser', 'BossCombo5', 'BossCombo6', 'BossWhirlwind'):
    for variant in (old, old + 'P2'):
        for prefix in ('DA_', 'AM_'):
            if eal.does_asset_exist('%s/%s%s' % (OUT, prefix, variant)):
                eal.delete_asset('%s/%s%s' % (OUT, prefix, variant))
for stale in ('BossOverheadP2', 'BossSweepP2', 'BossThrustP2'):
    if eal.does_asset_exist('%s/DA_%s' % (OUT, stale)):
        eal.delete_asset('%s/DA_%s' % (OUT, stale))

# ----- Footsteps: on every locomotion clip of both packs, where a foot comes down and stops.
def plants(seq):
    found = []
    n = int(seq.get_play_length() * 60)
    for foot in ('foot_l', 'foot_r'):
        hs = [ape.get_bone_pose(ape.get_anim_pose_at_time(seq, i / 60.0, OPT), foot, WORLD).translation.z for i in range(n + 1)]
        low = min(hs)
        for i in range(1, n):
            # The ankle comes down to within 2.5 cm of its lowest: the heel strikes.
            if hs[i] <= low + 2.5 < hs[i - 1]:
                found.append(i / 60.0)
    return sorted(found)


def locomotion_clips(anim_set):
    clips = set()
    for key in ('run_loop', 'run_start', 'run_stop', 'jump_land'):
        seq = anim_set.get_editor_property(key)
        if isinstance(seq, unreal.AnimSequence):
            clips.add(seq)
    for key in ('strafe_starts', 'strafe_stops', 'guard_move_starts', 'guard_move_stops'):
        for seq in anim_set.get_editor_property(key).get_editor_property('clips'):
            if seq:
                clips.add(seq)
    for key in ('strafe_loop', 'guard_move_loop'):
        space = anim_set.get_editor_property(key)
        if space:
            for sample in space.get_editor_property('sample_data'):
                clips.add(sample.get_editor_property('animation'))
    return clips


steps_sounds = [sound(x) for x in SND['step']]
step_count = 0
for anim_set, volume in ((player_set, 0.35), (boss_set, 0.55)):
    for seq in locomotion_clips(anim_set):
        if 'Steps' in [str(t) for t in al.get_animation_notify_track_names(seq)]:
            al.remove_animation_notify_track(seq, 'Steps')
        for k, t in enumerate(plants(seq)):
            add_sound(seq, t, steps_sounds[k % len(steps_sounds)], volume, track='Steps')
            step_count += 1
        eal.save_asset(seq.get_path_name(), False)
report.append('footsteps placed: %d' % step_count)

# ----- Outcome sounds, the perilous signal, the heal (Docs/SOUND_LIST.md).
RS = '/Game/RealisticSwordSoundEffects/Cues/'
FS = '/Game/FreeSampler/Audio/'
FV = '/Game/FreeGameSoundsVol1/SFX/'
OUTCOME = unreal.HitOutcome
OUTCOME_SOUNDS = {
    OUTCOME.PERFECT_DEFLECT: RS + 'Sword_Attack/Sword_Attack_1_Cue',
    OUTCOME.LATE_DEFLECT: RS + 'Sword_Attack/Sword_Attack_Short_1_Cue',
    OUTCOME.GUARD: FS + 'sword-clash',
    OUTCOME.HIT: FS + 'mace-impact',
}
glow_path = '/Game/Duel/Materials/M_PerilousGlow'
if not eal.does_asset_exist(glow_path):
    mel = unreal.MaterialEditingLibrary
    glow = tools.create_asset('M_PerilousGlow', '/Game/Duel/Materials', unreal.Material, unreal.MaterialFactoryNew())
    glow.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    glow.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    colour = mel.create_material_expression(glow, unreal.MaterialExpressionConstant3Vector, -400, 0)
    colour.set_editor_property('constant', unreal.LinearColor(8.0, 0.25, 0.1, 1.0))
    fresnel = mel.create_material_expression(glow, unreal.MaterialExpressionFresnel, -400, 200)
    mul = mel.create_material_expression(glow, unreal.MaterialExpressionMultiply, -150, 100)
    add = mel.create_material_expression(glow, unreal.MaterialExpressionAdd, -300, 300)
    base = mel.create_material_expression(glow, unreal.MaterialExpressionConstant, -450, 400)
    base.set_editor_property('r', 0.35)
    mel.connect_material_expressions(fresnel, '', add, 'A')
    mel.connect_material_expressions(base, '', add, 'B')
    mel.connect_material_expressions(colour, '', mul, 'A')
    mel.connect_material_expressions(add, '', mul, 'B')
    mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(glow)
    eal.save_asset(glow_path, False)
for data in (player, boss):
    feedback = data.get_editor_property('feedback')
    for outcome, path in OUTCOME_SOUNDS.items():
        if outcome in feedback:
            entry = feedback[outcome]
            entry.set_editor_property('sound', sound(path))
            feedback[outcome] = entry
    data.set_editor_property('feedback', feedback)
    broken = data.get_editor_property('posture_break_feedback')
    broken.set_editor_property('sound', sound(FV + 'Forge_Hammer_On_Anvil_Heavy/Forge_Hammer_On_Anvil_Heavy_01'))
    data.set_editor_property('posture_break_feedback', broken)
    finish = data.get_editor_property('deathblow_feedback')
    finish.set_editor_property('sound', sound(FV + 'Gore_Bone_Crack/Gore_Bone_Crack_01'))
    data.set_editor_property('deathblow_feedback', finish)
boss.set_editor_property('perilous_sound', sound(FS + 'church-bell-toll'))
boss.set_editor_property('perilous_overlay', eal.load_asset(glow_path))
player.set_editor_property('heal_sound', sound(FS + 'powerup-activate'))
player.set_editor_property('heal_effect', eal.load_asset('/Game/Sparks_Embers/Niagara/NS_Embers01'))
for data in (player, boss):
    eal.save_asset(data.get_path_name(), False)

# The base layer takes root motion from everything (DECISIONS, D46): a clip that stands still has to
# say so, or the capsule keeps whatever speed it had (a landing would slide).
for anim_set in (player_set, boss_set):
    for key in ('idle', 'run_loop', 'run_start', 'run_stop', 'guard_start', 'guard_loop', 'guard_end', 'jump_start', 'jump_loop', 'jump_land'):
        seq = anim_set.get_editor_property(key)
        if isinstance(seq, unreal.AnimSequence) and not seq.get_editor_property('enable_root_motion'):
            seq.set_editor_property('enable_root_motion', True)
            seq.set_editor_property('force_root_lock', False)
            eal.save_asset(seq.get_path_name(), False)

result = '\n'.join(report)
