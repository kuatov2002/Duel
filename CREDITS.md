# Ассеты и лицензии

Сторонние паки с Fab **не лежат в репозитории** (папки в `.gitignore`): лицензия Fab разрешает использовать их в проекте, но не раздавать исходные файлы отдельно, а Greystone весит больше гигабайта. После клонирования их нужно установить заново; порядок ниже.

## Используется в игре

| Ассет | Источник | Лицензия | Где в проекте | Что используется |
|---|---|---|---|---|
| Paragon: Greystone | Epic Games, https://www.fab.com/listings/122fd7bf-6f12-4304-a930-cccbbacdaebc | Fab Standard License, бесплатно (Personal и Professional). Только для проектов на Unreal Engine. Товарный знак PARAGON нельзя использовать в названии и рекламе игры. | `Content/ParagonGreystone` | тело игрока, меч, клипы атак и реакций, AnimBP, искры и вспышка попадания |
| Paragon: Twinblast | Epic Games, https://www.fab.com/listings/9fa88852-5711-42e1-94fa-2491498a64da | Fab Standard License, бесплатно (Personal и Professional). Те же условия, что у Greystone. | `Content/ParagonTwinblast`; перенесённые клипы в `Content/Duel/Retargeted` | четыре клипа `Evade_*`, перенесённые на скелет Greystone: шаг-уклонение |
| GDH Anim Sample 5.7 | передан пользователем архивом `GDHAnimSample 5.7`; лицензию и страницу источника нужно уточнить у пользователя | не уточнена | `Content/GDHAnimSample`; копии клипов в `Content/Duel/Animations` | комбо одноручного меча для игрока, комбо двуручного меча для босса, меши `SM_Sword` и `SM_Katana` |
| Free Realistic Sword Sound Effects Pack | Modern Monkey Studios, https://www.fab.com/listings/041c5773-f40e-4ae6-bb8b-8a3f36b20c27 | Fab Standard License, бесплатно (Personal и Professional) | `Content/RealisticSwordSoundEffects` | звуки Perfect, Late и Guard |
| Манекены (Manny, Quinn), прототипные меши | шаблон Third Person, Unreal Engine 5.9 | Unreal Engine EULA | `Content/Characters`, `Content/LevelPrototyping` | больше не используются игроком; оставлены для будущего ретаргетинга |
| Базовые формы (куб, сфера) | контент движка | Unreal Engine EULA | `/Engine/BasicShapes` | куб-противник, вспышки исходов |
| Звук попадания по телу и три запасных звука исходов | сгенерированы `Scripts/MakePlaceholderSounds.py` | собственная работа | `SourceAudio`, `Content/Duel/Audio` | звук Hit |

## Установлено, но пока не подключено

| Ассет | Источник | Лицензия | Где | Зачем |
|---|---|---|---|---|
| Sparks Embers | CGHOW, https://www.fab.com/listings/48e20eb7-0812-4670-b206-44d3b5aa8a01 | Fab Standard License, бесплатно (Personal и Professional) | `Content/Sparks_Embers` | искры на Niagara для этапа полировки; сейчас искры берутся из Greystone |

## Рассмотрено и не установлено

| Ассет | Почему нет |
|---|---|
| METALLIC, 50 Impact Sound Effects (https://www.fab.com/listings/dd15984f-4267-4bd5-81f0-ca106c3044ed) | Продавец запрещает использовать пак как обучающие данные для ИИ. Установка этого не нарушает, но проект собирается ИИ-агентом, и я не стал брать пак с таким ограничением без вашего решения. Звуков меча хватает из пака выше. |
| Niagara Slash (https://www.fab.com/listings/9baf4a11-d63a-4d9c-8ee1-bfedfd3eb696) | Бесплатна только лицензия Personal, Professional платная. Какая из них вам положена, зависит от вашего дохода; следы оружия есть в Greystone. |

## Как восстановить паки после клонирования

1. Открыть проект в редакторе, войти в Fab.
2. Установить паки Greystone, звуков меча и Sparks Embers по ссылкам выше (или попросить агента: через MCP это вызовы `InstallFabListing`).
3. Выполнить в редакторе `Scripts/Editor/AddGreystoneWeaponSockets.py`: он ставит на меч сокеты `WeaponBase`, `WeaponMid`, `WeaponTip`.
4. Установить Paragon: Twinblast и выполнить `Scripts/Editor/RetargetEvades.py`: он переносит четыре клипа уклонения на Greystone в `Content/Duel/Retargeted`.
5. Ассеты действий (`Content/Duel/Actions`) уже лежат в репозитории и ссылаются на клипы Greystone и на перенесённые клипы; пересобирать их не нужно.
