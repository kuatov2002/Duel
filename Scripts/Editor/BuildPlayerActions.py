"""Builds the player's action assets from the Paragon Greystone animations.

Run inside the editor (Python console or MCP):
    exec(open(r'<repo>/Scripts/Editor/BuildPlayerActions.py', encoding='utf-8').read())

Hand tuning is safe. The script only ever ADDS what is missing:
  - a window (notify) that already exists on a montage is left exactly where it is, whatever
    the numbers below say; windows are matched by kind (class plus cancel tag) in timeline order;
  - an action asset that already exists keeps its play rate, start and end times.
So you can drag windows in the montage editor and re-run this script without losing them.
To throw hand edits away and regenerate from the numbers below, list the action in REBUILD,
e.g. REBUILD = {'Attack1'} or REBUILD = {'*'} for everything, in the namespace you exec with.
The script prints what it kept and where that differs from the document's numbers.

Every timing here is in REAL seconds, as the design document gives them. Clips are fitted to
those timings, not the other way round. An attack clip is cut into three pieces, each with its
own play rate baked into the montage (UMontageRetime.SetPieces):
  - wind-up: the end of the clip's wind-up, at most 1.25 times faster than authored, so the
    raised pose is held long enough to read; the start of the wind-up is skipped instead of
    being squeezed in;
  - swing: the whole fast part of the arc, measured from the speed of the sword tip, played
    over 0.10 to 0.15 s. The 4 active frames are the damage window, not the arc: they sit on
    the fastest moment of it, with the blade already moving before and still moving after;
  - follow-through: the clip after the arc at about its own speed; the long return to idle
    after that is left out.
Montage time of an attack is therefore real time, and its windows sit at the document's numbers.
Steps and reactions keep one play rate for the whole clip, set on the action.
"""
import unreal

eal = unreal.EditorAssetLibrary
al = unreal.AnimationLibrary
ape = unreal.AnimPoseExtensions
tools = unreal.AssetToolsHelpers.get_asset_tools()

HERO = '/Game/ParagonGreystone/Characters/Heroes/Greystone/'
ANIMS = HERO + 'Animations/'
OUT = '/Game/Duel/Actions'
# Blend-out lasts this many real seconds whatever the play rate.
BLEND_OUT = 0.1
# Clip kept after the end of an action so the blend-out has something to play (real seconds).
TAIL = BLEND_OUT + 0.02
END = 99.0  # "until the end of the action"
REBUILD = globals().get('REBUILD', set())
report = []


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


def measure_swing(sequence, search_from, search_to, share=0.25):
    """Clip times (from, to, fastest) of the swing: the stretch around the fastest moment of the
    sword tip, inside the search range, where the tip keeps at least `share` of that top speed."""
    options = unreal.AnimPoseEvaluationOptions()
    step = 1.0 / 120.0
    count = int(sequence.get_play_length() / step)
    points = []
    for i in range(count + 1):
        pose = ape.get_anim_pose_at_time(sequence, i * step, options)
        tip = ape.get_bone_pose(pose, 'sword_top', unreal.AnimPoseSpaces.WORLD).translation
        root = ape.get_bone_pose(pose, 'root', unreal.AnimPoseSpaces.WORLD).translation
        points.append(tip - root)
    # speeds[i] belongs to the interval from sample i to sample i + 1
    speeds = [(points[i + 1] - points[i]).length() / step for i in range(count)]
    lo, hi = int(search_from / step), min(int(search_to / step), count - 1)
    peak = max(range(lo, hi + 1), key=lambda i: speeds[i])
    first = last = peak
    while first > 0 and speeds[first - 1] >= speeds[peak] * share:
        first -= 1
    while last < count - 1 and speeds[last + 1] >= speeds[peak] * share:
        last += 1
    return first * step, (last + 1) * step, (peak + 0.5) * step


def measure_strike(sequence, search_from, search_to):
    """Clip time at which the sword tip reaches furthest forward of the root."""
    options = unreal.AnimPoseEvaluationOptions()
    best_time, best_reach = search_from, -1e9
    steps = 120
    for i in range(steps + 1):
        t = search_from + (search_to - search_from) * i / steps
        pose = ape.get_anim_pose_at_time(sequence, t, options)
        tip = ape.get_bone_pose(pose, 'sword_top', unreal.AnimPoseSpaces.WORLD).translation
        root = ape.get_bone_pose(pose, 'root', unreal.AnimPoseSpaces.WORLD).translation
        if tip.y - root.y > best_reach:
            best_time, best_reach = t, tip.y - root.y
    return best_time


