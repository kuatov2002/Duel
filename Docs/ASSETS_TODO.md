# Ассеты, которые нужно добыть

Поиск по Fab проведён 2026-11-23 через MCP редактора, только бесплатные листинги. Ничего не установлено: установка на этапе 4. Содержимое листингов по описаниям не проверялось, если не сказано иное; перед установкой прочитать описание и лицензию.

Сейчас игра идёт на плейсхолдерах; замена только через Data Assets.

## Персонаж с мечом и анимациями (главный кандидат: Paragon)

Paragon-персонажи идут со своими мили-анимациями и эффектами, поэтому закрывают сразу три строки: тело, анимации, VFX. Лицензия Fab Standard (Personal/Professional), продавец Epic Games, поддержка до UE 5.8 (в 5.9 должны открыться, проверить при установке).

| Что | Ссылка | Зачем | Куда |
|---|---|---|---|
| Paragon: Kwang (мечник) | https://www.fab.com/listings/f4c67e92-b976-4b5b-ab9f-4c25b010f6f3 | игрок: одноручный меч | `Content/ParagonKwang` |
| Paragon: Greystone (меч и щит) | https://www.fab.com/listings/122fd7bf-6f12-4304-a930-cccbbacdaebc | босс или игрок: тяжёлый силуэт | `Content/ParagonGreystone` |
| Paragon: Yin | https://www.fab.com/listings/dc21702b-7f1e-4aa5-a747-78d519f5fb51 | запасной вариант игрока | `Content/ParagonYin` |
| Paragon: Khaimera | https://www.fab.com/listings/e7c665c1-8c13-42f0-9152-0753008853d7 | запасной вариант босса (два топора) | `Content/ParagonKhaimera` |
| Paragon: Terra | https://www.fab.com/listings/5ea6bcb6-e43e-4bbe-813f-c19d8c907565 | запасной вариант босса (топор и щит) | `Content/ParagonTerra` |

Риск: у Paragon нет готовых анимаций отражения, шага-уклонения в четыре стороны и добивания. Их придётся собирать из имеющихся клипов правкой play rate и нотифаев или брать из паков ниже с ретаргетингом.

## Анимации

| Что | Ссылка | Лицензия | Зачем |
|---|---|---|---|
| RamsterZ Free Anims Volume 1 | https://www.fab.com/listings/9319491d-0e91-422c-9b67-ad4bf6c01a02 | Fab Standard | возможные атаки и реакции, проверить состав |
| Free Animations Pack (SoerGame) | https://www.fab.com/listings/9e93d929-36e8-45f9-b925-325db1b9385d | Fab Standard | проверить состав |
| Free Animations Pack 2 (SoerGame) | https://www.fab.com/listings/223581b5-2619-4632-9762-0097a108e7a3 | Fab Standard | проверить состав |
| Free Animation Pack (Gamma Studio) | https://www.fab.com/listings/8de31c5d-93bc-4bd4-9606-ca789ce91b99 | Fab Standard | проверить состав |
| FREE Sword + Animation (Klippies) | https://www.fab.com/listings/32408edf-a782-41e8-8002-208ba200347d | CC-BY, нужна атрибуция в `CREDITS.md` | меч и анимация к нему |

Бесплатного пака именно с парированием, блоком и шагами поиск не нашёл. Если Paragon не хватит, запасной путь: Mixamo (нужен ваш логин Adobe) с ретаргетингом через IK Retargeter.

## Оружие (меши)

| Что | Ссылка | Лицензия |
|---|---|---|
| Samurai Sword (DrSavio) | https://www.fab.com/listings/cc00ed69-2a64-4d21-82a2-1cf8e3ba04f6 | Fab Standard |
| Dark Knight Longsword (DZTFIX Dreakow) | https://www.fab.com/listings/cc7c30c4-c2a8-42cd-88d3-92727f3a15ca | Fab Standard |
| Free Melee Weapon Pack (Tesseract Assets) | https://www.fab.com/listings/da6e582c-c12b-4768-b67f-8e248339c071 | Fab Standard |

## Звук

| Что | Ссылка | Лицензия | Зачем |
|---|---|---|---|
| Free Realistic Sword Sound Effects Pack (Modern Monkey Studios) | https://www.fab.com/listings/041c5773-f40e-4ae6-bb8b-8a3f36b20c27 | Fab Standard | металл о металл для Perfect и Late |
| METALLIC, 50 Impact Sound Effects (Dark Fantasy Studio) | https://www.fab.com/listings/dd15984f-4267-4bd5-81f0-ca106c3044ed | Fab Standard | удары по металлу, блок |
| 100 RPG Fantasy SFX Pack (Erwin's Studio) | https://www.fab.com/listings/f5d46546-03be-4b15-886d-d5c847b935c5 | CC-BY, нужна атрибуция | удар по телу, сигнал опасной атаки |

Куда: `Content/Duel/Audio`, назначить в `DA_Player` и `DA_Boss` (поле Feedback). Сейчас там сгенерированные тоны.

## VFX

| Что | Ссылка | Лицензия | Зачем |
|---|---|---|---|
| Sparks Embers (CGHOW) | https://www.fab.com/listings/48e20eb7-0812-4670-b206-44d3b5aa8a01 | Fab Standard | искры отражения |
| Niagara Slash (UE Game Work) | https://www.fab.com/listings/9baf4a11-d63a-4d9c-8ee1-bfedfd3eb696 | Fab Standard | следы оружия на активных кадрах |
| Easy Impact Frames (Vefects) | https://www.fab.com/listings/15cb7c95-3220-43fe-8d68-c67c73e83eba | Fab Standard | акцент на переломе стойки и добивании |

Сейчас исходы показываются вспышкой-сферой (`AOutcomeFlash`), цвет и размер в данных.

## Чего не нашлось бесплатно
- Пак анимаций меча с парированием, блоком, шагами в четыре стороны и добиванием.
- Музыка в два слоя для фаз: не искал, запланировано на этап 8.
