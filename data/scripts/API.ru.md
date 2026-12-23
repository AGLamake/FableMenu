# Lua API FableMenu

Скрипты запускаются из консоли и из `FableMenu\scripts`, нужен режим разработчика.

- Значение — свойство: `hero.health = 500`. Действие — метод, вызывается через `:`: `hero:give("OBJECT_APPLE_RED_01", 3)`.
- `true` всегда значит «есть» или «включено».
- Время суток — в часах (`13.5`), длительность — в секундах, углы — в градусах, доля — число, где `1` это 100%.
- Точка — `{x=, y=, z=}`, цвет — `{r=, g=, b=}` от 0 до 1. Прочитанное значение — копия.
- `объект:reset("имя")` возвращает игровое значение.
- Набор читается как `набор.id`, `набор["id"]`, `набор:list()` или `for id, e in pairs(набор)`. Увидеть id: `for id, e in pairs(hero.abilities) do print(id, e.name) end`.
- `x:info("имя")` — тип, пределы и варианты, `x:available("имя")` — можно ли сейчас, `x:options("имя")` — значения выбора. `help(x)` печатает то же.
- Ошибка — таблица с `code` (`no_hero`, `gone`, `unavailable`, `not_found`, `bad_value`, `out_of_range`, `read_only`, `busy`) и `message`; ловится через `pcall`.
- Скрипты не меняют сохранённые настройки игрока, это делает только `menu`.

## Функции

| Имя | Что делает |
|---|---|
| `help([name])` | модули и функции или описание одной из них |
| `print(...)` | пишет в консоль и в лог |
| `notify(text)` | сообщение на экране |
| `wait(seconds)` | приостанавливает задачу, игра идёт дальше |
| `wait_frames([count])` | приостанавливает задачу на несколько кадров |
| `spawn(fn)` | запускает функцию как новую задачу |
| `tasks()` | список задач |
| `stop(id or name)` | останавливает задачи |
| `stopall()` | останавливает все остальные задачи |
| `on(event, fn)` | вызывает fn(e) по событию: load, region, hour, hero_death, quest, combat, hit, use, death, pickup, xp |
| `off(id)` | убирает обработчик on() |
| `run(name, ...)` | запускает скрипт из FableMenu\scripts |
| `require(name)` | подключает скрипт из FableMenu\scripts как модуль |
| `bind(key, fn or code or script)` | выполняет это по нажатию клавиши |
| `unbind(key)` | убирает бинд |
| `binds()` | список биндов |
| `native.read(address, type)` | читает память |
| `native.write(address, type, value)` | пишет в память |
| `native.call(address, convention, result, ...)` | вызывает функцию игры |
| `native.hook(address, convention, signature, fn)` | вызывает fn вместо функции, возвращает номер |
| `native.unhook(id)` | снимает перехват |
| `call_original(...)` | в перехвате: вызывает функцию, без аргументов со своими |

## События

`on(событие, fn)` вызывает `fn(e)`; `on("use", что, fn [, вместо])` — только для одного объекта.

| Имя | Поля e | Что делает |
|---|---|---|
| `load` |  | загружено сохранение |
| `region` | region, previous | герой в другом регионе |
| `hour` | hour | начался новый час |
| `hero_death` |  | герой погиб |
| `quest` | id, quest, status, previous | изменился квест; quest пуст, если квеста нет в списке меню |
| `combat` | fighting | начался или кончился бой |
| `use` | thing | герой использует предмет или объект |
| `hit` | target, attacker, damage, cancel | перед уроном; damage и cancel можно менять |
| `death` | target, killer | существо погибло |
| `pickup` | item, creature, cancel | перед подбором; можно поставить cancel |
| `xp` | kind, amount, cancel | перед получением опыта; amount и cancel можно менять |

## thing — Thing

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `thing.health` | num |  | здоровье |
| `thing.max_health` | num |  | предел здоровья |
| `thing.pos` | vector |  | место {x, y, z} |
| `thing.definition` | text | только чтение | имя определения объекта |
| `thing.name` | text | только чтение | название, как в меню |
| `thing.valid` | bool | только чтение | false, когда объекта больше нет |
| `thing.map_mark` | bool |  | красная точка на миникарте |
| `thing:bring()` |  |  | переносит объект к герою |
| `thing:teleport_hero()` |  |  | переносит героя к объекту |
| `thing.hidden` | bool | меняет сохранение | игра не показывает и не трогает объект |
| `thing.physics` | bool |  | двигает ли объект физика |
| `thing.facing` | vector |  | куда смотрит |
| `thing.up_direction` | vector |  | куда направлен верх |
| `thing:open_door()` |  |  | открывает дверь |
| `thing:close_door()` |  |  | закрывает дверь |
| `thing:take()` |  |  | переносит объект в инвентарь героя |
| `thing:delete()` |  | меняет сохранение | убирает объект насовсем |
| `thing:play_sound(name [, volume])` |  |  | проигрывает звук на объекте, громкость от 0 до 1, возвращает его |
| `thing.text` | text | reset() | что на нём написано |
| `thing.container` | Container |  | содержимое, nil, если объект ничего не хранит |
| `thing.look` | Look |  | как выглядит объект |
| `thing.light` | ThingLight |  | свет объекта, nil без него |

## thing.container — Container

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `thing.container.chest` | bool | только чтение | сундук ли это |
| `thing.container.open` | bool |  | открыт ли сундук |
| `thing.container.gold` | int |  | золото внутри |
| `thing.container:items()` |  |  | что лежит внутри |
| `thing.container:add(definition)` |  |  | кладёт предмет |
| `thing.container:remove(definition)` |  |  | вынимает предмет |
| `thing.container.keys` | int | reset() | сколько ключей просит этот сундук |
| `thing.container.kind_keys` | int | reset() | сколько ключей просят сундуки этого вида |

## thing.look — Look

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `thing.look.size` | num |  | размер, от 0.3 до 2.5 |
| `thing.look.opacity` | num |  | от 0 до 1 |
| `thing.look.tint` | color |  | оттенок |
| `thing.look.glow` | bool |  | обводка |
| `thing.look.glow_color` | color |  | цвет обводки |
| `thing.look.eyes` | choice(@eyes) | ждёт | глаза существа |
| `thing.look.model` | int | ждёт, reset() | номер модели |
| `thing.look:weapon_models(slot)` |  |  | модели для оружия в back1, back2, right, left или both |
| `thing.look:set_weapon_model(slot, model)` |  | ждёт | меняет модель оружия, 0 — вернуть свою |