class Timing:
    """Maps real seconds since the action started to clip (montage) time."""

    def __init__(self, real_total, clip_start, clip_end, clip_strike=None, real_strike=None):
        self.real_total = real_total
        self.clip_start = clip_start
        self.clip_end = clip_end
        if clip_strike is None:
            # One rate for the whole clip.
            self.clip_strike, self.real_strike = clip_end, real_total
        else:
            self.clip_strike, self.real_strike = clip_strike, real_strike
        self.rate_before = (self.clip_strike - clip_start) / self.real_strike
        remaining = real_total - self.real_strike
        self.rate_after = (clip_end - self.clip_strike) / remaining if remaining > 0 else self.rate_before

    def clip_time(self, real):
        real = min(real, self.real_total)
        if real <= self.real_strike:
            return self.clip_start + real * self.rate_before
        return self.clip_strike + (real - self.real_strike) * self.rate_after


def window_key(notify_class, cancel):
    return notify_class.static_class().get_name() + (':' + cancel if cancel else '')


def existing_windows(montage):
    """key -> [(start, end), ...] in timeline order, for every combat notify already on the montage."""
    found = {}
    for event in al.get_animation_notify_events(montage):
        start = al.get_anim_notify_event_trigger_time(event)
        state = event.get_editor_property('notify_state_class')
        notify = event.get_editor_property('notify')
        if state:
            key = state.get_class().get_name()
            if isinstance(state, unreal.ANS_CancelWindow):
                key += ':' + state.get_editor_property('cancel_into').export_text().split('"')[1].replace('Window.Cancel.', '')
            found.setdefault(key, []).append((start, start + al.get_anim_notify_event_duration(event)))
        elif notify:
            found.setdefault(notify.get_class().get_name(), []).append((start, start))
    for spans in found.values():
        spans.sort()
    return found


def make_montage(name, sequence, timing, windows, pieces=None):
    """windows: (notify class, start s, end s, cancel tag or None), in real seconds.
    pieces: (real s, clip s) knots for a clip that is retimed piece by piece; the timing passed
    with them maps real time to itself."""
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', sequence)
    factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
    # Named after the source clip: a montage cannot change skeleton, so a new clip is a new montage.
    montage, created = load_or_create('%s/AM_%s' % (OUT, sequence.get_name()), unreal.AnimMontage, factory)

    if created or rebuild(name):
        al.remove_all_animation_notify_tracks(montage)
        for prop, seconds in (('blend_in', 0.05), ('blend_out', BLEND_OUT)):
            blend = montage.get_editor_property(prop)
            blend.set_editor_property('blend_time', seconds)
            montage.set_editor_property(prop, blend)
        if pieces:
            unreal.MontageRetime.set_pieces(montage, sequence, [unreal.Vector2D(real, clip) for real, clip in pieces])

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
    wanted = sorted(((window_key(c, cancel), timing.clip_time(start), timing.clip_time(end), c, cancel) for c, start, end, cancel in windows), key=lambda w: (w[0], w[1]))
    used = {}
    for key, clip_from, clip_to, notify_class, cancel in wanted:
        ordinal = used.get(key, 0)
        used[key] = ordinal + 1
        kept = present.get(key, [])
        if ordinal < len(kept):
            kept_from, kept_to = kept[ordinal]
            if abs(kept_from - clip_from) > 0.002 or abs(kept_to - clip_to) > 0.002:
                report.append('%s: kept hand-placed %s at %.3f..%.3f (numbers say %.3f..%.3f)' % (name, key, kept_from, kept_to, clip_from, clip_to))
            continue
        state = al.add_animation_notify_state_event(montage, track('%s_%d' % (key.replace(':', '_'), ordinal)), clip_from, clip_to - clip_from, notify_class)
        if cancel:
            state.set_editor_property('cancel_into', tag('Window.Cancel.' + cancel))

    eal.save_asset(montage.get_path_name())
    return montage


