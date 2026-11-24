"""Builds the action assets, pose montages and fighter data for the player and the boss.

Both fighters are the UE5 Manny. Run inside the editor (Python console, MCP or the pythonscript
commandlet) after RetargetClips.py, BuildManny.py and BuildAnimBlueprint.py:
    exec(open(r'<repo>/Scripts/Editor/BuildActions.py', encoding='utf-8').read())

Hand tuning is safe. The script only ever ADDS what is missing:
  - a window (notify) that already exists on a montage is left exactly where it is, whatever
    the numbers below say; windows are matched by kind (class plus cancel tag) in timeline order;
  - an action asset that already exists keeps its play rate, start and end times.
To throw hand edits away and regenerate from the numbers below, list the action in REBUILD,
e.g. REBUILD = {'Attack1'} or REBUILD = {'*'} for everything, in the namespace you exec with.

Every timing here is in REAL seconds. How a sword attack is put together:
  - the clips come from the GDH pack with root motion: the body travels because the clip's
    root does, never because code pushes the capsule;
  - an attack is two clips in one montage, the strike and its return to the stance;
  - the wind-up of the strike clip is never cut. It plays at most WINDUP_SPEEDUP times faster
    than authored (REFERENCE_SPEC, F: anticipation may be slowed, not removed);
  - the 4-frame damage window sits on the fastest moment of the sword tip, measured from the clip.
The rates are baked into the montage (UMontageRetime.SetPieces), so montage time is real time.
"""
import unreal

eal = unreal.EditorAssetLibrary
al = unreal.AnimationLibrary
ape = unreal.AnimPoseExtensions
ml = unreal.MathLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

CLIPS = '/Game/Duel/Animations/'
MANNY = '/Game/Characters/Mannequins/'
MANNY_ANIMS = MANNY + 'Anims/'
BODY = MANNY + 'Meshes/SKM_Manny_Simple'
SWORD = '/Game/GDHAnimSample/Demo/StaticMesh/SM_Sword'
ANIM_CLASS = '/Game/Duel/Characters/ABP_Fighter.ABP_Fighter_C'
OUT = '/Game/Duel/Actions'
BLEND_OUT = 0.1
# Clip kept after the end of an action so the blend-out has something to play (real seconds).
TAIL = BLEND_OUT + 0.02
END = 99.0  # "until the end of the action"
ACTIVE = 4 / 60.0
WINDUP_SPEEDUP = 1.25
ARC_RATE = 1.1
# Free turning stops this long before the damage window opens (REFERENCE_SPEC, H).
ROTATION_LOCK = 0.12
REBUILD = globals().get('REBUILD', set())
report = []

body = eal.load_asset(BODY)
SOCKETS = {}
for i in range(body.num_sockets()):
    s = body.get_socket_by_index(i)
    SOCKETS[str(s.get_editor_property('socket_name'))] = s.get_editor_property('relative_location')


def tag(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="%s")' % name)
    return t


def rebuild(name):
    return '*' in REBUILD or name in REBUILD


def load_or_create(path, asset_class, factory):
    """Returns (asset, created). Existing assets are reused: other assets reference them."""
    if eal.does_asset_exist(path):
        return eal.load_asset(path), False
    folder, name = path.rsplit('/', 1)
    return tools.create_asset(name, folder, asset_class, factory), True


def measure_swing(sequence, blade, share=0.25):
    """Clip times (from, to, fastest) of the swing: the stretch around the fastest moment of the
    sword tip where the tip keeps at least `share` of that top speed. The tip is the blade's
    tip socket on the right hand, taken relative to the root so that travel does not count."""
    options = unreal.AnimPoseEvaluationOptions()
    step = 1.0 / 120.0
    count = int(sequence.get_play_length() / step)
    points = []
    for i in range(count + 1):
        pose = ape.get_anim_pose_at_time(sequence, i * step, options)
        hand = ape.get_bone_pose(pose, 'hand_r', unreal.AnimPoseSpaces.WORLD)
        root = ape.get_bone_pose(pose, 'root', unreal.AnimPoseSpaces.WORLD).translation
        points.append(ml.transform_location(hand, SOCKETS[blade + 'Tip']) - root)
    speeds = [(points[i + 1] - points[i]).length() / step for i in range(count)]
    peak = max(range(count), key=lambda i: speeds[i])
    first = last = peak
    while first > 0 and speeds[first - 1] >= speeds[peak] * share:
        first -= 1
    while last < count - 1 and speeds[last + 1] >= speeds[peak] * share:
        last += 1
    return first * step, (last + 1) * step, (peak + 0.5) * step


class Timing:
    """Maps real seconds since the action started to montage time, for a clip played at one rate."""

    def __init__(self, real_total, clip_start, clip_end):
        self.real_total, self.clip_start, self.clip_end = real_total, clip_start, clip_end
        self.rate = (clip_end - clip_start) / real_total

    def clip_time(self, real):
        return self.clip_start + min(real, self.real_total) * self.rate