## thing.light — ThingLight

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `thing.light.on` | bool |  | включён ли |
| `thing.light.inner` | num |  | внутренний радиус, от 0 до 20 |
| `thing.light.outer` | num |  | внешний радиус, от 0 до 50 |
| `thing.light.color` | color |  | цвет |

## creature — Creature : Thing

Всё, что есть у Thing.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `creature.speed` | num |  | множитель скорости действий, больше нуля |
| `creature.killable` | bool |  | можно ли убить существо |
| `creature.attitude` | Attitude |  | как существо относится к герою |
| `creature:kill()` |  | меняет сохранение | убивает существо |
| `creature:opinion(kind)` |  |  | что существо думает о герое, вид от 0 до 4 |
| `creature:post_deed(deed, recipient)` |  |  | сообщает другому существу о поступке |
| `creature.dead` | bool | только чтение | мёртвое существо или тело |
| `creature.enemy` | bool |  | враг ли герою |
| `creature.ally` | bool | только чтение | на стороне ли героя |
| `creature:replace()` |  | меняет сохранение | на месте тела появляется новое существо того же вида |
| `creature.bodyguard` | bool | меняет сохранение | ходит с героем |
| `creature:stop_action()` |  |  | прерывает то, что делает |
| `creature.name_shown` | bool |  | показано ли имя над головой |
| `creature.own_name` | text | reset() | своё имя над головой |
| `creature.group` | choice(@npc_group_choices) |  | группа персонажей, none — убрать из группы |
| `creature.death_xp` | int | reset() | опыт за убийство этого |
| `creature.kind_death_xp` | int | reset() | опыт за убийство любого такого же |
| `creature.faction` | choice(@factions) |  | фракция |
| `creature.brain` | choice(@brains) | меняет сохранение | как существо соображает |
| `creature.combat_style` | choice(@combat_styles) |  | как существо дерётся |
| `creature.fixed_attitude` | choice(@attitudes) |  | закреплённое отношение, game — меняется как обычно |
| `creature:set_opinion(kind, value)` |  |  | задаёт, что оно думает о герое: вид от 0 до 4, значение от -1 до 1 |
| `creature:forget_hero()` |  |  | забывает поступки героя |
| `creature:hero_deed(deed)` |  |  | герой совершает поступок в адрес этого существа |
| `creature:deeds()` |  |  | поступки, которые принимает hero_deed |
| `creature.hands` | Hands |  | что в руках, nil у того, кто ничего не держит |
| `creature:fight_with(weapon)` |  |  | теперь дерётся этим оружием |
| `creature:own_weapons()` |  |  | возвращает своё оружие |
| `creature.marriage` | Marriage |  | брак |
| `creature:animate(name [, options])` |  | ждёт | проигрывает анимацию, {loop=, physics=, movement=, look=, freeze=, wait=, priority=, repeats=} |
| `creature.modes` | CreatureModes |  | режимы существа |

## creature.attitude — Attitude

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `creature.attitude.id` | text | только чтение | номер отношения |
| `creature.attitude.name` | text | только чтение | название отношения |

## creature.hands — Hands

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `creature.hands.right` | choice(@hold_choices) |  | правая рука |
| `creature.hands.left` | choice(@hold_choices) |  | левая рука |
| `creature.hands.back1` | choice(@hold_choices) |  | первое место за спиной, только оружие |
| `creature.hands.back2` | choice(@hold_choices) |  | второе место за спиной, только оружие |
| `creature.hands:hold_both(item)` |  |  | оружие в обе руки |

## creature.marriage — Marriage

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `creature.marriage.marriageable` | bool | только чтение | может ли герой жениться на этом персонаже |
| `creature.marriage:make_marriageable()` |  | меняет сохранение | разрешает брак с этим персонажем |
| `creature.marriage:marry()` |  |  | заключает брак с героем |
| `creature.marriage:divorce()` |  |  | развод |
| `creature.marriage:have_sex()` |  |  | близость с героем |
| `creature.marriage.dowry` | int | reset() | приданое группы персонажа |
| `creature.marriage.game_dowry` | int | только чтение | приданое группы в игре |
| `creature.marriage.own_dowry` | int | reset() | сколько приносит этот персонаж |
| `creature.marriage:take_dowry_of(group)` |  |  | приносит приданое другой группы, по её номеру |

## creature.modes — CreatureModes

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `creature.modes:add(mode)` |  |  | включает режим |
| `creature.modes:remove(mode)` |  |  | выключает режим |
| `creature.modes:reset()` |  |  | выключает все режимы |

## hero — Hero : Creature

