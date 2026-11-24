# Звуки

Событие, ассет, где назначен, громкость и тон. Если ассета нет, строка помечена «нужен источник»: случайный звук вместо него не подставляется. Тон у всех звуков исхода случайный в пределах ±5% от указанного (`UContactFeedbackComponent::Present`). Звук ставится в кадре события контакта, в точке встречи клинков.

Назначения делает `Scripts/Editor/BuildActions.py` (таблицы `FEEDBACK` и `SPEC_B`); они лежат в `UCombatantData::Feedback` того, по кому пришёл удар.

| Событие | Ассет | Где назначен | Громкость и тон | Состояние |
|---|---|---|---|---|
| Отражение Perfect (игрок отражает босса) | `/Game/RealisticSwordSoundEffects/Cues/Sword_Attack/Sword_Attack_1_Cue` | `DA_Player`: Feedback[PerfectDeflect] | 1,0; тон 1,1 | есть; выбран по названию, на слух не проверен |
| Отражение Late | `.../Sword_Attack/Sword_Attack_Short_1_Cue` | `DA_Player`: Feedback[LateDeflect] | 0,9; тон 1,0 | есть; на слух не проверен |
| Блок игрока | `.../Sword_Attack/Sword_Attack_Short_2_Cue` | `DA_Player`: Feedback[Guard] | 0,6; тон 0,8 | есть; должен быть тише и глуше Perfect, на слух не проверен |
| Удар игрока в блок босса | тот же `Sword_Attack_Short_2_Cue` | `DA_SwordBoss`: Feedback[Guard] | 0,6; тон 0,8 | есть; отдельного звука нет |
| Босс отражает третий удар игрока | тот же, что Perfect | `DA_SwordBoss`: Feedback[PerfectDeflect] | 1,0; тон 1,1 | есть; отдельного звука нет |
| Удар по телу | `/Game/Duel/Audio/SFX_Hit` (сгенерирован `Scripts/MakePlaceholderSounds.py`: 55, 82 и 124 Гц) | Feedback[Hit] у обоих | 1,0; тон 1,0 | заглушка собственной генерации; нужен источник записи удара по телу |
| Слом стойки босса | `/Game/RealisticSwordSoundEffects/Cues/Sword_Unsheathe/Sword_Unsheathe_1_Cue` | `DA_SwordBoss`, `DA_Boss`: PostureBreakFeedback | 1,0; тон 1,0 | есть; это звук вынимаемого меча, служит «звоном» открытого босса |
| Слом стойки игрока | | | | нужен источник |
| Добивание | | | | нужен источник |
| Свист лёгкого удара | | | | нужен источник: в паке есть папка `Sword_Swoosh`, ассеты из неё не назначены, на слух не подтверждены |
| Свист тяжёлого удара | | | | нужен источник (там же) |
| Сигнал опасной атаки | | | | нужен источник |
| Шаги | | | | нужен источник |
| Лечение | | | | нужен источник |

## Что послушать на гейте M1

Все четыре лежат в `Content/RealisticSwordSoundEffects/Cues/` и открываются в редакторе двойным щелчком:

1. `Sword_Attack/Sword_Attack_1_Cue`: отражение Perfect. Должен быть громким и звонким.
2. `Sword_Attack/Sword_Attack_Short_1_Cue`: отражение Late.
3. `Sword_Attack/Sword_Attack_Short_2_Cue`: блок игрока и удар игрока в блок босса. Должен отличаться от первого с закрытыми глазами.
4. `/Game/Duel/Audio/SFX_Hit`: удар по телу, заглушка.

Папки пака: `Sword_Attack`, `Sword_Sharpening`, `Sword_Swoosh`, `Sword_Unsheathe`.
