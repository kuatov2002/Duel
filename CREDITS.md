# Ассеты и лицензии

Сторонние паки с Fab **не лежат в репозитории** (папки в `.gitignore`): лицензия Fab разрешает использовать их в проекте, но не раздавать исходные файлы отдельно, а Greystone весит больше гигабайта. После клонирования их нужно установить заново; порядок ниже.

## Используется в игре

| Ассет | Источник | Лицензия | Где в проекте | Что используется |
|---|---|---|---|---|
| Sword Animation Pack (папка `SwordAni65b3b126bd57V1`) | передан пользователем, `Downloads/UnrealAnims` | уточнить у пользователя (пак с Fab/Marketplace) | `Content/Sword_Animations`; перенос на Manny в `Content/Duel/Anims/Player` | все клипы игрока, меч `Sword` |
| GreatSword Animset | передан пользователем, `Downloads/UnrealAnims` | уточнить у пользователя | `Content/GreatSword`; перенос в `Content/Duel/Anims/Boss` | все клипы босса, оружие `GreatSword_01` |
| Free Realistic Sword Sound Effects Pack | Modern Monkey Studios, https://www.fab.com/listings/041c5773-f40e-4ae6-bb8b-8a3f36b20c27 | Fab Standard License, бесплатно | `Content/RealisticSwordSoundEffects` | звуки Perfect и Late |
| Free Game Sound Effects Starter Pack - 65 Free Sounds | Tiny Bat Products, https://www.fab.com/listings/c00b1073-0f0b-42be-a049-fc4c22d0243f | Fab Standard License, бесплатно | `Content/FreeGameSoundsVol1` | свисты, шаги, пробитие, добивание |
| Free Game Sound Effects Sampler - 33 Sounds from 12 Packs | Outta This World Audio, https://www.fab.com/listings/41e52f11-7620-464b-b0d6-490260eec914 | Fab Standard License, бесплатно | `Content/FreeSampler` | удар по блоку и по телу, сигнал опасной атаки, лечение |
| Sparks Embers | CGHOW, https://www.fab.com/listings/48e20eb7-0812-4670-b206-44d3b5aa8a01 | Fab Standard License, бесплатно | `Content/Sparks_Embers` | искры стали о сталь, искры лечения |
| Манекен UE5 Manny | шаблон Third Person, Unreal Engine 5.9 | Unreal Engine EULA | `Content/Characters` | тела обоих бойцов |

Остальные паки из `Downloads/UnrealAnims` (Hammer, Katana, BossAnimationsPack, Bossy Enemy, Brutal axe & shield, GreatDualBlade, Sword sheath) скопированы в `Content` только для сравнения (`Docs/PackComparison`) и в бою не используются.

## Больше не используется в бою

Paragon Greystone, Paragon Twinblast, GDH Anim Sample, клипы шаблона: остались на диске, ничего в бою на них не ссылается. Куб-противник и `L_Greybox` оставлены только для старых тестов.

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