Всё, что есть у Creature.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.pos` | vector |  | Где герой стоит в мире: X, Y и высота. |
| `hero.speed` | num |  | Во сколько раз быстрее идёт вся игра. −1 — как в игре. |
| `hero.will` | int |  | Сколько маны у героя сейчас. |
| `hero.max_will` | int |  | Больше этого мана не поднимется. |
| `hero.gold` | int |  | Сколько золота у героя сейчас. Кнопки слева добавляют сразу. |
| `hero.age` | num |  | Лицо и волосы меняются сразу, возраст попадает в сохранение. |
| `hero.drunkenness` | num |  | Герой трезвеет сам. Ноль — сразу протрезветь; край шкалы — предел, после которого героя тошнит. |
| `hero.drink_animation` | bool |  | Герой пьёт зелья с анимацией, как пиво: и из игры, и из меню. Эффект наступает в конце анимации. Если герой занят, зелье действует сразу. |
| `hero.quick_beer` | bool |  | Пиво и другие напитки, которые герой пьёт с анимацией, действуют сразу. Эффект тот же. |
| `hero.body_shape` | bool |  | Вместе с телом герой получает морфы костей персонажа этой модели: рост частей тела и ширину плеч, а также его размер. Без переключателя меняется только модель. Звери и чудовища всегда своего размера. |
| `hero.body_eyes` | bool |  | Вместе с телом герой получает глаза персонажа этой модели. |
| `hero.body_anims` | bool |  | Герой двигается и звучит, как персонаж этой модели. Чего у модели нет, остаётся своим. Звери и чудовища двигаются по-своему и без этого переключателя. |
| `hero.morality` | int |  | Слева злой, справа добрый. Внешность героя меняется вместе с характером. |
| `hero.renown` | int |  | Прямая правка значения. |
| `hero.renown_level` | int |  | Уровень, заданный напрямую, начинается с нуля очков. |
| `hero.renown_in_level` | int |  | Прямая правка очков на текущем уровне славы. |
| `hero:add_renown(points)` |  |  | даёт известность |
| `hero.experience` | Experience |  | очки опыта по видам |
| `hero.records` | Records |  | отметки игры о герое |
| `hero.can_use_weapons` | bool |  | Выключите, чтобы герой не мог достать оружие. |
| `hero.can_use_will` | bool |  | Выключите, чтобы герой не мог применять магию. |
| `hero.input_enabled` | bool | меняет сохранение | слушается ли герой игрока |
| `hero.loudness` | num |  | Множитель: насколько далеко слышно героя. |
| `hero.visibility` | num |  | Множитель: насколько далеко героя видно. |
| `hero.facing` | vector |  | В какую сторону повёрнут герой. |
| `hero.up_direction` | vector |  | Наклон героя. Обычно 0, 0, 1. |
| `hero.adrenaline` | num |  | Насколько быстрее двигается герой в бою. Меняется сразу. |
| `hero.velocity` | vector |  | Куда и как быстро движется герой прямо сейчас. |
| `hero.young` | bool |  | Тело героя, как до окончания обучения в Гильдии. |
| `hero.title` | text |  | прозвище героя, OBJECT_HERO_TITLE... |
| `hero.aggressive` | bool |  | Герой ведёт себя враждебно. Окружающие могут ответить тем же. |
| `hero.god` | bool |  | Бессмертие: герой не получает урона. |
| `hero.infinite_health` | bool |  | Здоровье постоянно пополняется. Смертельный удар всё ещё возможен, от него спасает режим бога. |
| `hero.infinite_will` | bool |  | Мана не заканчивается. |
| `hero.can_jump` | bool |  | Герой прыгает по клавише «Пробел». Клавишу можно сменить: «Настройки → Клавиши». |
| `hero.sprint` | bool |  | Герой бегает быстрее обычного. |
| `hero.movement` | Movement |  | как ходит герой |
| `hero.gravity` | bool |  | Выключите, чтобы герой не падал. |
| `hero.collisions` | bool |  | Выключите, чтобы проходить сквозь стены. |
| `hero.physics` | bool |  | Выключенная физика может остановить движение и взаимодействие. |
| `hero:give(item [, count])` |  |  | кладёт предметы в инвентарь, возвращает сколько |
| `hero:respawn(definition [, options])` |  | ждёт, меняет сохранение | перерождает в другого персонажа, {pos=, recreate=} |
| `hero:stop_action()` |  |  | Помогает, если герой застрял в каком-то действии. |
| `hero:drop_weapon([destroy])` |  |  | бросает то, что в руках; true — уничтожить |
| `hero:take_crate()` |  |  | Герой возьмёт ящик в руки. |
| `hero:gather_followers()` |  |  | Переносит всех ваших спутников к герою. |
| `hero.followers` | int | только чтение | сколько спутников нашёл последний сбор, -1 до него |
| `hero.body` | Body |  | вид тела |
| `hero.light` | Light |  | свет вокруг героя |
| `hero.tattoos` | Tattoos |  | татуировки |
| `hero.clothes` | Clothes |  | одежда и костюмы |
| `hero.weapons` | Weapons |  | оружие |
| `hero.inventory` | Inventory |  | вещи героя |
| `hero.abilities` | Abilities |  | способности |
| `hero.stats` | Stats |  | навыки из окна повышения |
| `hero.expressions` | Expressions |  | жесты |
| `hero.modes` | Modes |  | режимы игрока |
| `hero.fishing` | Fishing |  | рыбалка |

## hero.experience — Experience

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.experience.general` | int |  | Зелёные сферы. |
| `hero.experience.strength` | int |  | Красные сферы. |
| `hero.experience.skill` | int |  | Жёлтые сферы. |
| `hero.experience.will` | int |  | Синие сферы. |

## hero.records — Records

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.records.chicken_kick` | num |  | Лучший результат в пинании куриц, в игровых единицах. |
| `hero.records.had_sex` | bool |  | Флаг сценария. |
| `hero.records.had_gay_sex` | bool |  | Флаг сценария. |

## hero.movement — Movement

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.movement.type` | choice(default, walk, jog, run) |  | Герой передвигается только так. |
| `hero.movement.slow_speed` | num |  | Скорость шага крадучись. |
| `hero.movement.walk_speed` | num |  | Скорость обычного шага. |
| `hero.movement.jog_speed` | num |  | Скорость бега трусцой. |
| `hero.movement.run_speed` | num |  | Скорость быстрого бега. |
| `hero.movement.roll_speed` | num |  | Скорость переката в бою. |

## hero.body — Body

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.body.strength` | num |  | Только внешность, на урон не влияет. |
| `hero.body.fatness` | num |  | Насколько герой толстый. |
| `hero.body.height` | num |  | Внешность от развития навыков. |
| `hero.body.old_age` | num |  | Морщины и седина. |
| `hero.body.horns` | num |  | Слева рога, справа нимб. |
| `hero.body.will_marks` | num |  | Внешность от изучения магии. |
| `hero.body.berserk` | num |  | Внешность героя под действием «Берсерка». |
| `hero.body.scar_visibility` | num |  | 100 — как в игре, 0 — шрамов не видно. На свежие раны не действует. |
| `hero.body.no_scars` | bool |  | Удары больше не оставляют на герое ран и шрамов. |
| `hero.body:remove_scars()` |  | ждёт, меняет сохранение | Убирает с героя раны и шрамы. Записывается при сохранении игры. |
| `hero.body.size` | num |  | 1 — обычный рост. Меняется только вид. |
| `hero.body.opacity` | num |  | 0 — герой невидим. |
| `hero.body.tint` | color |  | Окрашивает героя целиком. Белый — обычный вид. |
| `hero.body.outline` | bool | reset() | Светящийся контур вокруг героя. |
| `hero.body.outline_color` | color |  | Каким цветом светится контур. |
| `hero.body.model` | int | ждёт | номер модели тела, nil — своя |
| `hero.body.eyes` | choice(@eyes) | ждёт | глаза героя |
| `hero.body.hair` | choice(@hair) | ждёт | стрижка |

## hero.light — Light

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.light.on` | bool |  | Герой освещает всё вокруг. |
| `hero.light.color` | color |  | Каким цветом светит герой. |
| `hero.light.inner` | num |  | До этого расстояния свет самый яркий. |
| `hero.light.outer` | num |  | Дальше этого расстояния света нет. |

