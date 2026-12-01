# Папка FableMenu и переводы по папкам — план

**Цель:** всё, кроме `dinput8.dll` и `FableMenu.asi`, лежит в `FableMenu\`; переводы — папками
`FableMenu\lang\<код>\`, меню предлагает все найденные языки.

**Архитектура:** общие данные списков (`data\*.csv`) отделены от текста (`lang\<код>\*.csv`); путь к папке мода
строится от пути `.asi`; язык — строковый код в `user.ini`, `en` встроен.

**Стек:** C++/MSBuild (Win32), Python 3.10 + pytest, GitHub Actions.

**Дизайн:** `docs/design/2026-12-01-folder-layout-design.md`

## Общие ограничения
- Раскладка, форматы, правила выбора языка и перехода — дословно из дизайна.
- Мод не удаляет файлы игрока; неполный перевод не роняет игру и не прячет флаги сбоя; английский без файлов.
- Код — в стиле окружающего, clang-format только на изменённые строки; коммиты `feat(area): …` по-русски.

## Где что может сломаться (Review Focus)
1. Папка языка без `lang.ini` или без части CSV — язык не показывается / недостающие названия = внутренние имена, без падения.
2. `user.ini` указывает на удалённую папку языка — английский, без падения.
3. Обновление со старой версии: свой `FableMenu.ini` в корне копируется один раз и потом не перезаписывается.
4. CSV перевода с BOM, кавычками, строками, которых нет в данных, — читается; лишние строки — ошибка проверки, в игре игнор.
5. Повтор внутреннего имени в CSV перевода — ошибка проверки; в игре берётся первая строка.

---

### Задача 1 (P1-07, область `data`): разделение CSV и папка `lang/ru`

**Файлы:** `data/*.csv` (новый формат), `lang/ru/lang.ini` (из `lang/ru.ini`, + `[Info] name=Русский`),
`lang/ru/<список>.csv`, `tools/check_data.py`, `tools/check_lang.py`, `tools/compare_names.py`, тесты,
`.github/workflows/build.yml`, `CONTRIBUTING.md` (раздел про перевод), `docs/design/` — дизайн и этот план.

**Интерфейсы:**
- `check_data.py [data_dir] [--lang lang_dir]`; `check_data_csv(path) -> list[str]`: id целое, уникальное;
  внутреннее имя не пустое, уникальное; 2–4 колонки; crash/limited ∈ {"", "0", "1"}.
  `check_lang_csv(path, known: set[str]) -> list[str]`: имя есть в `known`, не повторяется, перевод не пустой.
  Для каждой `lang/*/` каждый CSV должен иметь пару в `data/`.
- `check_lang.py [lang_dir] [--src src]`: читает `lang/*/lang.ini`; `[Info] name` обязателен; секция `[Info]`
  не участвует в сверке с кодом и между языками.
- `compare_names.load_csv_names(data_dir: Path, lang_dir: Path) -> dict[str, tuple[str, str]]` (текущий перевод из
  `lang/ru`).

- [ ] Тесты: `test_data_csv_ok`, `test_data_csv_bad_flag`, `test_data_csv_duplicate_internal`,
  `test_lang_csv_unknown_name` (Review Focus 4), `test_lang_csv_duplicate_name` (5), `test_lang_csv_bom_quoted_ok` (4),
  `test_lang_without_data_file`, `test_ini_info_name_required`, `test_info_section_ignored_by_src`;
  `compare_names` — фикстуры в новом формате.
- [ ] Запуск — падают.
- [ ] Миграция данных одноразовым скриптом вне репозитория: `id,имя,перевод,заметка,crash,limited` →
  `data/x.csv`: `id,имя[,crash[,limited]]`, `lang/ru/x.csv`: `имя,перевод[,заметка]`; повторы в `quests.csv` схлопнуть.
  Проверка: число записей до/после совпадает (кроме 2 повторов), `git diff --stat`.
- [ ] Реализация инструментов; `pytest`, `check_data.py data --lang lang`, `check_lang.py lang --src src` — 0
  (`--src` пока может ругаться на код — код меняется в задаче 2; допустимо только `[Info]`-независимое).
- [ ] CI-шаг и CONTRIBUTING под новые пути. Коммиты.

### Задача 2 (P1-08, область `core`): мод читает `FableMenu\`, языки из папок

**Файлы:** `src/utils/CsvReader.cpp`, `src/utils/IniReader.*`, `src/gui/log.cpp`, `src/plugin/Settings.*`,
`src/plugin/Menu.cpp`, `lang/ru/lang.ini` (новые ключи).

**Интерфейсы:**
- Пути: `CIniReader(char*)` уже строит путь от папки `.asi` — имена файлов становятся `"FableMenu\\FableMenu.ini"`,
  `"FableMenu\\user.ini"`, `"FableMenu\\lang\\<код>\\lang.ini"`. `CCsvReader(name, false)` — от папки `.asi`
  (`__ImageBase`), не от `Fable.exe`. Лог — `FableMenu\FableMenu.log`.
- `struct eLanguageInfo { std::string code; std::string name; };`
  `std::vector<eLanguageInfo> FindLanguages()` — `English` (`en`) + каждая `FableMenu\lang\*\` с `lang.ini`
  (имя из `[Info] name`, иначе папка), по имени папки.
- `eSettingsManager::language` (`std::string`) вместо `iLanguage`; правила по умолчанию и fallback — из дизайна.
- `GetLang().SetLanguage(const std::string& code)` — сбрасывает кеш строк; `LoadAllDictionaries()` — данные из
  `FableMenu\data\`, названия/заметки из `FableMenu\lang\<код>\`; при `en` или отсутствии строки — внутреннее имя.
- Переход: при старте, если нет `FableMenu\FableMenu.ini`/`FableMenu\user.ini`, а в корне есть
  `FableMenu.ini`/`fablemenu_user.ini` — `CopyFileA(..., TRUE)` (не перезаписывать).

- [ ] Реализация; сборка `tools/build.ps1` — OK; `check_lang.py lang --src src` — 0.
- [ ] Ручная проверка в игре (тестовая копия, свой `.asi` сохранить): Review Focus 1–3, переключение ru↔en без
  перезапуска, флаги сбоя в English, список языков с пустой папкой `lang\xx\`.
- [ ] Коммиты.

### Задача 3 (P1-09, область `build`): архив, релиз, документация

**Файлы:** `tools/package.py`, `tools/tests/test_package.py`, `.github/workflows/release.yml`, `README*.md`,
`docs/players/install*.md`, `CHANGELOG.md`.

**Интерфейсы:** `archive_files(asi, loader, root) -> dict[str, Path]` — ключи: `dinput8.dll`, `FableMenu.asi`,
`FableMenu/FableMenu.ini`, `FableMenu/data/<x>.csv`, `FableMenu/lang/<код>/lang.ini`, `FableMenu/lang/<код>/<x>.csv`.

- [ ] `test_layout` под новые ключи (+ второй язык `lang/xx/` попадает в архив) — падает → реализация → проходит.
- [ ] Инструкции: установка, обновление со старой версии (какие файлы из корня удалить), как добавить свой язык.
  CHANGELOG `Unreleased`.
- [ ] Коммиты. После — P1-06 (релиз) зависит от P1-07…P1-09.
