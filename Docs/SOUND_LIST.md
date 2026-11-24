# Звуки

Событие, ассет, где назначен, громкость и тон. Если ассета нет, строка помечена «нужен источник»: случайный звук вместо него не подставляется. Тон у всех звуков исхода случайный в пределах ±5% (`UCombatComponent::PlayFeedback`).

Назначения делает `Scripts/Editor/BuildActions.py`, таблица `FEEDBACK`; они лежат в `UCombatantData::Feedback` защищающегося.

| Событие | Ассет | Где назначен | Громкость и тон | Состояние |
|---|---|---|---|---|
| Отражение Perfect | `/Game/RealisticSwordSoundEffects/Cues/Sword_Attack/Sword_Attack_1_Cue` | `DA_Player`, `DA_SwordBoss`: Feedback[PerfectDeflect] | 1,0; ±5% | есть; выбран по названию, на слух не проверен |
| Отражение Late | `.../Sword_Attack/Sword_Attack_Short_1_Cue` | Feedback[LateDeflect] | 1,0; ±5% | есть; на слух не проверен |
| Блок игрока | `.../Sword_Attack/Sword_Attack_Short_2_Cue` | `DA_Player`: Feedback[Guard] | 1,0; ±5% | есть; должен быть тише и глуше Perfect, на слух не проверен |
| Удар игрока в блок босса | тот же `Sword_Attack_Short_2_Cue` | `DA_SwordBoss`: Feedback[Guard] | 1,0; ±5% | есть; отдельного звука нет |
| Отражение удара игрока боссом | тот же, что Perfect | `DA_SwordBoss`: Feedback[PerfectDeflect] | 1,0; ±5% | есть; отдельного звука нет |
| Удар по телу | `/Game/Duel/Audio/SFX_Hit` (сгенерирован `Scripts/MakePlaceholderSounds.py`: 55, 82 и 124 Гц, 78% энергии ниже 200 Гц) | Feedback[Hit] у обоих | 1,0; ±5% | заглушка собственной генерации; нужен источник записи удара по телу |
| Слом стойки | `/Game/RealisticSwordSoundEffects/Cues/Sword_Unsheathe/Sword_Unsheathe_1_Cue` | `DA_SwordBoss`, `DA_Boss`: PostureBreakFeedback | 1,0; ±5% | есть; это звук вынимаемого меча, служит «звоном» открытого босса |
| Слом стойки игрока | | | | нужен источник |
| Добивание | | | | нужен источник |
| Свист лёгкого удара | | | | нужен источник |
| Свист тяжёлого удара | | | | нужен источник |
| Сигнал опасной атаки | | | | нужен источник |
| Шаги | | | | нужен источник |
| Лечение | | | | нужен источник |

Что есть в установленном паке мечей и ещё не использовано: папки `Sword_Attack`, `Sword_Unsheathe` и другие в `Content/RealisticSwordSoundEffects/Cues`. Свиста и шагов в назначениях нет, потому что подходящие ассеты в паке я не подтверждал прослушиванием.