## hero.tattoos — Tattoos

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.tattoos:add(tattoo)` |  | ждёт | добавляет татуировку |
| `hero.tattoos:remove(tattoo)` |  | ждёт | убирает татуировку |
| `hero.tattoos:clear()` |  | ждёт, меняет сохранение | Убирает с героя все татуировки разом. |

## hero.tattoos.<id> — Tattoo

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.tattoos.<id>.worn` | bool | только чтение | нанесена ли татуировка |

## hero.clothes — Clothes

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.clothes.suits` | Suits |  | костюмы |
| `hero.clothes:wear(suit)` |  |  | надевает имеющиеся части костюма |
| `hero.clothes.head_hidden` | bool |  | Вещь остаётся надетой: защита и прочее не меняются, её просто не видно. |
| `hero.clothes.torso_hidden` | bool |  | Вещь остаётся надетой: защита и прочее не меняются, её просто не видно. |
| `hero.clothes.hands_hidden` | bool |  | Вещь остаётся надетой: защита и прочее не меняются, её просто не видно. |
| `hero.clothes.legs_hidden` | bool |  | Вещь остаётся надетой: защита и прочее не меняются, её просто не видно. |
| `hero.clothes.feet_hidden` | bool |  | Вещь остаётся надетой: защита и прочее не меняются, её просто не видно. |

## hero.clothes.suits — Suits


## hero.clothes.suits.<id> — Suit

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.clothes.suits.<id>:give()` |  | ждёт | выдаёт части набора |

## hero.weapons — Weapons

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.weapons.melee` | Melee |  | оружие ближнего боя, nil — нет |
| `hero.weapons.ranged` | Ranged |  | стрелковое оружие, nil — нет |
| `hero.weapons.sheathed_shown` | bool |  | Меч, лук и колчан за спиной не видны. |
| `hero.weapons.size` | num |  | Ваше оружие ближнего и дальнего боя, в руках и за спиной. Меняется только вид, досягаемость прежняя. |
| `hero.weapons.blast` | choice(@blasts) |  | Пока в руке Меч Веков, каждое задетое существо взрывается. Взрыв ранит и героя. |
| `hero.weapons.left_hand` | choice(@hand_items) |  | предмет в левой руке, none — убрать |
| `hero.weapons:equip_npc(weapon)` |  | ждёт | даёт оружие персонажей игры |
| `hero.weapons:sheathe()` |  |  | убирает оружие |
| `hero.weapons:remove_all()` |  | меняет сохранение | забирает всё оружие насовсем |
| `hero.weapons:confiscate()` |  | меняет сохранение | забирает всё оружие до return_all |
| `hero.weapons.augment_slots_limited` | bool |  | Снимает игровой предел. Лишние слоты могут повлиять на работу оружия. |
| `hero.weapons:add_augment_slot()` |  |  | Ещё один слот для улучшений у оружия в руках. |
| `hero.weapons.augments` | text | только чтение | улучшения в оружии |
| `hero.weapons.augment_slots` | AugmentSlots |  | слоты оружия в руках |

## hero.weapons.melee — Melee

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.weapons.melee.look` | choice(@melee_looks) | ждёт | вид оружия |
| `hero.weapons.melee.damage` | num |  | множитель урона оружия |

## hero.weapons.ranged — Ranged

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.weapons.ranged.look` | choice(@ranged_looks) | ждёт | вид лука или арбалета |
| `hero.weapons.ranged.damage` | num |  | множитель урона оружия |

## hero.weapons.augment_slots — AugmentSlots

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.weapons.augment_slots[n]` | choice(@augmentations) |  | что стоит в слоте, none — вынуть |
| `hero.weapons.augment_slots.count` | int | только чтение | сколько слотов |
| `hero.weapons.augment_slots.damage_multiplier` | num | только чтение | урон с улучшениями |
| `hero.weapons.augment_slots.experience_multiplier` | num | только чтение | опыт с улучшениями |

## hero.inventory — Inventory

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.inventory:confiscate([item])` |  | меняет сохранение | забирает вещи до return_all, без имени — все |
| `hero.inventory:return_all()` |  |  | возвращает забранное |
| `hero.inventory.groups` | ItemGroups |  | предметы по видам |
| `hero.inventory:give_all()` |  | ждёт | выдаёт все предметы игры |
| `hero.inventory:given()` |  |  | чем кончилась последняя выдача, {running=, stopped=, total=, added=, failed=, existing=, skipped=, learned=, styles=} |
| `hero.inventory:stop_giving()` |  |  | останавливает идущую выдачу |

## hero.inventory.groups — ItemGroups


## hero.inventory.groups.<id> — ItemGroup

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.inventory.groups.<id>:items()` |  |  | их определения |
| `hero.inventory.groups.<id>:give([count])` |  | ждёт | выдаёт все, по count штук того, что копится |

## hero.abilities — Abilities

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities:learn_all()` |  |  | Герой узнает все способности на первом уровне. |
| `hero.abilities:train_all()` |  |  | Герой узнает все способности сразу на высшем уровне. |
| `hero.abilities:reset()` |  | меняет сохранение | Вернуть силу всех способностей как в игре. |
| `hero.abilities:swap_effect(from [, to])` |  |  | показывает один эффект вместо другого, без to — свой |
| `hero.abilities:reset_effects()` |  |  | Забыть эффекты, которые попали в список. |

## hero.abilities.<id> — Ability

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.<id>.level` | int |  | уровень, 0 — не изучена |
| `hero.abilities.<id>.max_level` | int | только чтение | высший уровень |
| `hero.abilities.<id>.price` | int | только чтение | опыт за следующий уровень |
| `hero.abilities.<id>.tuning` | Tuning |  | числа способности |
| `hero.abilities.<id>:learn()` |  |  | обучает способности |
| `hero.abilities.<id>:train(level)` |  |  | повышает уровень за опыт |