def make_action(name, montage, timing, state_tag, damage=0.0, travel_cm=0.0, travel_seconds=0.3, travel_along_input=False):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.ActionData)
    action, created = load_or_create('%s/DA_%s' % (OUT, name), unreal.ActionData, factory)
    if created or rebuild(name):
        action.set_editor_property('play_rate', timing.rate_before)
        action.set_editor_property('montage_start_time', timing.clip_start)
        action.set_editor_property('montage_end_time', timing.clip_end)
        action.set_editor_property('root_motion_scale', 1.0)
        action.set_editor_property('travel_distance', travel_cm)
        action.set_editor_property('travel_duration', travel_seconds)
        action.set_editor_property('travel_along_input', travel_along_input)
        hit = action.get_editor_property('hit')
        hit.set_editor_property('attack_id', name)
        hit.set_editor_property('damage', damage)
        action.set_editor_property('hit', hit)
    else:
        report.append('%s: kept existing action settings (play rate %.2f)' % (name, action.get_editor_property('play_rate')))
    action.set_editor_property('montage', montage)
    action.set_editor_property('state_tag', tag(state_tag))
    return action


def plain_montage(name, clip, blend_in=0.1, slot=None):
    """A montage with no windows, for poses and reactions. The blend-in and the slot are
    enforced on every run: they are part of how responsive the pose is, not hand tuning."""
    sequence = eal.load_asset(ANIMS + clip)
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', sequence)
    factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
    montage, created = load_or_create('%s/AM_%s' % (OUT, name), unreal.AnimMontage, factory)
    if created:
        blend = montage.get_editor_property('blend_out')
        blend.set_editor_property('blend_time', 0.1)
        montage.set_editor_property('blend_out', blend)
    blend = montage.get_editor_property('blend_in')
    blend.set_editor_property('blend_time', blend_in)
    montage.set_editor_property('blend_in', blend)
    if slot:
        tracks = montage.get_editor_property('slot_anim_tracks')
        track = tracks[0]
        track.set_editor_property('slot_name', slot)
        tracks[0] = track
        montage.set_editor_property('slot_anim_tracks', tracks)
    eal.save_asset(montage.get_path_name(), False)
    return montage


# ----- Light attack, section 2.2: startup 11 frames, active 4, recovery 20 (at 60 fps).
STARTUP, ACTIVE, TOTAL = 11 / 60.0, 4 / 60.0, 35 / 60.0
HIT_END = STARTUP + ACTIVE
STRIKE = STARTUP + ACTIVE * 0.5
RECOVERY_HALF = HIT_END + (TOTAL - HIT_END) * 0.5
ATTACK_WINDOWS = [
    (unreal.ANS_HitWindow, STARTUP, HIT_END, None),
    # Cancel table, section 6: guard and dodge at once in startup and in recovery, never on active frames.
    (unreal.ANS_CancelWindow, 0.0, STARTUP, 'Guard'),
    (unreal.ANS_CancelWindow, HIT_END, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.0, STARTUP, 'Dodge'),
    (unreal.ANS_CancelWindow, HIT_END, END, 'Dodge'),
    (unreal.ANS_CancelWindow, HIT_END, END, 'Jump'),
    (unreal.ANS_CancelWindow, RECOVERY_HALF, END, 'Heal'),
    # The buffer gate covers the active frames and the recovery; the combo window empties it.
    (unreal.ANS_BufferOpen, STARTUP, END, None),
    (unreal.ANS_ComboWindow, HIT_END + 0.08, END, None),
]
# The arc on screen lasts this long in real time, and no piece of a clip runs much faster than authored.
ARC_MIN, ARC_MAX = 0.10, 0.15
MAX_SPEEDUP = 1.25
FOLLOW_THROUGH_RATE = 1.1
# (clip, where to look for the swing, unused, lunge in cm).
# The clips have no root motion, so the step into the target is added in code during the startup.
# The third slash is wide and reaches about 50 cm less than the first two: it lunges further,
# so that a combo started at the edge of range does not whiff on its last hit.
ATTACK_CLIPS = [
    ('Attack_PrimaryA', (0.25, 0.60), 0.35, 40.0),
    ('Attack_PrimaryB', (0.25, 0.60), 0.35, 40.0),
    ('Attack_PrimaryC', (0.45, 0.85), 0.35, 90.0),
]

