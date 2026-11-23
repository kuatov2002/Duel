"""Builds the player's placeholder action assets from the mannequin animations.

Run inside the editor (Python console or MCP):
    exec(open(r'<repo>/Scripts/Editor/BuildPlayerActions.py', encoding='utf-8').read())

Every timing here is in REAL seconds, as the design document gives them. The clips are fitted
to those timings, not the other way round:
  - the clip's own strike moment (measured from the hand's forward reach) is pinned to the
    middle of the active window;
  - one play rate runs up to the strike, a second one from the strike to the end, switched by
    an AN_SetMontagePlayRate notify;
  - root motion is scaled to the distance the design allows.
Re-running replaces every notify on the montages; hand edits to them are lost.
"""
import unreal

eal = unreal.EditorAssetLibrary
al = unreal.AnimationLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

ANIMS = '/Game/Characters/Mannequins/Anims/Unarmed/'
OUT = '/Game/Duel/Actions'
# Blend-out lasts this many real seconds whatever the play rate, and the action ends when it
# starts. The clip is stretched by this much so the action itself lasts what the design says.
BLEND_OUT = 0.1
END = 99.0  # "until the end of the action"


def tag(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="%s")' % name)
    return t


def load_or_create(path, asset_class, factory):
    """Reuses an existing asset: deleting one that other assets reference fails or leaves holes."""
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    folder, name = path.rsplit('/', 1)
    return tools.create_asset(name, folder, asset_class, factory)


class Timing:
    """Maps real seconds since the action started to montage time."""

    def __init__(self, clip_length, real_total, clip_start=0.0, clip_strike=None, real_strike=None):
        self.clip_length = clip_length
        self.real_total = real_total
        self.clip_start = clip_start
        if clip_strike is None:
            # One rate for the whole clip.
            self.clip_strike, self.real_strike = clip_length, real_total + BLEND_OUT
        else:
            self.clip_strike, self.real_strike = clip_strike, real_strike
        self.rate_before = (self.clip_strike - clip_start) / self.real_strike
        remaining_real = real_total + BLEND_OUT - self.real_strike
        self.rate_after = (clip_length - self.clip_strike) / remaining_real if remaining_real > 0 else self.rate_before

    def clip_time(self, real):
        real = min(real, self.real_total + BLEND_OUT)
        if real <= self.real_strike:
            return self.clip_start + real * self.rate_before
        return self.clip_strike + (real - self.real_strike) * self.rate_after


def make_montage(name, sequence_path, timing, windows):
    """windows: (notify class, start s, end s, cancel tag or None), in real seconds."""
    sequence = eal.load_asset(sequence_path)
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', sequence)
    factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
    montage = load_or_create('%s/AM_%s' % (OUT, name), unreal.AnimMontage, factory)
    al.remove_all_animation_notify_tracks(montage)

    for prop, seconds in (('blend_in', 0.05), ('blend_out', BLEND_OUT)):
        blend = montage.get_editor_property(prop)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(prop, blend)

    for index, (notify_class, start, end, cancel) in enumerate(windows):
        track = 'W%d' % index
        al.add_animation_notify_track(montage, track)
        clip_from, clip_to = timing.clip_time(start), timing.clip_time(end)
        state = al.add_animation_notify_state_event(montage, track, clip_from, clip_to - clip_from, notify_class)
        if cancel:
            state.set_editor_property('cancel_into', tag('Window.Cancel.' + cancel))

    if abs(timing.rate_after - timing.rate_before) > 0.001:
        al.add_animation_notify_track(montage, 'Rate')
        notify = al.add_animation_notify_event(montage, 'Rate', timing.clip_strike, unreal.AN_SetMontagePlayRate)
        notify.set_editor_property('rate', timing.rate_after)

    eal.save_asset(montage.get_path_name())
    return montage


def make_action(name, montage, timing, state_tag, root_motion_scale, damage=0.0):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.ActionData)
    action = load_or_create('%s/DA_%s' % (OUT, name), unreal.ActionData, factory)
    action.set_editor_property('montage', montage)
    action.set_editor_property('play_rate', timing.rate_before)
    action.set_editor_property('montage_start_time', timing.clip_start)
    action.set_editor_property('root_motion_scale', root_motion_scale)
    action.set_editor_property('state_tag', tag(state_tag))
    hit = action.get_editor_property('hit')
    hit.set_editor_property('attack_id', name)
    hit.set_editor_property('damage', damage)
    action.set_editor_property('hit', hit)
    return action


