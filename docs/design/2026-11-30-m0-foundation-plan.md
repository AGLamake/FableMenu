# M0 — фундамент: план работ

Выполнять по задачам, пункты отмечать `- [x]`.

**Цель:** превратить папку `d:\code\FableMenu_Lamake` в чистый репозиторий форка (история сохранена) с новой
раскладкой, проверками, CI, документацией, итогами ревью и настроенными параллельными сессиями.

**Подход:** сначала сохранить всю незакоммиченную работу, затем перенести `.git` форка в корень папки и
разложить файлы через `git mv` (история файлов сохраняется), всё чужое и тяжёлое — в игнорируемую `reference/`.
Поведение мода в M0 не меняется: пути, по которым мод ищет файлы в папке игры, остаются прежними
(меняются в M2), релизный архив раскладывает файлы как сейчас.

**Стек:** C++ / MSBuild (Win32, `.asi`), Python 3.10 (инструменты, pytest), GitHub Actions, parallel-kit.

**Дизайн:** `docs/design/2026-11-30-fablemenu-2-design.md`

## Общие ограничения

- Никаких упоминаний ИИ/ассистентов в коде, комментариях, документах, коммитах; никаких `Co-Authored-By`.
- Код и тексты — как написал бы автор: стиль проекта, короткие естественные комментарии на английском.
- Коммиты — короткие, на русском (`Перенос исходников в src/`, `Проверка CSV-данных`).
- История не переписывается: никаких `rebase`/`push --force` по `dev`/`master`. Push — только после
  подтверждения владельца.
- В git не попадают: exe, PDB, idb, `text.big`, сборка Anniversary, файлы parallel-kit, `CLAUDE.md`.
- Лицензия не добавляется (решение владельца).
- Поведение мода и имена файлов в папке игры (`fablemenu_lang.ini`, `fablemenu_user.ini`, `FableMenu.ini`,
  `*.csv` в корне игры) в M0 не меняются.

## Что проверить при ревью (не покрыто тестами задач)

1. После переноса `.git` — `git log --follow src/plugin/Menu.cpp` доходит до коммитов ermaccer (переносы
   распознаны как rename, а не delete+add). Проверка — шаг в задаче 3.
2. CSV с запятыми внутри кавычек (`"Ничего не появляется, сбоя нет"`) и BOM в начале файла — проверка данных не
   должна давать ложных ошибок. Тест — в задаче 4.
3. `fablemenu_lang.ini` в UTF-8 с BOM (первая строка `﻿[Preload]`) — проверка ключей должна видеть первую секцию.
   Тест — в задаче 4.
4. Сборка в CI без toolset `v145` на раннере — должна переключаться на доступный toolset, а не падать.
   Проверка — шаг в задаче 5.
5. Апрельские правки (`GetRegionThings` и др.) переживают перенос без потерь: после задачи 3 `git diff`
   между коммитом задачи 1 и `HEAD` по `src/` — только переименования путей. Проверка — шаг в задаче 3.

---

### Задача 0: подготовка окружения (владелец)

- [ ] **Шаг 1.** Установить Visual Studio Build Tools с C++ (на машине сейчас нет ни VS, ни MSBuild).
  Проект требует toolset `v145` (VS 2026). Пример: `winget install Microsoft.VisualStudio.BuildTools` и в
  установщике выбрать «Разработка классических приложений на C++» (MSVC v145, Windows SDK).
  Проверка: `"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`
  печатает путь.
- [ ] **Шаг 2.** Разрешить git работать с папками, созданными другим пользователем Windows (сейчас git
  отказывается: «dubious ownership»), — только для нужных путей:
  ```
  git config --global --add safe.directory D:/code/FableMenu_Lamake
  git config --global --add safe.directory D:/code/FableMenu_Lamake/FableMenu_lamake
  git config --global --add safe.directory "D:/code/FableMenu_Lamake-worktrees/*"
  ```
  Проверка: `git -C D:/code/FableMenu_Lamake/FableMenu_lamake status` работает без ошибки.

Если Build Tools пока не установлены — задачи 1–4 и 6–8 выполнимы, сборка проверяется только в CI (задача 5).

### Задача 1: сохранить незакоммиченную работу

**Файлы:** изменения в `FableMenu_lamake` (12 файлов, см. `git status`), `reference/upstream-notes.md` (новый,
локальный).

- [ ] **Шаг 1.** В `FableMenu_lamake` на ветке `dev`: `git add -A FableMenu` и коммит `Правки апреля:
  поиск объектов региона, доработки Thing/World/IniReader`. `.vs/`, `Debug/`, `Release/`, `x64/` не добавлять.