def window_key(notify_class, cancel):
    return notify_class.static_class().get_name() + (':' + cancel if cancel else '')


def existing_windows(montage):
    """key -> [(start, end), ...] in timeline order, for every combat notify already on the montage."""
    found = {}
    for event in al.get_animation_notify_events(montage):
        start = al.get_anim_notify_event_trigger_time(event)
        state = event.get_editor_property('notify_state_class')
        if state:
            key = state.get_class().get_name()
            if isinstance(state, unreal.ANS_CancelWindow):
                key += ':' + state.get_editor_property('cancel_into').export_text().split('"')[1].replace('Window.Cancel.', '')
            found.setdefault(key, []).append((start, start + al.get_anim_notify_event_duration(event)))
    for spans in found.values():
        spans.sort()
    return found


def make_montage(name, sequence, timing, windows, pieces=None, blend_out=BLEND_OUT):
    """windows: (notify class, start s, end s, cancel tag or tracking rate or None), in real seconds.
    pieces: [(clip, [(real s, clip s), ...]), ...] for a montage retimed piece by piece and
    possibly made of several clips; the timing passed with them maps real time to itself."""
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', sequence)
    factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
    montage, created = load_or_create('%s/AM_%s' % (OUT, name), unreal.AnimMontage, factory)

    if created or rebuild(name):
        al.remove_all_animation_notify_tracks(montage)
        for prop, seconds in (('blend_in', 0.05), ('blend_out', blend_out)):
            blend = montage.get_editor_property(prop)
            blend.set_editor_property('blend_time', seconds)
            montage.set_editor_property(prop, blend)
        for index, (piece_clip, knots) in enumerate(pieces or []):
            unreal.MontageRetime.set_pieces(montage, piece_clip, [unreal.Vector2D(real, at) for real, at in knots], index > 0)

    present = existing_windows(montage)
    tracks = [str(t) for t in al.get_animation_notify_track_names(montage)]

    def track(label):
        if label not in tracks:
            al.add_animation_notify_track(montage, label)
            tracks.append(label)
        return label

    # A montage may hold several windows of one kind (guard cancel in startup and again in
    # recovery). They are matched in timeline order: the first wanted one against the first
    # existing one, and so on. Only the ones beyond what the montage already has are added.
    wanted = sorted(((window_key(c, extra if isinstance(extra, str) else None), timing.clip_time(start), timing.clip_time(end), c, extra) for c, start, end, extra in windows), key=lambda w: (w[0], w[1]))
    used = {}
    for key, clip_from, clip_to, notify_class, extra in wanted:
        ordinal = used.get(key, 0)
        used[key] = ordinal + 1
        kept = present.get(key, [])
        if ordinal < len(kept):
            kept_from, kept_to = kept[ordinal]
            if abs(kept_from - clip_from) > 0.002 or abs(kept_to - clip_to) > 0.002:
                report.append('%s: kept hand-placed %s at %.3f..%.3f (numbers say %.3f..%.3f)' % (name, key, kept_from, kept_to, clip_from, clip_to))
            continue
        if clip_to <= clip_from:
            continue
        state = al.add_animation_notify_state_event(montage, track('%s_%d' % (key.replace(':', '_'), ordinal)), clip_from, clip_to - clip_from, notify_class)
        if isinstance(extra, str):
            state.set_editor_property('cancel_into', tag('Window.Cancel.' + extra))
        elif extra is not None:
            state.set_editor_property('rate', extra)

    eal.save_asset(montage.get_path_name())
    return montage


def make_action(name, montage, timing, state_tag, damage=0.0):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.ActionData)
    action, created = load_or_create('%s/DA_%s' % (OUT, name), unreal.ActionData, factory)
    if created or rebuild(name):
        action.set_editor_property('play_rate', timing.rate)
        action.set_editor_property('montage_start_time', timing.clip_start)
        action.set_editor_property('montage_end_time', timing.clip_end)
        action.set_editor_property('root_motion_scale', 1.0)
        hit = action.get_editor_property('hit')
        hit.set_editor_property('attack_id', name)
        hit.set_editor_property('damage', damage)
        action.set_editor_property('hit', hit)
    else:
        report.append('%s: kept existing action settings (play rate %.2f)' % (name, action.get_editor_property('play_rate')))
    action.set_editor_property('montage', montage)
    action.set_editor_property('state_tag', tag(state_tag))
    return action


def set_slot(montage, slot):
    tracks = montage.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    track.set_editor_property('slot_name', slot)
    tracks[0] = track
    montage.set_editor_property('slot_anim_tracks', tracks)


