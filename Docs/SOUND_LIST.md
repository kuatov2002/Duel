# Звуки

Ни один из паков анимаций звуков не содержит. Источники: Free Realistic Sword Sound Effects (Modern Monkey Studios), Free Game Sound Effects Starter Pack - 65 Free Sounds (Tiny Bat Products), Free Game Sound Effects Sampler - 33 Sounds from 12 Packs (Outta This World Audio). Все три бесплатные на Fab (ссылки в `CREDITS.md`), продавцы двух последних обучение ИИ на них не запрещают.

Назначения делает `Scripts/Editor/BuildDuel.py`: звуки исходов — в `UCombatantData::Feedback` того, по кому пришёл удар; свисты — уведомления на монтажах атак (за 0,10 с до контакта у игрока, за 0,15 с у босса); шаги — уведомления на клипах локомоции в кадре, где лодыжка опускается к полу. Тон звуков исхода случайный в пределах ±5%. На слух ничего не проверено: я не слышу.

| Событие | Ассет | Где | Состояние |
|---|---|---|---|
| Отражение Perfect | `/Game/RealisticSwordSoundEffects/Cues/Sword_Attack/Sword_Attack_1_Cue` | Feedback[PerfectDeflect] обоих | выбран по названию |
| Отражение Late | `.../Sword_Attack/Sword_Attack_Short_1_Cue` | Feedback[LateDeflect] | выбран по названию |
| Удар по блоку | `/Game/FreeSampler/Audio/sword-clash` | Feedback[Guard] обоих | выбран по названию; должен быть глуше Perfect |
| Удар по телу | `/Game/FreeSampler/Audio/mace-impact` | Feedback[Hit] обоих | тупой удар, не рез; заменить при наличии записи «меч по телу» |
| Пробитие стойки (оба) | `/Game/FreeGameSoundsVol1/SFX/Forge_Hammer_On_Anvil_Heavy/Forge_Hammer_On_Anvil_Heavy_01` | PostureBreakFeedback | молот по наковальне |
| Добивание | `/Game/FreeGameSoundsVol1/SFX/Gore_Bone_Crack/Gore_Bone_Crack_01` | DeathblowFeedback | — |
| Свист лёгкий (игрок, ступени 1-3) | `/Game/FreeGameSoundsVol1/SFX/Sword_Swing_Fast_Light/Sword_Swing_Fast_Light_01` | монтажи AM_Attack1-3 | — |
| Свист средний (игрок, 4-я ступень) | `.../Sword_Swing_Medium/Sword_Swing_Medium_01` | AM_Attack4 | — |
| Свист тяжёлый (босс, тяжёлые и опасные) | `.../Sword_Swing_Heavy/Sword_Swing_Heavy_01` | монтажи серий босса | — |
| Свист босса, обычные | `.../Sword_Swing_Overhead/Sword_Swing_Overhead_01` | монтажи серий босса | — |
| Сигнал опасной атаки | `/Game/FreeSampler/Audio/church-bell-toll` | DA_SwordBoss.PerilousSound | колокол; вместе с красным свечением клинка |
| Лечение | `/Game/FreeSampler/Audio/powerup-activate` | DA_Player.HealSound | + искры NS_Embers01 из Sparks Embers |
| Шаги | `/Game/FreeGameSoundsVol1/SFX/Footsteps_Dry_Leaves/Footsteps_Dry_Leaves_01..03` | клипы локомоции обоих | шаги по сухой листве, а пол каменный: заменить при наличии шагов по камню (в бесплатных паках без запрета на ИИ не нашлось) |

## Что послушать в первую очередь

1. `sword-clash` против `Sword_Attack_1_Cue`: удар по блоку и отражение Perfect должны различаться с закрытыми глазами.
2. `mace-impact`: удар по телу.
3. `church-bell-toll`: сигнал опасной атаки; если длинный, укоротить.
4. Шаги: громкость 0,35 у игрока и 0,55 у босса.