## hero.abilities.<id>.tuning — Tuning

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.<id>.tuning:reset()` |  |  | числа как в игре |

## hero.abilities.<id>.tuning.<id> — Parameter

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.<id>.tuning.<id>.value` | num |  | число на всех уровнях, false — как в игре |
| `hero.abilities.<id>.tuning.<id>[n]` | num |  | число на одном уровне |

## hero.abilities.summon — SummonAbility : Ability

Всё, что есть у Ability.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.summon.creature` | text |  | кого призывает «Призыв», nil — как в игре |
| `hero.abilities.summon.keep_creature` | bool |  | Убийства больше не меняют, кого призывает «Зов». |

## hero.abilities.ghost_sword — GhostSwordAbility : Ability

Всё, что есть у Ability.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.ghost_sword.creature` | text |  | кто дерётся вместо призрачных мечей |

## hero.abilities.assassin_rush — AssassinRushAbility : Ability

Всё, что есть у Ability.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.assassin_rush.straight` | bool |  | Герой летит прямо, даже если рядом враг. |

## hero.abilities.physical_shield — ShieldAbility : Ability

Всё, что есть у Ability.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.abilities.physical_shield.thorns` | bool |  | Кто ударит по щиту героя, получит часть урона обратно. Союзники не страдают. |
| `hero.abilities.physical_shield.thorns_share` | num |  | Доля от урона удара, принятого щитом. |
| `hero.abilities.physical_shield.sound` | choice(@shield_sounds) |  | Любой повторяющийся звук игры вместо гула щита, его можно послушать в списке. Действует со следующего щита. |
| `hero.abilities.physical_shield.sound_muted` | bool |  | Глушит постоянный гул щита. Действует со следующего щита. |
| `hero.abilities.physical_shield.volume` | num |  | Только постоянный гул щита. Действует со следующего щита. |

## hero.stats — Stats


## hero.stats.<id> — Stat

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.stats.<id>.level` | int |  | уровень навыка |
| `hero.stats.<id>.max_level` | int | только чтение | высший уровень |
| `hero.stats.<id>:train(level)` |  |  | повышает уровень за опыт |

## hero.expressions — Expressions

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.expressions:learn_all()` |  |  | Герой узнает все жесты и выражения. Забыть их потом нельзя. |
| `hero.expressions:reset_all()` |  | ждёт, меняет сохранение | Убирает изменения всех выражений. |

## hero.expressions.<id> — Expression

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.expressions.<id>.known` | bool | только чтение | выучен ли |
| `hero.expressions.<id>:learn()` |  |  | обучает жесту |
| `hero.expressions.<id>.reaction` | choice(@expressions) |  | как это понимают окружающие: другое выражение, "none" или nil |
| `hero.expressions.<id>.gesture` | choice(@expressions) |  | чьи жест и голос показывает герой, nil возвращает свои |

## hero.modes — Modes

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.modes:list()` |  |  | включённые режимы |
| `hero.modes:add(mode)` |  |  | включает режим |
| `hero.modes:remove(mode)` |  |  | выключает режим |

## hero.modes.<id> — Mode


## hero.fishing — Fishing

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `hero.fishing.level` | int |  | Чем выше уровень по сравнению с рыбой, тем тяжелее улов. |
| `hero.fishing.own_weight` | bool |  | Пока включено, каждая новая рыба весит столько, сколько задано ниже. Та, что уже на крючке, не меняется. После перезапуска игры выключено. |
| `hero.fishing.weight` | num |  | Действует, когда включён свой вес улова. |

## world — World

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.time` | num | единицы: часы | Потяните ползунок, чтобы сменить время суток. |
| `world.time_speed` | num |  | Как быстро идут часы: чем больше, тем быстрее. Остановка времени сильнее этого значения. |
| `world.time_frozen` | bool |  | Часы стоят. Всё остальное в мире движется. |
| `world:advance_time(hour, seconds)` |  |  | переводит время на час |
| `world:stop_sounds()` |  |  | Обрывает все звуки, включённые из списка и скриптами. |
| `world.region` | text | только чтение | имя региона |
| `world.hero` | Hero |  | герой |
| `world:reload_region()` |  |  | Загружает местность заново. Помогает, если что-то застряло. |
| `world:find(definition)` |  |  | все объекты одного определения |
| `world:nearby([options])` |  |  | объекты вокруг героя, {radius=, kind="creature" или "object"} |
| `world:creatures([options])` |  |  | существа локации, {kind=, dead=false} |
| `world:buildings()` |  |  | постройки локации |
| `world:objects()` |  |  | объекты локации |
| `world:open_doors()` |  |  | открывает все двери локации |
| `world:own_all_houses()` |  |  | отдаёт герою все дома локации |
| `world:evict_all_houses()` |  |  | отбирает все дома локации у всех |
| `world:create(definition, pos [, options])` |  |  | создаёт предмет или существо, {count=, faction=, follower=} |
| `world:create_orb(pos, experience)` |  |  | сфера опыта |
| `world:place(definition, pos [, options])` |  |  | ставит предмет или постройку, как это делает редактор, {facing=} |
| `world.weather` | Weather |  | погода над героем |
| `world.region_bounds` | bool |  | Можно попасть в незагруженные области и застрять. |
| `world.quest_region_lock` | bool |  | Во время задания игра предупреждает при выходе из района и запрещает сохраняться. |
| `world.invisible_walls_shown` | bool |  | Красные линии там, где героя останавливает то, чего не видно, в радиусе 9 м. |
| `world.enemies_invulnerable` | bool |  | Враги не получают урона. Бой или задание может стать невозможно закончить. |
| `world.assassin_mode` | bool |  | Игровой режим убийства для героя. |
| `world.bodyguards_limited` | bool |  | В игре не больше двух. |
| `world.fishing_on_land` | bool |  | Удить рыбу можно где угодно. |
| `world.shop_theft` | bool |  | Включите у лавки, закройте меню, наведитесь на товар на прилавке и нажмите клавишу действия. Для товаров, выложенных позже, выключите и включите снова. |
| `world.item_limit` | bool |  | До 999999 зелий, еды, подарков и других складываемых предметов. |
| `world.bodies_disappear` | bool |  | Тела убитых со временем исчезают. |
| `world.shop_prices` | num |  | Во сколько раз дороже товары в лавках. 1 — как в игре. |
| `world.particles` | bool |  | Огонь, дым, магия и другие эффекты. |
| `world.character_ai` | bool |  | Если выключить, персонажи перестанут действовать. |
| `world.object_updates` | bool |  | Выключение может нарушить сценарии. |
| `world.detail_distance` | num |  | На каком расстоянии пропадают мелкие предметы. 0 — как в игре. |
| `world:open_beds()` |  | меняет сохранение | В кроватях рядом можно будет спать. |
| `world:open_portals()` |  | меняет сохранение | Открывает все порталы для быстрого путешествия. |
| `world.creature_spawn_delay` | num | reset() | кадры между появлением существ |
| `world.marker` | Marker |  | метка для возвращения |
| `world.places` | Places |  | места игры для перемещения |
| `world.portals` | Portals |  | врата между регионами |
| `world.beds_opened` | int | только чтение | сколько кроватей открыл open_beds, -1 до того |
| `world.beds` | int | только чтение | сколько кроватей нашёл open_beds |
| `world.guild_seal` | GuildSeal |  | куда ведёт печать гильдии |
| `world.guard_reinforcements` | bool |  | Убитые стражники больше не заменяются. |
| `world.villages` | Villages |  | загруженные деревни |
| `world.village` | Village |  | деревня героя, nil вне деревни |
| `world.effects` | Effects |  | эффекты частиц |
| `world.groups` | Groups |  | группы персонажей |
| `world.npc_names_hidden` | bool |  | без имён над головами персонажей |
| `world.layouts` | Layouts |  | сохранённые расстановки построек |

## world.weather — Weather

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.weather.rain` | choice(auto, off, on) |  | «Авто» — погодой управляет игра. |
| `world.weather.snow` | choice(auto, off, on) |  | «Авто» — погодой управляет игра. |
| `world.weather.mist` | choice(auto, off, on) |  | «Авто» — погодой управляет игра. |