- [ ] **Шаг 2.** Сравнить клон апстрима `FableMenu/` (локальные правки + неотслеживаемые `utils/CsvReader.*`,
  `FableMenu.ini`, `CppProperties.json`) с форком: `git diff --no-index` по `FableMenu/FableMenu` и
  `FableMenu_lamake/FableMenu`. Всё, чего нет в форке, перечислить в `reference/upstream-notes.md`
  (файл, что за правка, нужна ли).
- [ ] **Шаг 3.** Сравнить `../Menu.cpp` (19.03) с историей `Menu.cpp` форка — если в нём есть код, которого нет
  ни в одном коммите, дописать в тот же файл заметок.
- [ ] **Шаг 4.** Спросить владельца и после подтверждения `git push origin dev`.

### Задача 2: вынести чужое и тяжёлое в `reference/`

**Файлы:** создаётся `d:\code\FableMenu_Lamake\reference\`.

- [ ] **Шаг 1.** Переместить в `reference/`: `Fable.pdb`, `ego_r.exe.idb`, `Fable_Anniversary-2013-02-25/`,
  `FableMenu/` → `reference/upstream/`, `Menu.cpp` → `reference/old/Menu-2026-03-19.cpp`, `FableMenu.zip` →
  `reference/old/`, `ida.exe — ярлык.lnk`, `Синтаксис Ассемблера.txt`.
- [ ] **Шаг 2.** Добавить `reference/README.md` (локальный): что лежит, откуда, что из этого искать в
  `D:\code\Fable2D` (`codemap/`, `reference/FableDecomp`, `ghidra/`, `docs/catalog/text*`, тестовая игра).
- [ ] **Шаг 3.** Проверка: в корне `d:\code\FableMenu_Lamake` остались только `FableMenu_lamake/`, `docs/`,
  `reference/`.

### Задача 3: перенос корня и новая раскладка

**Файлы:**
- Перенос: `FableMenu_lamake/.git` → `.git`, все отслеживаемые файлы форка → корень.
- `git mv`: `FableMenu/*` → `src/*` (включая `FableMenu.vcxproj`, `.filters`, `.rc`, `resource.h`);
  `*.csv` → `data/`; `fablemenu_lang.ini` → `lang/ru.ini`; `FableMenu.ini` → `data/FableMenu.ini`.
- Удалить из git: `.idea/`, `language.ini` (старая версия перевода, 343 строки против 926 —
  перед удалением убедиться, что в нём нет ключей, отсутствующих в `fablemenu_lang.ini`; если есть — в заметки).
- Изменить: `FableMenu.sln` (путь `src\FableMenu.vcxproj`), `src/FableMenu.vcxproj` (выходные каталоги
  `$(SolutionDir)build\$(Configuration)\`, промежуточные `$(SolutionDir)build\obj\$(Configuration)\`),
  `.gitignore` (добавить `reference/`, `build/`, `.idea/`, `.parallel/`, `CLAUDE.md`, `*.aps`).
- `CppProperties.json` — оставить, если пути в нём рабочие после переноса, иначе удалить.

- [ ] **Шаг 1.** Перенести `.git` и рабочие файлы форка в корень (все отслеживаемые файлы, затем удалить пустую
  `FableMenu_lamake/` вместе с её `Debug/`, `Release/`, `x64/`, `.vs/` — это артефакты сборки).
  Проверка: `git status` в корне — чисто, кроме `docs/` (не отслеживается).
- [ ] **Шаг 2.** `git mv` по списку выше, правка `.sln`, `.vcxproj`, `.gitignore`. Коммит `Новая структура
  репозитория`.
- [ ] **Шаг 3.** Проверка истории: `git log --follow --oneline src/plugin/Menu.cpp | tail -3` показывает
  коммиты ermaccer; `git diff <коммит задачи 1> HEAD -M --stat -- src` — только переименования.
- [ ] **Шаг 4.** Сборка: `MSBuild FableMenu.sln /p:Configuration=Release /p:Platform=Win32` → `build\Release\FableMenu.asi`.
- [ ] **Шаг 5.** Добавить `docs/design/` (этот план и дизайн) коммитом `Документы дизайна`.

### Задача 4: проверки данных и переводов

**Файлы:** создать `tools/check_data.py`, `tools/check_lang.py`, `tools/tests/test_check_data.py`,
`tools/tests/test_check_lang.py`, `tools/requirements-dev.txt` (`pytest`).

**Интерфейсы (используют задачи 5 и 8):**
- `check_data.py [data_dir]` — код выхода 0/1, ошибки построчно `файл:строка: текст`.
  Внутри `check_csv(path: Path) -> list[str]`.
- `check_lang.py [lang_dir]` — код выхода 0/1. Внутри `parse_ini(path: Path) -> dict[str, dict[str, str]]`
  и `compare_langs(base: dict, other: dict) -> list[str]` (отсутствующие/лишние ключи, разные плейсхолдеры
  `%d`, `%s`, `%.2f`…).

Правила `check_csv`: файл читается в UTF-8 (BOM допустим); у всех строк одинаковое число колонок (по модулю
кавычек, модуль `csv`); первая колонка — целое, без повторов; второй колонки (внутреннее имя) не пусто.
Правила `parse_ini`: UTF-8 с BOM; строки `;` — комментарии; повтор ключа в секции — ошибка.
`compare_langs` в M0 вызывается, только если в `lang/` больше одного файла.

- [ ] **Шаг 1. Тесты** (`tools/tests/`, файлы-образцы во временной папке через `tmp_path`):
  - `test_csv_quoted_comma_ok` — строка `288,OBJECT_TREE_TEMPLATE,Шаблон дерева,"Ничего не появляется, сбоя нет",0`
    при 5 колонках → `[]`;
  - `test_csv_bom_ok` — тот же файл с BOM → `[]`;
  - `test_csv_duplicate_id` — два раза id `125` → одна ошибка с номером второй строки;
  - `test_csv_wrong_columns` — строка с 4 колонками среди 5-колоночных → ошибка;
  - `test_ini_bom_first_section` — файл `\ufeff[Preload]\nnot_ready=x` → `{"Preload": {"not_ready": "x"}}`;
  - `test_ini_duplicate_key` — повтор ключа → исключение `ValueError` с именем ключа;
  - `test_compare_missing_key` и `test_compare_placeholder_mismatch` (`"%d шт"` против `"%s pcs"`).
- [ ] **Шаг 2.** `python -m pytest tools/tests -q` — падают (модулей нет).
- [ ] **Шаг 3.** Написать `check_data.py`, `check_lang.py`.
- [ ] **Шаг 4.** `python -m pytest tools/tests -q` — проходят; `python tools/check_data.py data` и
  `python tools/check_lang.py lang` на реальных файлах — 0. Реальные ошибки в данных не чинить молча:
  перечислить в отчёте ревью (задача 7), а проверку временно не ослаблять.
- [ ] **Шаг 5.** Коммит `Проверки данных и перевода`.

### Задача 5: сборка и CI

**Файлы:** создать `tools/build.ps1`, `tools/package.py`, `.github/workflows/build.yml`,
`.github/workflows/release.yml`.

**Интерфейсы:**
- `tools/build.ps1 [-Configuration Release] [-Toolset v145]` — находит MSBuild через `vswhere`, собирает
  Win32; если указанного toolset нет — берёт установленный (`/p:PlatformToolset=...`) и пишет об этом.
  Код выхода MSBuild.
- `tools/package.py --asi build/Release/FableMenu.asi --loader <dinput8.dll> --out dist/FableMenu-<версия>.zip`
  — архив в раскладке «как сейчас» (всё в корень игры: `dinput8.dll`, `FableMenu.asi`, `FableMenu.ini`,
  `fablemenu_lang.ini` из `lang/ru.ini`, `*.csv` из `data/`). Версия — из `FABLEMENU_VERSION` в
  `src/plugin/Menu.h`. `dinput8.dll` (Ultimate ASI Loader) — скачивается в CI с релизов
  ThirteenAG/Ultimate-ASI-Loader (Win32), в репозиторий не кладётся.

- [ ] **Шаг 1.** Тест `tools/tests/test_package.py::test_layout` — архив из фиктивных файлов содержит ровно
  ожидаемые имена в корне; `test_version_from_header` — из строки `#define FABLEMENU_VERSION "0.6.1 (FRC)"`
  → `0.6.1`.
- [ ] **Шаг 2.** Реализовать, тесты проходят.
- [ ] **Шаг 3.** `build.yml`: `windows-latest`, push/PR в `dev`/`master` → `microsoft/setup-msbuild`,
  `tools/build.ps1`, pytest, `check_data.py`, `check_lang.py`, артефакт `FableMenu.asi`.
- [ ] **Шаг 4.** `release.yml`: тег `v*` → сборка, `package.py`, черновик GitHub Release с архивом.
- [ ] **Шаг 5.** Локально: `powershell -File tools/build.ps1` → `build\Release\FableMenu.asi` (если Build Tools
  установлены). Коммит `Сборка и CI`. Проверка CI — после push (задача 9).

### Задача 6: оформление репозитория

**Файлы:** `README.md` (переписать, en), `README.ru.md`, `CONTRIBUTING.md`, `CHANGELOG.md`, `.editorconfig`,
`.clang-format`, `docs/players/install.md`, `docs/players/install.ru.md`, `docs/dev/build.md`,
`docs/dev/research.md` (каркас: какие материалы нужны и где их взять — без самих файлов игры).

- README: что это (1 абзац), скриншот (места под картинки `docs/images/` — снимки делает владелец), установка
  в 3 шага, возможности списком, известные проблемы (из текущего README), авторы: ermaccer — автор,
  beqwit, unveler — участники апстрима, FRC — перевод и эта версия; ссылка на апстрим. Без раздела лицензии.
- CONTRIBUTING: сборка (`tools/build.ps1`), проверки (`pytest`, `check_*`), стиль, формат коммитов, как
  добавить перевод (`lang/<код>.ini`), ветки `dev`/`master`.
- `.clang-format`: стиль апрельского переформатирования `Menu.cpp` (LLVM, отступ 2, `{` на той же строке).
  Массово не переформатировать — только изменяемые файлы.
- CHANGELOG: `0.6.1 (FRC)` — что сделано в форке по сравнению с апстримом (по текущему README и истории);
  `Unreleased` — перестройка репозитория, CI.

- [ ] **Шаг 1.** Написать файлы. Проверка: `grep -riE "claude|anthropic|\bai\b|ИИ|нейросет" README* CONTRIBUTING.md
  CHANGELOG.md docs/` — пусто.
- [ ] **Шаг 2.** Коммит `Оформление репозитория`.

### Задача 7: ревью кода и UI/UX

**Файлы:** `docs/design/2026-12-code-review.md`, `docs/design/2026-12-ux-review.md`.

- [ ] **Шаг 1. Код.** Пройти весь `src/` (кроме `imgui/`, `minhook/`): вылеты (разыменование без проверок,
  вызовы в неподходящем состоянии игры — например, загрузка сохранения при открытом меню), утечки,
  мёртвый код, дубли (`Database.cpp` — захардкоженные списки против `data/*.csv`), глобальное состояние,
  потоки, обработка ошибок чтения файлов. Каждая находка: файл:строка, что не так, сценарий, предложение,
  серьёзность. Плюс ошибки данных из задачи 4.
- [ ] **Шаг 2. UI/UX.** По коду вкладок (`Draw*Tab`) и, если получится, по скриншотам из тестовой игры
  `D:\code\Fable2D\Fable The Lost Chapters`: структура вкладок и их наполнение (карта), опасные действия без
  подтверждения, пункты, роняющие игру, непоследовательные виджеты, перегруженные экраны, отсутствие поиска,
  непереведённые строки. Итог — предложение новой структуры меню (текстовый набросок) и список проблем.
- [ ] **Шаг 3.** Коммит `Ревью кода и интерфейса`. Показать оба документа владельцу.

### Задача 8: параллельные сессии и roadmap

- [ ] **Шаг 1.** `python D:/code/parallel-kit/install.py D:/code/FableMenu_Lamake --base dev --remote origin --map docs/MAP.md`.
- [ ] **Шаг 2.** `.parallel/config.json`: `checks` — `powershell -File tools/build.ps1`,
  `["{python}", "-m", "pytest", "tools/tests", "-q"]`, `["{python}", "tools/check_data.py", "data"]`,
  `["{python}", "tools/check_lang.py", "lang"]`; `map.sources` — `["src", "tools"]`, `map.skip` — добавить
  `imgui`, `minhook`.
- [ ] **Шаг 3.** `CLAUDE.md` проекта (локальный): что за проект, раскладка, правила (общие ограничения выше),
  где материалы (`reference/`, `D:\code\Fable2D`), команды. Ручная часть `docs/MAP.md`: где что в `src/`.
- [ ] **Шаг 4.** Вехи M1 «Локализация», M2 «Установка», M3 «Интерфейс», M4 «Отладочный код и инструменты»
  (M3 после M1). Задачи — из разделов 6.2–6.5 дизайна и находок задачи 7, по одной области на задачу,
  с критериями готовности и уровнем. `python scripts/roadmap.py check` — без ошибок.
- [ ] **Шаг 5.** Проверить, что `git status` чистый: файлы parallel-kit не попали в индекс.

### Задача 9: публикация

- [ ] **Шаг 1.** Показать владельцу итог (`git log --oneline origin/dev..dev`), после подтверждения
  `git push origin dev`.
- [ ] **Шаг 2.** Убедиться, что `build.yml` в GitHub Actions прошёл (`gh run list --branch dev`). Если нет —
  чинить и повторять.