# Light attack, section 2.2: startup 11 frames, active 4, recovery 20 (at 60 fps).
STARTUP, ACTIVE, TOTAL = 11 / 60.0, 4 / 60.0, 35 / 60.0
HIT_END = STARTUP + ACTIVE
STRIKE = STARTUP + ACTIVE * 0.5
RECOVERY_HALF = HIT_END + (TOTAL - HIT_END) * 0.5
ATTACK_WINDOWS = [
    (unreal.ANS_HitWindow, STARTUP, HIT_END, None),
    # Cancel table, section 6: guard and dodge at once in startup and in recovery, never on active frames.
    (unreal.ANS_CancelWindow, 0.0, STARTUP, 'Guard'),
    (unreal.ANS_CancelWindow, 0.0, STARTUP, 'Dodge'),
    (unreal.ANS_CancelWindow, HIT_END, END, 'Guard'),
    (unreal.ANS_CancelWindow, HIT_END, END, 'Dodge'),
    (unreal.ANS_CancelWindow, HIT_END, END, 'Jump'),
    (unreal.ANS_CancelWindow, RECOVERY_HALF, END, 'Heal'),
    # The buffer gate covers the active frames and the recovery; the combo window empties it.
    (unreal.ANS_BufferOpen, STARTUP, END, None),
    (unreal.ANS_ComboWindow, HIT_END + 0.08, END, None),
]

# (clip, clip length, where the clip is entered, the clip's strike moment, root motion in cm).
# Strike moments and distances were measured from hand_r and root in component space.
ATTACK_CLIPS = [
    ('Attack/MM_Attack_01', 1.0, 0.0, 0.40, 151.0),
    ('Attack/MM_Attack_02', 1.0, 0.0, 0.40, 90.0),
    ('Attack/MM_Attack_03', 1.667, 0.5, 1.00, 216.0),
]
ATTACK_ADVANCE_CM = 90.0  # how far one attack may carry the player forward

# Step, section 2.5: 0.45 s, 300 cm, i-frames on frames 2 to 10, follow-ups per the cancel table.
STEP_SECONDS, STEP_CLIP_LENGTH, STEP_CLIP_CM, STEP_CM = 0.45, 0.967, 875.0, 300.0
STEP_WINDOWS = [
    (unreal.ANS_IFrames, 2 / 60.0, 10 / 60.0, None),
    (unreal.ANS_BufferOpen, 0.05, END, None),
    (unreal.ANS_CancelWindow, 0.20, END, 'Guard'),
    (unreal.ANS_CancelWindow, 0.30, END, 'Attack'),
    (unreal.ANS_CancelWindow, 0.35, END, 'Dodge'),
]

actions = []
for number, (clip, length, clip_start, clip_strike, clip_cm) in enumerate(ATTACK_CLIPS, start=1):
    timing = Timing(length, TOTAL, clip_start, clip_strike, STRIKE)
    montage = make_montage('Attack%d' % number, ANIMS + clip, timing, ATTACK_WINDOWS)
    scale = min(1.0, ATTACK_ADVANCE_CM / clip_cm)
    actions.append(make_action('Attack%d' % number, montage, timing, 'State.Attacking', scale, damage=20.0))
actions[0].set_editor_property('combo_next', actions[1])
actions[1].set_editor_property('combo_next', actions[2])

step_timing = Timing(STEP_CLIP_LENGTH, STEP_SECONDS)
step_montage = make_montage('Step', ANIMS + 'Jump/MM_Dash', step_timing, STEP_WINDOWS)
step = make_action('Step', step_montage, step_timing, 'State.Dodging', STEP_CM / STEP_CLIP_CM)

for action in actions + [step]:
    eal.save_asset(action.get_path_name())

player = eal.load_asset('/Game/Duel/Data/DA_Player')
player.set_editor_property('body_mesh', eal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'))
player.set_editor_property('anim_class', unreal.load_object(None, '/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C'))
# The mannequin clips are punches. hand_r's X axis runs back along the forearm, so a blade along
# -X points where the fist goes: the placeholder weapon stabs forward at the strike.
player.set_editor_property('blade_tip', unreal.Vector(-70.0, 0.0, 0.0))
player.set_editor_property('actions', {unreal.ActionInput.ATTACK: actions[0], unreal.ActionInput.DODGE: step})
eal.save_asset('/Game/Duel/Data/DA_Player')

# A hit on the boss's body costs it 2 posture (section 3).
boss = eal.load_asset('/Game/Duel/Data/DA_Boss')
boss.set_editor_property('posture_on_hit', 2.0)
eal.save_asset('/Game/Duel/Data/DA_Boss')

result = 'attack rates: ' + ', '.join('%.2f' % a.get_editor_property('play_rate') for a in actions) + '; step rate %.2f' % step_timing.rate_before