## world.marker — Marker

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.marker.pos` | vector | только чтение | где стоит метка |
| `world.marker:place()` |  |  | Отмечает на мини-карте место, где стоит герой. |
| `world.marker:teleport_hero()` |  |  | Переносит героя к поставленной метке. |
| `world.marker:remove()` |  |  | Убирает метку с мини-карты. |
| `world.marker.failed` | bool | только чтение | не удалось ли поставить метку |

## world.places — Places

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.places:teleport_hero_to(name)` |  |  | переносит героя в место по его имени в игре |

## world.places.<id> — Place

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.places.<id>:teleport_hero()` |  |  | переносит героя туда |

## world.portals — Portals


## world.portals.<id> — Portal

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.portals.<id>.open` | bool |  | активны ли врата, остаётся в сохранении |

## world.guild_seal — GuildSeal

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.guild_seal.pos` | vector | только чтение | точка печати гильдии |
| `world.guild_seal.angle` | num | только чтение, единицы: градусы | направление у печати гильдии |
| `world.guild_seal:set(pos, angle)` |  |  | переносит точку печати гильдии |
| `world.guild_seal:set_here()` |  |  | Амулет вернёт героя на это место. |
| `world.guild_seal:reset()` |  |  | Амулет снова вернёт героя туда, куда и раньше. |

## world.villages — Villages


## world.villages.<id> — Village

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.villages.<id>.wanted` | bool | только чтение | разыскивают ли здесь героя |
| `world.villages.<id>.guards_spawned` | int | только чтение | сколько стражников уже появлялось |
| `world.villages.<id>.residents` | Residents |  | виды жителей |
| `world.villages.<id>.guards` | bool |  | стража деревни |
| `world.villages.<id>.guard_level` | int |  | уровень подкрепления стражи |
| `world.villages.<id>.attitude` | choice(neutral, hostile, friendly) | меняет сохранение | отношение к герою |
| `world.villages.<id>:clear_crimes()` |  |  | забывает преступления героя |
| `world.villages.<id>:disable_resident(definition)` |  |  | вид жителей не появляется |
| `world.villages.<id>:enable_resident(definition)` |  |  | вид жителей появляется снова |
| `world.villages.<id>:repopulate()` |  | меняет сохранение | снова заселяет деревню |
| `world.villages.<id>:hide()` |  | меняет сохранение | деревня выпадает из игры |

## world.villages.<id>.residents — Residents


## world.villages.<id>.residents.<id> — Resident

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.villages.<id>.residents.<id>.here` | int | только чтение | сколько их здесь сейчас |
| `world.villages.<id>.residents.<id>.enabled` | bool |  | появляются ли они в деревне |

## world.effects — Effects

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.effects:create(name, target)` |  |  | эффект частиц в точке или у объекта, возвращает его |
| `world.effects:detach_all()` |  |  | Эффекты останутся на месте и перестанут следовать за героем. |
| `world.effects:remove_all()` |  |  | Убирает все эффекты, созданные из меню. |

## world.groups — Groups

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.groups:create(name)` |  |  | новая группа, возвращает её |

## world.groups.<id> — Group

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.groups.<id>.title` | text |  | название группы |
| `world.groups.<id>.xp` | int |  | опыт за убийство одного из них, -1 — как в игре |
| `world.groups.<id>.name_shown` | bool |  | показаны ли их имена |
| `world.groups.<id>.own_name` | text |  | имя над их головами |
| `world.groups.<id>:remove()` |  | меняет сохранение | удаляет группу |

## world.layouts — Layouts

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `world.layouts:save(name)` |  |  | сохраняет расстановку построек |
| `world.layouts:load(name)` |  | меняет сохранение | расставляет сохранённое |
| `world.layouts.load_with_region` | bool |  | Расстановка появится сама, когда вы придёте в это место. |
| `world.layouts.name` | text | только чтение | расстановка, сохранённая или загруженная последней |
| `world.layouts.count` | int | только чтение | сколько изменений мира в ней |
| `world.layouts.unsaved` | bool | только чтение | есть ли несохранённые изменения |

