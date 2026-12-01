# Установка FableMenu

[English](install.md)

FableMenu работает с Fable: The Lost Chapters для PC, проверен на версии из Steam.

## Шаги

1. Скачайте последний `FableMenu-<версия>.zip` в [Releases](https://github.com/AGLamake/FableMenu/releases).
2. Откройте папку игры. В Steam: правой кнопкой по игре → Управление → Просмотреть локальные файлы.
3. Распакуйте туда весь архив, рядом с `Fable.exe`, и согласитесь на замену файлов, если спросят.

Запустите игру и нажмите `~`, чтобы открыть или закрыть меню.

<!-- Скриншот: docs/images/install-folder.png -->

## Что куда ложится

В папку игры попадают только два файла, всё остальное — в папке `FableMenu`:

```
Fable The Lost Chapters\
  dinput8.dll                  Ultimate ASI Loader, загружает плагин
  FableMenu.asi                само меню
  FableMenu\
    FableMenu.example.ini      все настройки с комментариями (меню его не читает)
    FableMenu.ini              ваши настройки — создаёт меню или вы сами
    user.ini                   настройки, изменённые в меню, выбранный язык
    FableMenu.log              лог
    data\                      списки объектов, существ и др.
    lang\ru\                   русский перевод (интерфейс и списки)
```

[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/) загружает плагины только из папки игры
(или `scripts\` / `plugins\`), поэтому `FableMenu.asi` должен лежать рядом с `Fable.exe`.

## Язык

Настройки → Меню → Язык. Английский встроен; каждая папка в `FableMenu\lang\` с файлом `lang.ini` — это язык.
Выбор сохраняется в `user.ini` и применяется сразу.

Свой перевод: скопируйте `FableMenu\lang\ru` в новую папку (например, `FableMenu\lang\de`), укажите название языка в
`lang.ini` → `[Info] name=` и переведите тексты. Списки без перевода показывают внутренние имена игры.
Подробно: [CONTRIBUTING.md](../../CONTRIBUTING.md#translations).

## Настройки

Скопируйте `FableMenu\FableMenu.example.ini` в `FableMenu\FableMenu.ini` и правьте его — или меню создаст файл само,
когда вы сохраните настройки. Самое полезное:

- `iMenuOpenKey` — клавиша открытия меню, [виртуальный код клавиши](https://learn.microsoft.com/ru-ru/windows/win32/inputdev/virtual-key-codes)
  (`0xC0` — `~`).
- `iFreeCameraKey*` — клавиши свободной камеры (по умолчанию цифровой блок).
- `bUseBuiltInWindowedMode`, `iDefaultXRes`, `iDefaultYRes` — оконный режим.
- `bDetailedLog` — `true` дописывает в `FableMenu.log` отладочные сообщения. Включайте, когда сообщаете о проблеме.

## Обновление

Распакуйте новый архив поверх старых файлов. `FableMenu\FableMenu.ini` и `FableMenu\user.ini` в архиве нет, так что
ваши настройки сохранятся.

**С версии, которая хранила файлы в папке игры** (до 2026-12): распакуйте архив и один раз запустите игру — меню
скопирует ваши старые `FableMenu.ini` и `fablemenu_user.ini` в `FableMenu\`. Потом удалите старые файлы из папки
игры: `FableMenu.ini`, `fablemenu_user.ini`, `fablemenu_lang.ini`, `fablemenu_log.txt` и списки `attack.csv`,
`brain.csv`, `building.csv`, `creature_animations.csv`, `creature_modes.csv`, `crt.csv`, `expressions.csv`,
`factions.csv`, `holysites.csv`, `obj.csv`, `player_modes.csv`, `quests.csv`, `weapons.csv`. Меню их больше не читает.

## Удаление

Удалите `FableMenu.asi` и папку `FableMenu`. `dinput8.dll` удаляйте, только если его не используют другие моды.

## Проблемы

- **Меню не открывается.** Проверьте, что `dinput8.dll` и `FableMenu.asi` лежат рядом с `Fable.exe`, а клавиша
  в `FableMenu\FableMenu.ini` та, что вы нажимаете.
- **Меню на английском.** Выберите язык: Настройки → Меню → Язык. Если его нет в списке — нет файла
  `FableMenu\lang\<код>\lang.ini`.
- **В списках внутренние имена (`OBJECT_…`).** У языка нет файлов списков в `FableMenu\lang\<код>\` или нет папки
  `FableMenu\data\`.
- **Игра вылетает при загрузке сохранения.** Закройте меню перед загрузкой.
- **Меню пропадает при скрытом интерфейсе.** Закройте меню и снова включите «Показывать HUD».
- **Что-то другое.** Включите `bDetailedLog`, повторите проблему и приложите `FableMenu\FableMenu.log`.