def plain_montage(name, sequence, blend_in=0.1):
    """A montage with no windows, for reactions that are not actions."""
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', sequence)
    factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
    montage, created = load_or_create('%s/AM_%s' % (OUT, name), unreal.AnimMontage, factory)
    for prop, seconds in (('blend_in', blend_in), ('blend_out', 0.1)):
        blend = montage.get_editor_property(prop)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(prop, blend)
    eal.save_asset(montage.get_path_name(), False)
    return montage


def pose_montage(name, sequence, at, blend_in):
    """One frame of a clip held on the upper body (from spine_01 up): a stance or a guard.
    The legs keep playing locomotion underneath. Enforced on every run: the pose and how fast
    it comes up are part of how responsive the guard is, not hand tuning."""
    montage = plain_montage(name, sequence, blend_in)
    unreal.MontageRetime.set_pieces(montage, sequence, [unreal.Vector2D(0.0, at), unreal.Vector2D(0.25, at + 0.005)], False)
    set_slot(montage, 'UpperBody')
    eal.save_asset(montage.get_path_name(), False)
    return montage


def add_warp_window(montage, start, end):
    """Marks the stretch of the wind-up in which Motion Warping may close the distance to the
    target (ADuelFighter::AimAttack sets the target). Left alone if the montage already has one."""
    for event in al.get_animation_notify_events(montage):
        if isinstance(event.get_editor_property('notify_state_class'), unreal.AnimNotifyState_MotionWarping):
            return
    if end <= start:
        return
    if 'Warp' not in [str(t) for t in al.get_animation_notify_track_names(montage)]:
        al.add_animation_notify_track(montage, 'Warp')
    state = al.add_animation_notify_state_event(montage, 'Warp', start, end - start, unreal.AnimNotifyState_MotionWarping)
    modifier = unreal.new_object(unreal.RootMotionModifier_SkewWarp, outer=state)
    modifier.set_editor_property('warp_target_name', 'AttackTarget')
    modifier.set_editor_property('ignore_z_axis', True)
    # Turning is the tracking windows' job; the warp only moves.
    modifier.set_editor_property('warp_rotation', False)
    state.set_editor_property('root_motion_modifier', modifier)
    eal.save_asset(montage.get_path_name(), False)


def attack_windows(hit_from, hit_to, total):
    return [
        (unreal.ANS_HitWindow, hit_from, hit_to, None),
        # Cancel table, section 6: guard and dodge at once in startup and in recovery, never on active frames.
        (unreal.ANS_CancelWindow, 0.0, hit_from, 'Guard'),
        (unreal.ANS_CancelWindow, hit_to, END, 'Guard'),
        (unreal.ANS_CancelWindow, 0.0, hit_from, 'Dodge'),
        (unreal.ANS_CancelWindow, hit_to, END, 'Dodge'),
        (unreal.ANS_CancelWindow, hit_to, END, 'Jump'),
        (unreal.ANS_CancelWindow, hit_to + (total - hit_to) * 0.5, END, 'Heal'),
        # The buffer gate covers the active frames and the recovery; the combo window empties it.
        (unreal.ANS_BufferOpen, hit_from, END, None),
        (unreal.ANS_ComboWindow, hit_to + 0.08, END, None),
        # Turning (REFERENCE_SPEC, H): free in the wind-up, slow from the rotation lock to the
        # end of the damage window, none in the recovery (no window means no turning).
        (unreal.ANS_Tracking, 0.0, hit_from - ROTATION_LOCK, 720.0),
        (unreal.ANS_Tracking, hit_from - ROTATION_LOCK, hit_to, 90.0),
    ]


def sword_attack(name, stage, back, blade, damage):
    """One strike clip and its return clip as one action. Returns (action, timings for the report)."""
    stage_length, back_length = stage.get_play_length(), back.get_play_length()
    swing_from, swing_to, fastest = measure_swing(stage, blade)
    windup = swing_from / WINDUP_SPEEDUP
    stage_end = windup + (stage_length - swing_from) / ARC_RATE
    strike = windup + (fastest - swing_from) / ARC_RATE
    hit_from, hit_to = strike - ACTIVE * 0.5, strike + ACTIVE * 0.5
    total = stage_end + back_length
    timing = Timing(total, 0.0, total)  # the rates are in the montage: its time is real time
    pieces = [(stage, [(0.0, 0.0), (windup, swing_from), (stage_end, stage_length)]), (back, [(stage_end, 0.0), (total, back_length)])]
    montage = make_montage(name, stage, timing, attack_windows(hit_from, hit_to, total), pieces, blend_out=0.15)
    add_warp_window(montage, 0.0, hit_from - ROTATION_LOCK)
    action = make_action(name, montage, timing, 'State.Attacking', damage)
    report.append('%s: wind-up %.3f s (clip %.3f), damage window %.3f..%.3f s, strike clip ends %.3f, action %.3f s' % (name, windup, swing_from, hit_from, hit_to, stage_end, total))
    return action