## camera — Camera

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `camera.free` | bool |  | Камера летает отдельно от героя. Клавиши: цифровой блок. |
| `camera.speed` | num |  | Как быстро летает свободная камера. |
| `camera.controls` | choice(original, custom, editor) |  | «Редактор»: правая кнопка мыши поворачивает камеру, курсор остаётся для меню. |
| `camera.pos` | vector | reset() | Где стоит камера: X, Y и высота. |
| `camera.fov` | num | единицы: градусы, reset() | Чем больше, тем шире видно вокруг. Ctrl+щелчок по ползунку — ввести любое число; слишком большие или малые значения портят картинку. |
| `camera.distance` | num |  | Во сколько раз дальше или ближе обычного стоит камера. 1 — как в игре. |
| `camera.height` | num |  | На сколько метров выше или ниже обычного смотрит камера. Для больших моделей тела поднимите её. |
| `camera.side` | num |  | На сколько метров камера смотрит правее героя, меньше нуля — левее. |
| `camera.free_tilt` | bool |  | Камеру можно опустить к земле или поднять прямо над героем. В игре наклон ограничен. |
| `camera:reset_follow()` |  |  | Сбрасывает расстояние, высоту, сдвиг и наклон. |
| `camera.head` | Head |  | камера у головы героя |
| `camera:teleport_hero()` |  |  | Переносит героя туда, где сейчас камера. |
| `camera.scripted` | bool | только чтение | держит ли камеру игра |
| `camera:reset()` |  |  | возвращает обычную камеру |
| `camera:circle(center, dolly, seconds)` |  |  | камера кружит вокруг точки |
| `camera:move(from, to, seconds)` |  |  | ведёт камеру, глядя на точку |
| `camera:move_looking_at(from, to, look, seconds, fov)` |  |  | ведёт камеру, не отрываясь от точки |
| `camera:shake(intensity, seconds)` |  |  | трясёт камеру |
| `camera:earthquake(pos, intensity, seconds)` |  |  | землетрясение в точке |
| `camera:sees(pos)` |  |  | видна ли точка на экране |

## camera.head — Head

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `camera.head.on` | bool |  | Камера игры переносится к голове, поворачивается как обычно. В разговорах и инвентаре остаётся обычной. |
| `camera.head.ahead` | num |  | Чтобы лицо и волосы не лезли в кадр. |
| `camera.head.above` | num |  | Подъём камеры над точкой головы. |

## screen — Screen

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `screen.hud` | bool |  | Здоровье, мана, карта и всё остальное поверх игры. |
| `screen.minimap` | bool |  | Карта в углу экрана. |
| `screen.autosave_icon` | bool |  | Сохранение работает, но значка на экране нет. |
| `screen.clock` | bool |  | показывает часы игры |
| `screen.money_bag` | bool |  | показывает кошель |
| `screen:minigame_info(on, kind)` |  |  | сведения мини-игры |
| `screen:message(text [, seconds])` |  |  | текст на экране |
| `screen:title(text [, seconds])` |  |  | заголовок на весь экран |
| `screen:info_message(tag)` |  |  | показывает подсказку игры |
| `screen.info_allowed` | bool | только чтение | можно ли сейчас показать подсказку |
| `screen:fade_out(fade_in, fade_out)` |  |  | затемняет экран |
| `screen:fade_in()` |  |  | возвращает изображение |
| `screen.overlay` | Overlay |  | значения поверх игры |
| `screen:minimap_graphic(name)` |  |  | номер картинки миникарты |

## screen.overlay — Overlay

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `screen.overlay.position` | bool |  | Видно в углу экрана, пока меню закрыто. |
| `screen.overlay.health` | bool |  | Видно в углу экрана, пока меню закрыто. |
| `screen.overlay.will` | bool |  | Видно в углу экрана, пока меню закрыто. |
| `screen.overlay.time` | bool |  | Видно в углу экрана, пока меню закрыто. |
| `screen.overlay.region` | bool |  | Видно в углу экрана, пока меню закрыто. |
| `screen.overlay.village` | bool |  | Видно в углу экрана, пока меню закрыто. |
| `screen.overlay.corner` | choice(top_left, top_right, bottom_left, bottom_right) |  | угол для значений |

## quests — Quests

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `quests.on_quest` | bool | только чтение | на задании ли герой |
| `quests.guild_messages` | bool |  | советы главы гильдии |
| `quests:remove_cards()` |  | меняет сохранение | убирает карты заданий из гильдии |
| `quests:remove_info()` |  | меняет сохранение | убирает сведения о заданиях с экрана |
| `quests:active([filter])` |  |  | идущие задания, {core=, optional=, scripts=, localized=} |
| `quests:activate(name)` |  | меняет сохранение | начинает задание по его имени в игре |
| `quests:deactivate(name)` |  | меняет сохранение | останавливает задание по его имени в игре |

## quests.<id> — Quest

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `quests.<id>.active` | bool | только чтение | идёт ли задание |
| `quests.<id>.completed` | bool | только чтение | выполнено ли задание |
| `quests.<id>:activate()` |  | меняет сохранение | запускает задание |
| `quests.<id>:deactivate()` |  | меняет сохранение | останавливает задание |
| `quests.<id>.has_card` | bool | только чтение | есть ли у идущего задания карточка |
| `quests.<id>:complete()` |  | меняет сохранение | завершает идущее задание с карточкой |

## timers — Timers

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `timers:create([seconds])` |  |  | новый таймер |