# ----- Step, section 2.5: 0.45 s, 300 cm, i-frames on frames 2 to 10.
STEP_SECONDS, STEP_CM = 0.45, 300.0
STEP_WINDOWS = [
    (unreal.ANS_IFrames, 2 / 60.0, 10 / 60.0, None),
    (unreal.ANS_BufferOpen, 0.05, END, None),
    (unreal.ANS_CancelWindow, 0.20, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.30, END, 'Attack'),
    (unreal.ANS_CancelWindow, 0.35, END, 'Dodge'),
]
# Greystone has no dodge. Twinblast's four evades, retargeted onto him by RetargetEvades.py, are
# the steps. Without them (the Twinblast pack is not installed) the first 0.9 s of Greystone's
# directional jog starts stand in.
RETARGETED = '/Game/Duel/Retargeted/'
STEP_CLIPS = [('Fwd', 'Evade_Fwd', 'Jog_Fwd_Start'), ('Bwd', 'Evade_Bwd', 'Jog_Bwd_Start'), ('Left', 'Evade_Left', 'Jog_Left_Start'), ('Right', 'Evade_Right', 'Jog_Right_Start')]
STEP_FALLBACK_SECONDS = 0.9


actions = []
for number, (clip, search, recovery_clip, lunge_cm) in enumerate(ATTACK_CLIPS, start=1):
    name = 'Attack%d' % number
    sequence = eal.load_asset(ANIMS + clip)
    swing_from, swing_to, fastest = measure_swing(sequence, search[0], search[1])
    arc = min(ARC_MAX, max(ARC_MIN, (swing_to - swing_from) / MAX_SPEEDUP))
    arc_rate = (swing_to - swing_from) / arc
    # The fastest moment of the blade goes to the middle of the damage window.
    arc_from = STRIKE - (fastest - swing_from) / arc_rate
    arc_to = arc_from + arc
    clip_from = max(0.0, swing_from - arc_from * MAX_SPEEDUP)
    clip_to = swing_to + (TOTAL - arc_to) * FOLLOW_THROUGH_RATE
    pieces = [(0.0, clip_from), (arc_from, swing_from), (arc_to, swing_to), (TOTAL, clip_to),
              # The action ends at TOTAL; the montage needs clip left to play while it blends out.
              (TOTAL + TAIL, clip_to + TAIL * FOLLOW_THROUGH_RATE)]
    timing = Timing(TOTAL, 0.0, TOTAL)  # the rates are in the montage: its time is real time
    montage = make_montage(name, sequence, timing, ATTACK_WINDOWS, pieces)
    actions.append(make_action(name, montage, timing, 'State.Attacking', damage=20.0, travel_cm=lunge_cm, travel_seconds=STARTUP))
    report.append('%s: clip %.3f..%.3f..%.3f s; arc %.3f..%.3f s real (%.3f s); rates %.2f wind-up, %.2f arc, %.2f follow-through' % (
        name, clip_from, swing_from, swing_to, arc_from, arc_to, arc, (swing_from - clip_from) / arc_from, arc_rate, FOLLOW_THROUGH_RATE))
actions[0].set_editor_property('combo_next', actions[1])
actions[1].set_editor_property('combo_next', actions[2])

steps = []
for suffix, evade, fallback in STEP_CLIPS:
    name = 'Step' + suffix
    if eal.does_asset_exist(RETARGETED + evade):
        sequence = eal.load_asset(RETARGETED + evade)
        # The whole clip, less what is left to play under the blend-out once the step is over.
        timing = Timing(STEP_SECONDS, 0.0, sequence.get_play_length() * STEP_SECONDS / (STEP_SECONDS + TAIL))
    else:
        sequence = eal.load_asset(ANIMS + fallback)
        timing = Timing(STEP_SECONDS, 0.0, STEP_FALLBACK_SECONDS)
        report.append('%s: no retargeted evade, using %s' % (name, fallback))
    montage = make_montage(name, sequence, timing, STEP_WINDOWS)
    steps.append(make_action(name, montage, timing, 'State.Dodging', travel_cm=STEP_CM, travel_seconds=STEP_SECONDS, travel_along_input=True))
steps[0].set_editor_property('directional_variants', steps)

for action in actions + steps:
    eal.save_asset(action.get_path_name())

# ----- Reactions to being hit, section 4. These are actions: they lock input.
# Flinch 0.35 s; guard and dodge may cancel it after 0.25 s (cancel table, section 6).
FLINCH_SECONDS = 0.35
FLINCH_WINDOWS = [
    (unreal.ANS_CancelWindow, 0.25, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.25, END, 'Dodge'),
]
# Order matters: hit from the front, back, left, right.
FLINCH_CLIPS = [('Front', 'HitReact_Front'), ('Back', 'HitReact_Back'), ('Left', 'HitReact_Left'), ('Right', 'HitReact_Right')]
flinches = []
for suffix, clip in FLINCH_CLIPS:
    timing = Timing(FLINCH_SECONDS, 0.0, 0.5)
    montage = make_montage('Flinch' + suffix, eal.load_asset(ANIMS + clip), timing, FLINCH_WINDOWS)
    flinches.append(make_action('Flinch' + suffix, montage, timing, 'State.Flinching'))