def clip(path):
    sequence = eal.load_asset(path)
    assert sequence, 'missing clip %s: run RetargetClips.py' % path
    return sequence


# ----- Player: three strikes of the one-handed combo.
attacks = [sword_attack('Attack%d' % n, clip(CLIPS + 'Player/Attack_Stage%d' % n), clip(CLIPS + 'Player/Attack_Stage%d_Back' % n), 'Weapon', 20.0) for n in (1, 2, 3)]
attacks[0].set_editor_property('combo_next', attacks[1])
attacks[1].set_editor_property('combo_next', attacks[2])

# ----- Step, section 2.5: 0.45 s, 300 cm, i-frames on frames 2 to 10. The travel is root
# motion written into the evade clips by BuildManny.py.
STEP_SECONDS = 0.45
STEP_WINDOWS = [
    (unreal.ANS_IFrames, 2 / 60.0, 10 / 60.0, None),
    (unreal.ANS_BufferOpen, 0.05, END, None),
    (unreal.ANS_CancelWindow, 0.20, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.30, END, 'Attack'),
    (unreal.ANS_CancelWindow, 0.35, END, 'Dodge'),
]
steps = []
for suffix in ('Fwd', 'Bwd', 'Left', 'Right'):
    sequence = clip(CLIPS + 'Player/Evade_' + suffix)
    # The whole clip, less what is left to play under the blend-out once the step is over.
    timing = Timing(STEP_SECONDS, 0.0, sequence.get_play_length() * STEP_SECONDS / (STEP_SECONDS + TAIL))
    steps.append(make_action('Step' + suffix, make_montage('Step' + suffix, sequence, timing, STEP_WINDOWS), timing, 'State.Dodging'))
steps[0].set_editor_property('directional_variants', steps)

# ----- Reactions to being hit, section 4. These are actions: they lock input.
# Flinch 0.35 s; guard may cancel it after 0.15 s, a step after 0.25 s (cancel table, section 6).
FLINCH_WINDOWS = [
    (unreal.ANS_CancelWindow, 0.15, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.25, END, 'Dodge'),
]
# Hit from the front, back, left, right. The template has no side reactions: two more frontal ones stand in.
flinches = []
for suffix, name in (('Front', 'MM_HitReact_Front_Lgt_01'), ('Back', 'MM_HitReact_Back_Med_01'), ('Left', 'MM_HitReact_Front_Lgt_02'), ('Right', 'MM_HitReact_Front_Lgt_03')):
    timing = Timing(0.35, 0.0, 0.5)
    flinches.append(make_action('Flinch' + suffix, make_montage('Flinch' + suffix, clip(MANNY_ANIMS + 'Rifle/HitReact/' + name), timing, FLINCH_WINDOWS), timing, 'State.Flinching'))
flinches[0].set_editor_property('directional_variants', flinches)

# Knockdown 1.2 s with i-frames while getting up. No knockdown clip: Greystone's stun stands in.
stun = clip(CLIPS + 'Shared/Stun_Start')
knockdown_timing = Timing(1.2, 0.0, 1.6)
knockdown = make_action('Knockdown', make_montage('Knockdown', stun, knockdown_timing, [(unreal.ANS_IFrames, 0.8, END, None)]), knockdown_timing, 'State.Flinching')

# ----- Deathblow, section 2.8. No finisher clip: the first strike, slowed, stands in. The whole
# action is invulnerable (its state tag) and has no cancel windows: input is locked.
first_strike = clip(CLIPS + 'Player/Attack_Stage1')
deathblow_timing = Timing(1.0, 0.0, first_strike.get_play_length())
deathblow = make_action('Deathblow', make_montage('Deathblow', first_strike, deathblow_timing, []), deathblow_timing, 'State.Invulnerable')

# ----- Heal, section 2.9: 0.9 s with no cancel windows, 40% of health when it ends.
# No drinking clip: the first 0.9 s of Greystone's recall stand in. The buffer opens for the
# last quarter second so a press made just before the end is not lost.
heal_timing = Timing(0.9, 0.0, 0.9)
heal = make_action('Heal', make_montage('Heal', clip(CLIPS + 'Shared/Recall'), heal_timing, [(unreal.ANS_BufferOpen, 0.65, END, None)]), heal_timing, 'State.Healing')
heal.set_editor_property('heal_fraction', 0.4)

# ----- Thrown back, REFERENCE_SPEC C: 0.5 s after the last blow of a series is deflected. No
# clip of its own: the heaviest frontal hit reaction of the template plays under the procedural
# recoil and the slide back (UDuelReactionComponent::PlayRepelled). No cancel windows.
repelled_timing = Timing(0.5, 0.0, 0.7)
repelled = make_action('Repelled', make_montage('Repelled', clip(MANNY_ANIMS + 'Rifle/HitReact/MM_HitReact_Front_Hvy_01'), repelled_timing, []), repelled_timing, 'State.Flinching')