## game — Game

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `game:save()` |  |  | Записывает слот «Автосохранение», ваши слоты не затрагиваются. |
| `game:checkpoint()` |  |  | Если герой погибнет, игра продолжится отсюда. |
| `game.can_save` | bool | только чтение | можно ли сейчас сохраниться |
| `game.save_blocked` | text | только чтение | почему сейчас нельзя сохранить, пусто, если можно |
| `game:last_save()` |  |  | true или false и причина, nil до первого сохранения |
| `game:return_point()` |  |  | что запомнил snapshot и чем кончилось последнее обращение, {taken=, time=, health=, gold=, result=} |
| `game:set_save_point(pos)` |  |  | переносит точку сохранения |
| `game:snapshot()` |  |  | Место, здоровье, воля, золото, опыт, добро и зло, облик тела, время суток и погода из меню. |
| `game:rollback()` |  |  | Без загрузки сохранения. Не вернутся вещи, умения, задания, слава, одежда, причёска, татуировки, убитые и сломанное. Точка живёт до выхода из игры и после загрузки запишется в новое сохранение. |
| `game:exit_to_menu()` |  | меняет сохранение | выходит в главное меню |
| `game.cutscene` | Cutscene |  | идущий ролик |
| `game.combat_music` | bool |  | боевая музыка |
| `game.speed` | num |  | Во сколько раз быстрее идёт вся игра. −1 — как в игре. |
| `game.slow_motion` | bool |  | Весь мир двигается медленнее. |
| `game.slow_motion_everywhere` | bool | сохраняется между запусками | Нужен перезапуск. |
| `game.update_rate` | int | сохраняется между запусками | Как часто игра обновляет свои события: движение, бой, поведение персонажей. Это не FPS картинки. В игре 15, другие значения могут её сломать. Нужен перезапуск. |
| `game.window` | Window |  | окно игры |
| `game.mouse` | Mouse |  | мышь в игре |
| `game.version` | text | только чтение | версия мода |
| `game.api_version` | int | только чтение | растёт, когда изменения API могут сломать скрипты |

## game.cutscene — Cutscene

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `game.cutscene.playing` | bool | только чтение | идёт ли ролик |
| `game.cutscene.skippable` | bool |  | можно ли пропустить ролик |
| `game.cutscene.always_skippable` | bool |  | Некоторые ролики не рассчитаны на пропуск, и задание может сломаться. |

## game.window — Window

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `game.window.windowed` | bool | сохраняется между запусками | Игра в окне, а не на весь экран. Нужен перезапуск игры. |
| `game.window.desktop_resolution` | bool | сохраняется между запусками | Исправляет растянутое главное меню. Нужен перезапуск. |
| `game.window.width` | int | сохраняется между запусками | Ширина картинки в точках. Нужен перезапуск игры. |
| `game.window.height` | int | сохраняется между запусками | Высота картинки в точках. Нужен перезапуск игры. |

## game.mouse — Mouse

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `game.mouse.sensitivity` | num | сохраняется между запусками | Как быстро свободная камера поворачивается от движения мыши. |
| `game.mouse.possess_sensitivity` | num | сохраняется между запусками | Как быстро поворачивается камера управляемого персонажа, в долях чувствительности выше. |
| `game.mouse.invert_x` | bool | сохраняется между запусками | Мышь вправо — камера влево. |
| `game.mouse.invert_y` | bool | сохраняется между запусками | Мышь вверх — камера вниз. |
| `game.mouse.absolute` | bool | сохраняется между запусками | Для удалённого доступа, виртуальных машин и планшетов. |

## menu — Menu

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `menu.theme` | choice(@themes) | сохраняется между запусками | Оформление меню из папки FableMenu\themes. Свою папку с темой добавь туда же. |
| `menu.color` | choice(gold, blue, green, purple, custom) | сохраняется между запусками | Каким цветом выделяются кнопки в меню. |
| `menu.side` | choice(left, right) | сохраняется между запусками | Прижимает меню к левому или правому краю. Мышью его можно переставить куда угодно. |
| `menu.opacity` | num | сохраняется между запусками | Насколько игра просвечивает сквозь меню. |
| `menu.scale` | num | сохраняется между запусками | Масштаб текста и кнопок. |
| `menu.language` | choice(@languages) | сохраняется между запусками | Язык меняется сразу. Новые переводы появляются в этом списке сами. |
| `menu.remember_toggles` | bool | сохраняется между запусками | Включённое останется включённым после перезапуска. |
| `menu.show_hidden` | bool | сохраняется между запусками | Скрытые существа, объекты и заклинания появляются в списках. Игра от них может вылететь. |
| `menu.detailed_log` | bool | сохраняется между запусками | Больше сообщений в FableMenu.log. |
| `menu:reload_theme()` |  |  | Читает файлы темы заново: удобно, пока их правишь. |
| `menu:edit_theme()` |  |  | Цвета, размеры, шрифты и картинки меню. Изменения видны сразу, тема сохраняется своей папкой. |
| `menu:reset_panel()` |  |  | Возвращает меню обычный размер и место. Само оно тянется за пустое место, а размер меняется за края. |
| `menu:reload_language()` |  |  | Если вы правите файлы перевода, изменения подхватятся без перезапуска. |
| `menu:reset_warnings()` |  |  | Меню снова будет спрашивать там, где вы отметили «Не показывать больше». |
| `menu:reset_keys()` |  | меняет сохранение | Все клавиши вернутся к обычным. |
| `menu.mark_open_cards` | bool | сохраняется между запусками | отмечать то, чья карточка открыта |

## building — Building : Thing

Всё, что есть у Thing.

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `building.house` | bool | только чтение | можно ли им владеть |
| `building.shop` | bool | только чтение | это лавка |
| `building.occupied` | bool | только чтение | живёт ли кто-то в доме |
| `building.owned` | bool | только чтение | принадлежит ли дом герою |
| `building:own()` |  | меняет сохранение | отдаёт дом герою |
| `building:rent()` |  | меняет сохранение | сдаёт дом |
| `building:evict()` |  | меняет сохранение | отбирает дом у всех |
| `building.doors_locked` | bool |  | заперты ли двери |
| `building:release_doors()` |  |  | возвращает двери расписанию деревни |

## timer — Timer

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `timer.seconds` | int |  | сколько секунд осталось |
| `timer:remove()` |  |  | удаляет таймер |

## effect — Effect

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `effect.pos` | vector | только чтение | где он |
| `effect.valid` | bool | только чтение | false, когда эффект отыграл или убран |
| `effect:remove()` |  |  | убирает этот эффект |

## sound — Sound

| Имя | Тип | Пометки | Что делает |
|---|---|---|---|
| `sound.name` | text | только чтение | событие звука |
| `sound.looped` | bool | только чтение | играет по кругу, пока не остановят |
| `sound:stop()` |  |  | останавливает его |
