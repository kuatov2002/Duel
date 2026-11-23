# Ассеты: что стоит на месте и что заменить

Установленные паки и их лицензии перечислены в `CREDITS.md`. Этот файл о другом: какие клипы и эффекты сейчас стоят «ближайшей заменой» и что искать вместо них. Замена везде делается назначением в Data Assets (`DA_Player`, `DA_*` в `Content/Duel/Actions`), без правки кода.

## Что уже настоящее (Paragon: Greystone)

| Роль | Клип или ассет |
|---|---|
| Тело и меч игрока | `Greystone`, сокеты `WeaponBase`/`WeaponMid`/`WeaponTip` на клинке |
| Комбо из трёх ударов | `Attack_PrimaryA`, `Attack_PrimaryB`, `Attack_PrimaryC` |
| Реакция на удачное отражение | `Deflect_InPlace` |
| Реакция на попадание | `HitReact_Front` (есть ещё `_Back`, `_Left`, `_Right` для направленных реакций этапа 3) |
| Стан (перелом стойки, этап 3) | `Stun_Start`, `Stun_Idle` |
| Прыжок | `Jump_Start`, `Jump_Apex`, `Jump_Fall`, `Jump_Land` |
| Смерть | `Death` |
| Искры отражения, вспышка попадания | `P_Greystone_Primary_Sparks`, `P_Greystone_Primary_Impact` |
| Следы меча (этап 5, активные кадры) | `P_Greystone_Primary_Trails_R` |

## Ближайшие замены: заменить, когда найдётся лучше

| Чего нет | Что стоит сейчас | Чем это плохо | Что искать |
|---|---|---|---|
| Стойка блока (удержание) | `RMB_Targeting`: поза прицеливания длиной в один кадр, держится на паузе | меч не выставлен перед собой, поза не читается как защита | клип «sword guard idle / block loop» на скелете Paragon или с ретаргетингом |
| Отдельная анимация отражения в момент нажатия | нет: `Deflect_InPlace` играет только как реакция на удачное отражение | нажатие блока без удара противника не даёт взмаха | короткий «parry» 0,2–0,3 с |
| Шаг-уклонение вперёд, назад, влево, вправо | первые 0,9 с клипов `Jog_Fwd_Start`, `Jog_Bwd_Start`, `Jog_Left_Start`, `Jog_Right_Start`, ускоренные вдвое; перемещение 300 см задаётся кодом | это начало бега, а не шаг: нет приседа и толчка, ноги скользят | набор из четырёх «dodge step / dash» с root motion на 300 см |
| Root motion в атаках | клипы Greystone играются на месте | игрок не подшагивает к противнику; Motion Warping (этап 4) не к чему применить | атаки с root motion или подшаг кодом |
| Лечение (этап 4) | ничего | | любой клип «drink / use item» около 0,9 с; в паке ближе всего `Cast` |
| Добивание (этап 3) | ничего | | парные клипы «finisher»; запасной вариант `Ability_R` у Greystone |
| Контр-приём на выпад (этап 5) | ничего | | «stomp / step on blade»; запасной вариант `Jump_Melee` |
| Звук попадания по телу | сгенерированный `SFX_Hit` | синтетический | удар по плоти или доспеху |
| Единый сигнал опасной атаки (этап 5) | ничего | | короткий звонкий сигнал; в паке мечей ближе всего `Sword_Unsheathe_*` |
| Музыка в два слоя (этап 8) | ничего | | не искал |

## AnimBP

Свой `ABP_Duelist`, см. `PROGRESS.md`. Штатный `Greystone_AnimBlueprint` не используется.

## Кандидаты на будущее с Fab (не установлены)

| Что | Ссылка | Лицензия | Зачем |
|---|---|---|---|
| Paragon: Kwang | https://www.fab.com/listings/f4c67e92-b976-4b5b-ab9f-4c25b010f6f3 | Fab Standard | тело босса с другим силуэтом, чем у игрока |
| Paragon: Khaimera | https://www.fab.com/listings/e7c665c1-8c13-42f0-9152-0753008853d7 | Fab Standard | запасной вариант босса |
| RamsterZ Free Anims Volume 1 | https://www.fab.com/listings/9319491d-0e91-422c-9b67-ad4bf6c01a02 | Fab Standard | возможные шаги и реакции, состав не проверен |
| Free Animations Pack (SoerGame) | https://www.fab.com/listings/9e93d929-36e8-45f9-b925-325db1b9385d | Fab Standard | состав не проверен |
| 100 RPG Fantasy SFX Pack | https://www.fab.com/listings/f5d46546-03be-4b15-886d-d5c847b935c5 | CC-BY, нужна атрибуция | удар по телу, сигнал опасной атаки |

## Поиск 2026-11-23: шаг и блок
Бесплатных клипов шага-уклонения в 4 стороны и стойки блока с мечом на Fab не найдено (запросы dodge, evade, block, parry, melee, sword, combat по типу animation).

| Что | Ссылка | Почему не установлено |
|---|---|---|
| Free Animation Pack (Gamma Studio) | https://www.fab.com/listings/8de31c5d-93bc-4bd4-9606-ca789ce91b99 | ходьба вперёд, назад, влево, вправо без оружия на скелете Manny; нужен ретаргетинг, руки без меча. Кандидат, если понадобится ходьба |
| Dynamic Falling & Rolling Animation Pack | https://www.fab.com/listings/68aca290-3b17-4acc-93f7-719d980f17f9 | перекаты, а не шаг; бесплатна только лицензия Personal |
| Free Animation Set (Raul Jaramillo) | https://www.fab.com/listings/f036035a-9edf-407a-99d3-4ef97924ddac | 3 клипа dash на месте, состав не уточнён; продавец запрещает использование для обучения ИИ, как и у METALLIC, жду решения |