flinches[0].set_editor_property('directional_variants', flinches)

# Knockdown 1.2 s with i-frames while getting up. Greystone has no knockdown: his stun stands in.
KNOCKDOWN_SECONDS = 1.2
knockdown_timing = Timing(KNOCKDOWN_SECONDS, 0.0, 1.6)
knockdown_montage = make_montage('Knockdown', eal.load_asset(ANIMS + 'Stun_Start'), knockdown_timing, [(unreal.ANS_IFrames, 0.8, END, None)])
knockdown = make_action('Knockdown', knockdown_montage, knockdown_timing, 'State.Flinching')

# ----- Deathblow, section 2.8. No finisher in the pack: his overhead slash, slowed, stands in.
# The whole action is invulnerable (its state tag), and it has no cancel windows: input is locked.
deathblow_sequence = eal.load_asset(ANIMS + 'Attack_PrimaryB')
deathblow_strike = measure_strike(deathblow_sequence, 0.25, 0.60)
deathblow_timing = Timing(1.0, 0.0, deathblow_strike + 0.45, deathblow_strike, 0.5)
deathblow = make_action('Deathblow', plain_montage('Deathblow', 'Attack_PrimaryB'), deathblow_timing, 'State.Invulnerable')

# ----- Heal, section 2.9: 0.9 s with no cancel windows, 40% of health when it ends.
# No drinking clip in the pack. The first 0.9 s of his recall stand in: of the short clips that
# are not combat it moves the sword least (the spell cast used before read as a sword swing).
# The buffer opens for the last quarter second so a press made just before the end is not lost.
HEAL_SECONDS = 0.9
heal_sequence = eal.load_asset(ANIMS + 'Recall')
heal_timing = Timing(HEAL_SECONDS, 0.0, HEAL_SECONDS)
heal_montage = make_montage('Heal', heal_sequence, heal_timing, [(unreal.ANS_BufferOpen, 0.65, END, None)])
heal = make_action('Heal', heal_montage, heal_timing, 'State.Healing')
heal.set_editor_property('heal_fraction', 0.4)

for action in flinches + [knockdown, deathblow, heal]:
    eal.save_asset(action.get_path_name())

# ----- Boss posture regeneration by health, section 3: 1.0 above 75%, 0.6 down to 50%, 0.3 below.
CURVE = '/Game/Duel/Data/C_BossPostureRegen'
curve, curve_created = load_or_create(CURVE, unreal.CurveFloat, unreal.CurveFloatFactory())
if curve_created or '*' in REBUILD:
    rich = curve.get_editor_property('float_curve')
    for key_time, key_value in ((0.0, 0.3), (0.5, 0.3), (0.501, 0.6), (0.75, 0.6), (0.751, 1.0), (1.0, 1.0)):
        rich.add_key(key_time, key_value)
    curve.set_editor_property('float_curve', rich)
    eal.save_asset(CURVE)

# ----- Player data: body, weapon sockets, reactions, feedback from the installed packs.
player = eal.load_asset('/Game/Duel/Data/DA_Player')
player.set_editor_property('body_mesh', eal.load_asset(HERO + 'Meshes/Greystone'))
# The Anim Blueprint is ours (Scripts/Editor/BuildAnimBlueprint.py sets it); the pack's own one has no
# full-body montage slot, which made every action invisible.
# Jump: take-off and landing are montages, the time in the air is a pose in the Anim Blueprint.
player.set_editor_property('jump_start_montage', plain_montage('JumpStart', 'Jump_Start'))
player.set_editor_property('jump_land_montage', plain_montage('JumpLand', 'Jump_Recovery'))
player.set_editor_property('weapon_base_socket', 'WeaponBase')
player.set_editor_property('weapon_mid_socket', 'WeaponMid')
player.set_editor_property('weapon_tip_socket', 'WeaponTip')
player.set_editor_property('actions', {unreal.ActionInput.ATTACK: actions[0], unreal.ActionInput.DODGE: steps[0], unreal.ActionInput.HEAL: heal})
# No guard stance in the pack: his one-frame targeting pose is held instead.
# Guard and deflect live on the upper body (from spine_01 up): the legs keep playing the
# locomotion, so walking behind a guard does not slide. Blend-in 0.05 s: section 2.4, no lag.
player.set_editor_property('guard_montage', plain_montage('GuardPose', 'RMB_Targeting', blend_in=0.05, slot='UpperBody'))
player.set_editor_property('deflect_montage', plain_montage('DeflectReact', 'Deflect_InPlace', blend_in=0.05, slot='UpperBody'))
player.set_editor_property('hit_react_montage', None)  # replaced by the flinch action
player.set_editor_property('posture_break_montage', plain_montage('GuardBreak', 'Stun_Start'))
player.set_editor_property('flinch_action', flinches[0])
player.set_editor_property('knockdown_action', knockdown)
player.set_editor_property('deathblow_action', deathblow)