for action in attacks + steps + flinches + [knockdown, deathblow, heal, repelled]:
    eal.save_asset(action.get_path_name())


def reaction_bones(pairs):
    bones = []
    for name, weight in pairs:
        bone = unreal.ReactionBone()
        bone.set_editor_property('bone', name)
        bone.set_editor_property('weight', weight)
        bones.append(bone)
    return bones

# ----- Boss posture regeneration by health, section 3: 1.0 above 75%, 0.6 down to 50%, 0.3 below.
CURVE = '/Game/Duel/Data/C_BossPostureRegen'
curve, curve_created = load_or_create(CURVE, unreal.CurveFloat, unreal.CurveFloatFactory())
if curve_created:
    rich = curve.get_editor_property('float_curve')
    for key_time, key_value in ((0.0, 0.3), (0.5, 0.3), (0.501, 0.6), (0.75, 0.6), (0.751, 1.0), (1.0, 1.0)):
        rich.add_key(key_time, key_value)
    curve.set_editor_property('float_curve', rich)
    eal.save_asset(CURVE)

# ----- Player data.
player = eal.load_asset('/Game/Duel/Data/DA_Player')
player.set_editor_property('body_mesh', body)
player.set_editor_property('anim_class', unreal.load_object(None, ANIM_CLASS))
player.set_editor_property('weapon_mesh', eal.load_asset(SWORD))
player.set_editor_property('weapon_socket', 'Weapon')
player.set_editor_property('weapon_base_socket', 'WeaponBase')
player.set_editor_property('weapon_mid_socket', 'WeaponMid')
player.set_editor_property('weapon_tip_socket', 'WeaponTip')
player.set_editor_property('actions', {unreal.ActionInput.ATTACK: attacks[0], unreal.ActionInput.DODGE: steps[0], unreal.ActionInput.HEAL: heal})
# Stance: the first frame of the first strike, so the combo starts from the pose it was authored from.
player.set_editor_property('stance_montage', pose_montage('Stance', first_strike, 0.0, 0.2))
# Guard: a frame of the third strike where the blade lies across the body, tip up and to the
# left. Blend-in 0.05 s: section 2.4, no lag.
player.set_editor_property('guard_montage', pose_montage('GuardPose', clip(CLIPS + 'Player/Attack_Stage3_Back'), 0.25, 0.05))
# A successful deflect is shown by the procedural flick over the guard pose, not by a clip.
player.set_editor_property('deflect_montage', None)
player.set_editor_property('hit_react_montage', None)  # replaced by the flinch action
player.set_editor_property('posture_break_montage', plain_montage('GuardBreak', stun))
player.set_editor_property('jump_start_montage', plain_montage('JumpStart', clip(MANNY_ANIMS + 'Unarmed/Jump/MM_Jump')))
player.set_editor_property('jump_land_montage', plain_montage('JumpLand', clip(MANNY_ANIMS + 'Unarmed/Jump/MM_Land')))
player.set_editor_property('flinch_action', flinches[0])
player.set_editor_property('knockdown_action', knockdown)
player.set_editor_property('deathblow_action', deathblow)
player.set_editor_property('repelled_action', repelled)
# One-handed: the flick and the recoil run down the sword arm, with a little of the torso.
player.set_editor_property('reaction_bones', reaction_bones((('spine_03', 0.15), ('upperarm_r', 0.5), ('lowerarm_r', 0.3), ('hand_r', 0.2))))
player.set_editor_property('blade_meet_bone', 'upperarm_r')
# Retuned on the sword boss (TUNING_LOG, T8). The cube's 22 and 45 broke a guard in two series.
player.set_editor_property('posture_on_guard', 12.0)
player.set_editor_property('posture_on_guard_heavy', 25.0)