SWORD = '/Game/RealisticSwordSoundEffects/Cues/Sword_Attack/'
FX = '/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/Primary/FX/'
OUTCOME = unreal.HitOutcome
FEEDBACK = {
    # outcome: (sound, particles). The hit sound stays the generated one: the pack has no flesh hit.
    OUTCOME.PERFECT_DEFLECT: (SWORD + 'Sword_Attack_1_Cue', FX + 'P_Greystone_Primary_Sparks'),
    OUTCOME.LATE_DEFLECT: (SWORD + 'Sword_Attack_Short_1_Cue', FX + 'P_Greystone_Primary_Sparks'),
    OUTCOME.GUARD: (SWORD + 'Sword_Attack_Short_2_Cue', None),
    OUTCOME.HIT: (None, FX + 'P_Greystone_Primary_Impact'),
}
for asset_path in ('/Game/Duel/Data/DA_Player', '/Game/Duel/Data/DA_Boss'):
    data = eal.load_asset(asset_path)
    feedback = data.get_editor_property('feedback')
    for outcome, (sound, particles) in FEEDBACK.items():
        entry = feedback[outcome]
        if sound and eal.does_asset_exist(sound):
            entry.set_editor_property('sound', eal.load_asset(sound))
        if particles and eal.does_asset_exist(particles):
            entry.set_editor_property('particles', eal.load_asset(particles))
        feedback[outcome] = entry
    data.set_editor_property('feedback', feedback)
    eal.save_asset(asset_path)

# A hit on the boss's body costs it 2 posture (section 3).
boss = eal.load_asset('/Game/Duel/Data/DA_Boss')
# Section 8, as the player's blade lands on the boss: 50 ms and a faint shake on the body,
# 30 ms on the block. Sparks on the block too: most of the player's blows land there, and a
# blow with nothing at the point of contact reads as a miss.
boss_feedback = boss.get_editor_property('feedback')
for outcome, hitstop, shake, particles in ((OUTCOME.HIT, 0.05, 0.15, None), (OUTCOME.GUARD, 0.03, 0.0, FX + 'P_Greystone_Primary_Sparks')):
    entry = boss_feedback[outcome]
    entry.set_editor_property('hitstop', hitstop)
    entry.set_editor_property('shake_scale', shake)
    if particles and eal.does_asset_exist(particles):
        entry.set_editor_property('particles', eal.load_asset(particles))
    boss_feedback[outcome] = entry
boss.set_editor_property('feedback', boss_feedback)
boss.set_editor_property('posture_on_hit', 2.0)
# A light attack on the boss's block costs it 4 posture and no health (section 3).
boss.set_editor_property('posture_on_guard', 4.0)
boss.set_editor_property('posture_on_guard_heavy', 4.0)
# Two lives are the two phases; only a deathblow takes one (sections 2.8 and 9.5).
boss.set_editor_property('lives', 2)
boss.set_editor_property('dies_only_by_deathblow', True)
# Turn taking: after three hits in a row the boss deflects the next and answers (section 4).
boss.set_editor_property('auto_deflect_after_hits', 3)
boss.set_editor_property('regen_by_health_fraction', eal.load_asset(CURVE))
# The open boss "rings": this is the only cue for the deathblow, there is no prompt on screen.
ring = '/Game/RealisticSwordSoundEffects/Cues/Sword_Unsheathe/Sword_Unsheathe_1_Cue'
if eal.does_asset_exist(ring):
    broken = boss.get_editor_property('posture_break_feedback')
    broken.set_editor_property('sound', eal.load_asset(ring))
    boss.set_editor_property('posture_break_feedback', broken)
# Forced: after the save in the feedback loop above, a commandlet run did not see the asset as dirty again.
eal.save_asset('/Game/Duel/Data/DA_Boss', False)

result = '\n'.join(report)