# ----- The sword boss: the same Manny, 1.2 times the size, its own colour, a two-handed sword.
factory = unreal.DataAssetFactory()
factory.set_editor_property('data_asset_class', unreal.CombatantData)
sword_boss, _ = load_or_create('/Game/Duel/Data/DA_SwordBoss', unreal.CombatantData, factory)
boss_materials = []
for index, slot in enumerate(body.get_editor_property('materials')):
    parent = slot.get_editor_property('material_interface')
    instance, created = load_or_create('/Game/Duel/Characters/MI_Boss_%02d' % index, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if created:
        unreal.MaterialEditingLibrary.set_material_instance_parent(instance, parent)
        names = [str(n) for n in unreal.MaterialEditingLibrary.get_vector_parameter_names(parent)]
        report.append('boss material %d: parent %s, colour parameters %s' % (index, parent.get_name(), names))
        for parameter in names:
            if 'tint' in parameter.lower() or 'color' in parameter.lower() or 'colour' in parameter.lower():
                unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(instance, parameter, unreal.LinearColor(0.35, 0.03, 0.02, 1.0))
        eal.save_asset(instance.get_path_name())
    boss_materials.append(instance)
boss_stage = clip(CLIPS + 'Boss/Boss_Stage1')
sword_boss.set_editor_property('body_mesh', body)
sword_boss.set_editor_property('anim_class', unreal.load_object(None, ANIM_CLASS))
sword_boss.set_editor_property('body_materials', boss_materials)
sword_boss.set_editor_property('body_scale', 1.2)
sword_boss.set_editor_property('weapon_mesh', eal.load_asset(SWORD))
sword_boss.set_editor_property('weapon_socket', 'Weapon2H')
sword_boss.set_editor_property('weapon_scale', 1.26)
sword_boss.set_editor_property('weapon_base_socket', 'Weapon2HBase')
sword_boss.set_editor_property('weapon_mid_socket', 'Weapon2HMid')
sword_boss.set_editor_property('weapon_tip_socket', 'Weapon2HTip')
sword_boss.set_editor_property('stance_montage', pose_montage('BossStance', boss_stage, 0.0, 0.2))
# Guard: the frame of the return clip where the two-handed sword stands upright before the chest.
sword_boss.set_editor_property('guard_montage', pose_montage('BossGuardPose', clip(CLIPS + 'Boss/Boss_Stage1_Back'), 0.217, 0.05))
sword_boss.set_editor_property('posture_break_montage', plain_montage('GuardBreak', stun))
sword_boss.set_editor_property('max_health', 600.0)
sword_boss.set_editor_property('repelled_action', repelled)
# Two-handed: both hands are on the grip, so the arms and the sword turn as one from the upper spine.
# The lever from the spine to the sword tip is 1.6 m: 0.65 of the recoil's 15 degrees throws the tip 27 cm (REFERENCE_SPEC, C: 15-30).
sword_boss.set_editor_property('reaction_bones', reaction_bones((('spine_03', 0.65),)))
sword_boss.set_editor_property('blade_meet_bone', 'spine_03')
# A torso does not bow to a blow: past this the attacker's blade is brought onto the block instead.
sword_boss.set_editor_property('blade_meet_max_degrees', 25.0)
# A blow into the boss's block bounces off (REFERENCE_SPEC, E).
sword_boss.set_editor_property('guard_bounces_blades', True)

# ----- A1, the boss's two-blow series (REFERENCE_SPEC, F). Two GDH clips in one montage: the
# rising slash of Stage1, then the first cut of Stage2, which starts from the pose Stage1 ends
# in. The clip times below were read off the sword tip (Scripts: tip ahead of the body = the
# blade is crossing the front). The rest of Stage2 is the overhead smash, kept for A2.
BOSS_WINDUP_RATE = 1.15   # the wind-up is never cut; 0.77 s to contact as authored, 0.69 s at this rate
S1_LENGTH = boss_stage.get_play_length()
S1_SWING = 0.63           # Stage1: the slash starts
S1_HIT = (0.70, 0.785)    # Stage1: blade in front of the body
S2_HIT = (0.20, 0.285)    # Stage2: blade in front of the body
S2_CUT_END = 0.40         # Stage2: the cut has run out, sword low at the side
# The recovery: the last 2 frames of the cut's follow-through stretched over RECOVERY seconds.
# The boss stands open with the sword down, which is the player's turn (REFERENCE_SPEC, E).
S2_HOLD_TO = 0.43
BOSS_RECOVERY = 0.45
BOSS_LOCK = 0.15          # CombatDesign 9.3: tracking drops this long before the active frames
boss_stage2 = clip(CLIPS + 'Boss/Boss_Stage2')
a1_windup = S1_SWING / BOSS_WINDUP_RATE
a1_s1_end = a1_windup + S1_LENGTH - S1_SWING
a1_hit1 = (a1_windup + S1_HIT[0] - S1_SWING, a1_windup + S1_HIT[1] - S1_SWING)
a1_hit2 = (a1_s1_end + S2_HIT[0], a1_s1_end + S2_HIT[1])
a1_cut_end = a1_s1_end + S2_CUT_END
a1_total = a1_cut_end + BOSS_RECOVERY
a1_timing = Timing(a1_total, 0.0, a1_total)
a1_windows = [
    (unreal.ANS_HitWindow, a1_hit1[0], a1_hit1[1], None),
    (unreal.ANS_HitWindow, a1_hit2[0], a1_hit2[1], None),
    # The player's light hits never interrupt the series (section 4); the recovery is open.
    (unreal.ANS_SuperArmor, 0.0, a1_hit2[1], None),
    # CombatDesign 9.3: 540 in the wind-up, 60 just before a blow and between blows, 0 on
    # active frames, 90 in the recovery.
    (unreal.ANS_Tracking, 0.0, a1_hit1[0] - BOSS_LOCK, 540.0),
    (unreal.ANS_Tracking, a1_hit1[0] - BOSS_LOCK, a1_hit1[0], 60.0),
    (unreal.ANS_Tracking, a1_hit1[1], a1_hit2[0], 60.0),
    (unreal.ANS_Tracking, a1_hit2[1], END, 90.0),
]
a1_pieces = [
    (boss_stage, [(0.0, 0.0), (a1_windup, S1_SWING), (a1_s1_end, S1_LENGTH)]),
    (boss_stage2, [(a1_s1_end, 0.0), (a1_cut_end, S2_CUT_END), (a1_total, S2_HOLD_TO)]),
]
a1_montage = make_montage('BossA1', boss_stage, a1_timing, a1_windows, a1_pieces, blend_out=0.3)
add_warp_window(a1_montage, 0.0, a1_hit1[0] - BOSS_LOCK)
boss_a1 = make_action('BossA1', a1_montage, a1_timing, 'State.Attacking', 15.0)
eal.save_asset(boss_a1.get_path_name())
report.append('BossA1: blows at %.3f..%.3f and %.3f..%.3f s (windows %.0f ms apart), open from %.3f s, action %.3f s' % (a1_hit1 + a1_hit2 + ((a1_hit2[0] - a1_hit1[1]) * 1000.0, a1_hit2[1], a1_total)))
sword_boss.set_editor_property('attack_set', [boss_a1])
# Turn taking (REFERENCE_SPEC, E): two of the player's blows land, the third is deflected.
sword_boss.set_editor_property('auto_deflect_after_hits', 2)
sword_boss.set_editor_property('blocked_blows_count_for_auto_deflect', True)
# REFERENCE_SPEC, D: the boss's posture starts to recover at once, the player's after a second.
sword_boss.set_editor_property('posture_regen_delay', 0.0)
# It recovers only between its attacks (section 3), and standing on guard is its normal state,
# not a way to recover faster. 8 a second: what two deflects take, a pause of the longest kind gives back.
sword_boss.set_editor_property('regen_while_attacking', False)
sword_boss.set_editor_property('posture_regen_per_second', 8.0)
sword_boss.set_editor_property('guard_regen_multiplier', 1.0)

SWORD_SOUNDS = '/Game/RealisticSwordSoundEffects/Cues/Sword_Attack/'
FX = '/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/Primary/FX/'
OUTCOME = unreal.HitOutcome
FEEDBACK = {
    # outcome: (sound, particles). The hit sound stays the generated one: the pack has no flesh hit.
    OUTCOME.PERFECT_DEFLECT: (SWORD_SOUNDS + 'Sword_Attack_1_Cue', FX + 'P_Greystone_Primary_Sparks'),
    OUTCOME.LATE_DEFLECT: (SWORD_SOUNDS + 'Sword_Attack_Short_1_Cue', FX + 'P_Greystone_Primary_Sparks'),
    OUTCOME.GUARD: (SWORD_SOUNDS + 'Sword_Attack_Short_2_Cue', None),
    OUTCOME.HIT: ('/Game/Duel/Audio/SFX_Hit', FX + 'P_Greystone_Primary_Impact'),
}
for data in (player, eal.load_asset('/Game/Duel/Data/DA_Boss'), sword_boss):
    feedback = data.get_editor_property('feedback')
    for outcome, (sound, particles) in FEEDBACK.items():
        entry = feedback[outcome]
        if sound and eal.does_asset_exist(sound):
            entry.set_editor_property('sound', eal.load_asset(sound))
        if particles and eal.does_asset_exist(particles):
            entry.set_editor_property('particles', eal.load_asset(particles))
        feedback[outcome] = entry
    data.set_editor_property('feedback', feedback)

# REFERENCE_SPEC, B, per outcome of a blow, in the data of the one who is struck:
# (hitstop s, shake, particle scale, volume, pitch, rumble, rumble s, flash colour, flash size).
# Perfect is the big bright one with the high ring; a block is a small dull orange spark.
WARM, ORANGE, RED = (1.0, 0.8, 0.3), (1.0, 0.45, 0.1), (1.0, 0.05, 0.05)
SPEC_B = {
    player: {
        OUTCOME.PERFECT_DEFLECT: (0.08, 0.5, 1.2, 1.0, 1.1, 1.0, 0.08, WARM, 90.0),
        OUTCOME.LATE_DEFLECT: (0.05, 0.25, 0.9, 0.9, 1.0, 0.5, 0.06, ORANGE, 50.0),
        OUTCOME.GUARD: (0.05, 0.0, 0.5, 0.6, 0.8, 0.25, 0.05, ORANGE, 20.0),
        OUTCOME.HIT: (0.08, 1.0, 1.0, 1.0, 1.0, 0.8, 0.12, RED, 70.0),
    },
    sword_boss: {
        # The boss deflects only by rule (the third blow in a row): it has to be seen and heard.
        OUTCOME.PERFECT_DEFLECT: (0.08, 0.5, 1.2, 1.0, 1.1, 0.8, 0.08, WARM, 90.0),
        OUTCOME.GUARD: (0.05, 0.0, 0.5, 0.6, 0.8, 0.2, 0.05, ORANGE, 20.0),
        OUTCOME.HIT: (0.06, 0.15, 1.0, 1.0, 1.0, 0.4, 0.06, RED, 50.0),
    },
}
# Steel on steel throws Niagara sparks from the Sparks Embers pack: a stream cut short after
# SPARK_SECONDS. The Cascade effect stays only on a blow that lands on the body.
SPARKS = globals().get('SPARKS', '/Game/Sparks_Embers/Niagara/NS_Sparks08')
SPARK_SECONDS = {OUTCOME.PERFECT_DEFLECT: 0.12, OUTCOME.LATE_DEFLECT: 0.08, OUTCOME.GUARD: 0.04}
for data, rows in SPEC_B.items():
    feedback = data.get_editor_property('feedback')
    for outcome, (hitstop, shake, scale, volume, pitch, rumble, rumble_seconds, colour, size) in rows.items():
        entry = feedback[outcome]
        for prop, value in (('hitstop', hitstop), ('shake_scale', shake), ('particle_scale', scale), ('volume', volume), ('pitch', pitch),
                            ('rumble', rumble), ('rumble_seconds', rumble_seconds), ('flash_color', unreal.LinearColor(colour[0], colour[1], colour[2], 1.0)), ('flash_size', size)):
            entry.set_editor_property(prop, value)
        if outcome in SPARK_SECONDS and eal.does_asset_exist(SPARKS):
            entry.set_editor_property('sparks', eal.load_asset(SPARKS))
            entry.set_editor_property('spark_seconds', SPARK_SECONDS[outcome])
            entry.set_editor_property('particles', None)
        feedback[outcome] = entry
    data.set_editor_property('feedback', feedback)
    broken = data.get_editor_property('posture_break_feedback')
    broken.set_editor_property('hitstop', 0.135)
    broken.set_editor_property('rumble', 1.0)
    broken.set_editor_property('rumble_seconds', 0.2)
    data.set_editor_property('posture_break_feedback', broken)

# What makes a fighter a boss, for the cube the old tests fight and for the sword boss alike.
ring = '/Game/RealisticSwordSoundEffects/Cues/Sword_Unsheathe/Sword_Unsheathe_1_Cue'
for boss in (eal.load_asset('/Game/Duel/Data/DA_Boss'), sword_boss):
    if boss != sword_boss:
        # The cube keeps the numbers its tests were written for (section 8): 50 ms and a faint
        # shake on the body, 30 ms on the block, with sparks on the block.
        boss_feedback = boss.get_editor_property('feedback')
        for outcome, hitstop, shake, particles in ((OUTCOME.HIT, 0.05, 0.15, None), (OUTCOME.GUARD, 0.03, 0.0, FX + 'P_Greystone_Primary_Sparks')):
            entry = boss_feedback[outcome]
            entry.set_editor_property('hitstop', hitstop)
            entry.set_editor_property('shake_scale', shake)
            if particles and eal.does_asset_exist(particles):
                entry.set_editor_property('particles', eal.load_asset(particles))
            boss_feedback[outcome] = entry
        boss.set_editor_property('feedback', boss_feedback)
    # A hit on the boss's body costs it 2 posture, a light attack on its block 4 and no health (section 3).
    boss.set_editor_property('posture_on_hit', 2.0)
    boss.set_editor_property('posture_on_guard', 4.0)
    boss.set_editor_property('posture_on_guard_heavy', 4.0)
    # Two lives are the two phases; only a deathblow takes one (sections 2.8 and 9.5).
    boss.set_editor_property('lives', 2)
    boss.set_editor_property('dies_only_by_deathblow', True)
    boss.set_editor_property('regen_by_health_fraction', eal.load_asset(CURVE))
    # The open boss "rings": this is the only cue for the deathblow, there is no prompt on screen.
    if eal.does_asset_exist(ring):
        broken = boss.get_editor_property('posture_break_feedback')
        broken.set_editor_property('sound', eal.load_asset(ring))
        boss.set_editor_property('posture_break_feedback', broken)
# Turn taking: the cube deflects the hit after three in a row (what its tests were written for).
eal.load_asset('/Game/Duel/Data/DA_Boss').set_editor_property('auto_deflect_after_hits', 3)

# Forced: after an earlier save in the same run a commandlet does not see the asset as dirty again.
for path in ('/Game/Duel/Data/DA_Player', '/Game/Duel/Data/DA_Boss', '/Game/Duel/Data/DA_SwordBoss'):
    eal.save_asset(path, False)

result = '\n'.join(report)
