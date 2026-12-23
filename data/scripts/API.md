# Lua API of FableMenu

Scripts run from the console and from `FableMenu\scripts`, with developer mode on.

- A value is a property: `hero.health = 500`. An action is a method, called with `:`: `hero:give("OBJECT_APPLE_RED_01", 3)`.
- `true` always means "there is" or "on".
- Time of day is in hours (`13.5`), durations in seconds, angles in degrees, shares where `1` is 100%.
- A point is `{x=, y=, z=}`, a colour `{r=, g=, b=}` from 0 to 1. What is read is a copy.
- `object:reset("name")` puts the game's own value back.
- A set is read with `set.id`, `set["id"]`, `set:list()` or `for id, e in pairs(set)`. To see the ids: `for id, e in pairs(hero.abilities) do print(id, e.name) end`.
- `x:info("name")` tells the type, limits and options, `x:available("name")` whether it can be used now, `x:options("name")` the values of a choice. `help(x)` prints the same.
- An error is a table with `code` (`no_hero`, `gone`, `unavailable`, `not_found`, `bad_value`, `out_of_range`, `read_only`, `busy`) and `message`; catch it with `pcall`.
- Scripts do not change the saved settings of the player; only `menu` does.

## Functions

| Name | What it does |
|---|---|
| `help([name])` | modules and functions, or one of them |
| `print(...)` | writes to the console and the log |
| `notify(text)` | a message on the screen |
| `wait(seconds)` | pauses the task, the game goes on |
| `wait_frames([count])` | pauses the task for frames |
| `spawn(fn)` | runs a function as a new task |
| `tasks()` | lists the tasks |
| `stop(id or name)` | stops tasks |
| `stopall()` | stops all other tasks |
| `on(event, fn)` | calls fn(e) on an event: load, region, hour, hero_death, quest, combat, hit, use, death, pickup, xp |
| `off(id)` | removes a handler of on() |
| `run(name, ...)` | runs a script of FableMenu\\scripts |
| `require(name)` | loads a script of FableMenu\\scripts as a module |
| `bind(key, fn or code or script)` | does it when the key is pressed |
| `unbind(key)` | removes a bind |
| `binds()` | lists the binds |
| `native.read(address, type)` | reads memory |
| `native.write(address, type, value)` | writes memory |
| `native.call(address, convention, result, ...)` | calls a function of the game |
| `native.hook(address, convention, signature, fn)` | calls fn instead of a function, returns an id |
| `native.unhook(id)` | takes a hook off |
| `call_original(...)` | in a hook: calls the function, without arguments with its own |

## Events

`on(event, fn)` calls `fn(e)`; `on("use", what, fn [, instead])` is for one thing only.

| Name | Fields of e | What it does |
|---|---|---|
| `load` |  | a save was loaded |
| `region` | region, previous | the hero is in another region |
| `hour` | hour | a new hour of the day |
| `hero_death` |  | the hero died |
| `quest` | id, quest, status, previous | a quest changed; quest is nil for one the menu does not list |
| `combat` | fighting | a fight started or ended |
| `use` | thing | the hero uses a thing |
| `hit` | target, attacker, damage, cancel | before the damage; damage and cancel can be changed |
| `death` | target, killer | a creature died |
| `pickup` | item, creature, cancel | before a thing is picked up; cancel can be set |
| `xp` | kind, amount, cancel | before experience is given; amount and cancel can be changed |

## thing — Thing

| Name | Type | Notes | What it does |
|---|---|---|---|
| `thing.health` | num |  | health |
| `thing.max_health` | num |  | health limit |
| `thing.pos` | vector |  | position {x, y, z} |
| `thing.definition` | text | read only | the name of the object definition |
| `thing.name` | text | read only | the name as the menu shows it |
| `thing.valid` | bool | read only | false when the object is gone |
| `thing.map_mark` | bool |  | a red dot on the minimap |
| `thing:bring()` |  |  | moves the object to the hero |
| `thing:teleport_hero()` |  |  | moves the hero to the object |
| `thing.hidden` | bool | changes the save | the game leaves the object out |
| `thing.physics` | bool |  | is the object moved by physics |
| `thing.facing` | vector |  | where it looks |
| `thing.up_direction` | vector |  | where its top points |
| `thing:open_door()` |  |  | opens a door |
| `thing:close_door()` |  |  | closes a door |
| `thing:take()` |  |  | moves the object into the hero's inventory |
| `thing:delete()` |  | changes the save | removes the object for good |
| `thing:play_sound(name [, volume])` |  |  | plays a sound on the object, volume 0 to 1, returns it |
| `thing.text` | text | reset() | what is written on it |
| `thing.container` | Container |  | the contents, nil when it holds nothing |
| `thing.look` | Look |  | how the object looks |
| `thing.light` | ThingLight |  | the light of the object, nil without one |

## thing.container — Container

| Name | Type | Notes | What it does |
|---|---|---|---|
| `thing.container.chest` | bool | read only | is it a chest |
| `thing.container.open` | bool |  | is the chest open |
| `thing.container.gold` | int |  | gold in it |
| `thing.container:items()` |  |  | what is in it |
| `thing.container:add(definition)` |  |  | puts an item in |
| `thing.container:remove(definition)` |  |  | takes an item out |
| `thing.container.keys` | int | reset() | keys this chest asks for |
| `thing.container.kind_keys` | int | reset() | keys chests of this kind ask for |

## thing.look — Look

| Name | Type | Notes | What it does |
|---|---|---|---|
| `thing.look.size` | num |  | size, 0.3 to 2.5 |
| `thing.look.opacity` | num |  | 0 to 1 |
| `thing.look.tint` | color |  | tint |
| `thing.look.glow` | bool |  | outline |
| `thing.look.glow_color` | color |  | color of the outline |
| `thing.look.eyes` | choice(@eyes) | waits | eyes of a creature |
| `thing.look.model` | int | waits, reset() | number of the model |
| `thing.look:weapon_models(slot)` |  |  | models for the weapon in back1, back2, right, left or both |
| `thing.look:set_weapon_model(slot, model)` |  | waits | changes the model of a weapon, 0 gives the own one back |

## thing.light — ThingLight

| Name | Type | Notes | What it does |
|---|---|---|---|
| `thing.light.on` | bool |  | is it on |
| `thing.light.inner` | num |  | inner radius, 0 to 20 |
| `thing.light.outer` | num |  | outer radius, 0 to 50 |
| `thing.light.color` | color |  | color |

## creature — Creature : Thing

Everything of Thing.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `creature.speed` | num |  | action speed multiplier, above zero |
| `creature.killable` | bool |  | can the creature be killed |
| `creature.attitude` | Attitude |  | how the creature treats the hero |
| `creature:kill()` |  | changes the save | kills the creature |
| `creature:opinion(kind)` |  |  | what the creature thinks of the hero, kind 0 to 4 |
| `creature:post_deed(deed, recipient)` |  |  | tells another creature of a deed |
| `creature.dead` | bool | read only | a dead creature or a body |
| `creature.enemy` | bool |  | is it the hero's enemy |
| `creature.ally` | bool | read only | is it on the hero's side |
| `creature:replace()` |  | changes the save | puts a new creature of the kind in place of a body |
| `creature.bodyguard` | bool | changes the save | goes with the hero |
| `creature:stop_action()` |  |  | stops what it is doing |
| `creature.name_shown` | bool |  | is the name over the head shown |
| `creature.own_name` | text | reset() | a name of your own over the head |
| `creature.group` | choice(@npc_group_choices) |  | the group of characters, none takes it out |
| `creature.death_xp` | int | reset() | experience for killing this one |
| `creature.kind_death_xp` | int | reset() | experience for killing any of this kind |
| `creature.faction` | choice(@factions) |  | the faction |
| `creature.brain` | choice(@brains) | changes the save | how the creature thinks |
| `creature.combat_style` | choice(@combat_styles) |  | how the creature fights |
| `creature.fixed_attitude` | choice(@attitudes) |  | the attitude kept to, game lets it change |
| `creature:set_opinion(kind, value)` |  |  | sets what it thinks of the hero, kind 0 to 4, value -1 to 1 |
| `creature:forget_hero()` |  |  | forgets what the hero did |
| `creature:hero_deed(deed)` |  |  | the hero does something to this one |
| `creature:deeds()` |  |  | the deeds hero_deed takes |
| `creature.hands` | Hands |  | what is held, nil for one that holds nothing |
| `creature:fight_with(weapon)` |  |  | fights with this weapon from now on |
| `creature:own_weapons()` |  |  | gives the own weapons back |
| `creature.marriage` | Marriage |  | marriage |
| `creature:animate(name [, options])` |  | waits | plays an animation, {loop=, physics=, movement=, look=, freeze=, wait=, priority=, repeats=} |
| `creature.modes` | CreatureModes |  | modes of the creature |

## creature.attitude — Attitude

| Name | Type | Notes | What it does |
|---|---|---|---|
| `creature.attitude.id` | text | read only | number of the attitude |
| `creature.attitude.name` | text | read only | name of the attitude |

## creature.hands — Hands

| Name | Type | Notes | What it does |
|---|---|---|---|
| `creature.hands.right` | choice(@hold_choices) |  | the right hand |
| `creature.hands.left` | choice(@hold_choices) |  | the left hand |
| `creature.hands.back1` | choice(@hold_choices) |  | the first place on the back, weapons only |
| `creature.hands.back2` | choice(@hold_choices) |  | the second place on the back, weapons only |
| `creature.hands:hold_both(item)` |  |  | a weapon into both hands |

## creature.marriage — Marriage

| Name | Type | Notes | What it does |
|---|---|---|---|
| `creature.marriage.marriageable` | bool | read only | can the hero marry this one |
| `creature.marriage:make_marriageable()` |  | changes the save | lets the hero marry this one |
| `creature.marriage:marry()` |  |  | marries the hero |
| `creature.marriage:divorce()` |  |  | divorces |
| `creature.marriage:have_sex()` |  |  | with the hero |
| `creature.marriage.dowry` | int | reset() | dowry of the group of the character |
| `creature.marriage.game_dowry` | int | read only | dowry of the group in the game |
| `creature.marriage.own_dowry` | int | reset() | what this one brings |
| `creature.marriage:take_dowry_of(group)` |  |  | brings what another group brings, by its number |

## creature.modes — CreatureModes

| Name | Type | Notes | What it does |
|---|---|---|---|
| `creature.modes:add(mode)` |  |  | puts a mode on |
| `creature.modes:remove(mode)` |  |  | takes a mode off |
| `creature.modes:reset()` |  |  | takes all modes off |

## hero — Hero : Creature

Everything of Creature.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.pos` | vector |  | Where the hero stands in the world: X, Y and height. |
| `hero.speed` | num |  | Game speed |
| `hero.will` | int |  | How much will the hero has now. |
| `hero.max_will` | int |  | Will will not go above this. |
| `hero.gold` | int |  | How much gold the hero has now. The buttons to the left add at once. |
| `hero.age` | num |  | Face and hair change at once; the age goes into the save. |
| `hero.drunkenness` | num |  | The hero sobers up on their own. Set zero to sober up at once; the top of the bar is the most the hero can take before being sick. |
| `hero.drink_animation` | bool |  | potions are drunk with the animation, as beer is |
| `hero.quick_beer` | bool |  | beer and other drinks are drunk at once |
| `hero.body_shape` | bool |  | with another body the hero also takes its bone morphs |
| `hero.body_eyes` | bool |  | and its eyes |
| `hero.body_anims` | bool |  | and its animations |
| `hero.morality` | int |  | Evil to the left, good to the right. The hero's looks change with the alignment. |
| `hero.renown` | int |  | Edits the value directly. |
| `hero.renown_level` | int |  | A level set directly starts with zero points. |
| `hero.renown_in_level` | int |  | Edits the points within the current renown level directly. |
| `hero:add_renown(points)` |  |  | gives renown |
| `hero.experience` | Experience |  | experience points by kind |
| `hero.records` | Records |  | marks the game keeps about the hero |
| `hero.can_use_weapons` | bool |  | Turn off so the hero cannot draw a weapon. |
| `hero.can_use_will` | bool |  | Turn off so the hero cannot cast spells. |
| `hero.input_enabled` | bool | changes the save | whether the player steers the hero |
| `hero.loudness` | num |  | Multiplier: how far the hero can be heard. |
| `hero.visibility` | num |  | Multiplier: how far the hero can be seen. |
| `hero.facing` | vector |  | Which way the hero is turned. |
| `hero.up_direction` | vector |  | The hero's tilt. Usually 0, 0, 1. |
| `hero.adrenaline` | num |  | How much faster the hero moves in combat. Changes at once. |
| `hero.velocity` | vector |  | Where and how fast the hero is moving right now. |
| `hero.young` | bool |  | The hero's body as before finishing the Guild training. |
| `hero.title` | text |  | the title of the hero, OBJECT_HERO_TITLE... |
| `hero.aggressive` | bool |  | The hero acts hostile. People around may answer in kind. |
| `hero.god` | bool |  | Immortality: the hero takes no damage. |
| `hero.infinite_health` | bool |  | Health keeps refilling. A killing blow is still possible; god mode protects from it. |
| `hero.infinite_will` | bool |  | Will never runs out. |
| `hero.can_jump` | bool |  | The hero jumps on Space. The key can be changed in Settings \xe2\x86\x92 Keys. |
| `hero.sprint` | bool |  | The hero runs faster than usual. |
| `hero.movement` | Movement |  | how the hero walks |
| `hero.gravity` | bool |  | Turn off so the hero does not fall. |
| `hero.collisions` | bool |  | Turn off to walk through walls. |
| `hero.physics` | bool |  | Turning physics off can stop movement and interactions. |
| `hero:give(item [, count])` |  |  | puts items into the inventory, returns how many |
| `hero:respawn(definition [, options])` |  | waits, changes the save | respawns as a definition, {pos=, recreate=} |
| `hero:stop_action()` |  |  | Helps if the hero is stuck in an action. |
| `hero:drop_weapon([destroy])` |  |  | drops what the hero carries, true destroys it |
| `hero:take_crate()` |  |  | The hero takes a crate in the hands. |
| `hero:gather_followers()` |  |  | Brings all your followers to the hero. |
| `hero.followers` | int | read only | found by the last gathering, -1 before it |
| `hero.body` | Body |  | the look of the body |
| `hero.light` | Light |  | the light around the hero |
| `hero.tattoos` | Tattoos |  | tattoos |
| `hero.clothes` | Clothes |  | clothes and suits |
| `hero.weapons` | Weapons |  | weapons |
| `hero.inventory` | Inventory |  | things the hero carries |
| `hero.abilities` | Abilities |  | abilities |
| `hero.stats` | Stats |  | stats of the level up window |
| `hero.expressions` | Expressions |  | expressions |
| `hero.modes` | Modes |  | player modes |
| `hero.fishing` | Fishing |  | fishing |

## hero.experience — Experience

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.experience.general` | int |  | Green orbs. |
| `hero.experience.strength` | int |  | Red orbs. |
| `hero.experience.skill` | int |  | Yellow orbs. |
| `hero.experience.will` | int |  | Blue orbs. |

## hero.records — Records

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.records.chicken_kick` | num |  | The best chicken kicking result, in game units. |
| `hero.records.had_sex` | bool |  | A script flag. |
| `hero.records.had_gay_sex` | bool |  | A script flag. |

## hero.movement — Movement

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.movement.type` | choice(default, walk, jog, run) |  | The hero moves only this way. |
| `hero.movement.slow_speed` | num |  | Speed of sneaking. |
| `hero.movement.walk_speed` | num |  | Speed of a normal walk. |
| `hero.movement.jog_speed` | num |  | Speed of jogging. |
| `hero.movement.run_speed` | num |  | Speed of running. |
| `hero.movement.roll_speed` | num |  | Speed of the combat roll. |

## hero.body — Body

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.body.strength` | num |  | Looks only, does not change damage. |
| `hero.body.fatness` | num |  | How fat the hero is. |
| `hero.body.height` | num |  | Looks from developing skills. |
| `hero.body.old_age` | num |  | Wrinkles and grey hair. |
| `hero.body.horns` | num |  | Horns to the left, halo to the right. |
| `hero.body.will_marks` | num |  | Looks from learning will. |
| `hero.body.berserk` | num |  | The hero's looks under Berserk. |
| `hero.body.scar_visibility` | num |  | 100 is the game's own, 0 hides the scars. Fresh wounds are not affected. |
| `hero.body.no_scars` | bool |  | Hits leave no more wounds and scars on the hero. |
| `hero.body:remove_scars()` |  | waits, changes the save | Takes the wounds and scars off the hero. The next save keeps it. |
| `hero.body.size` | num |  | 1 is the normal height. Only the look changes. |
| `hero.body.opacity` | num |  | 0 makes the hero invisible. |
| `hero.body.tint` | color |  | Tints the whole hero. White is the normal look. |
| `hero.body.outline` | bool | reset() | A glowing outline around the hero. |
| `hero.body.outline_color` | color |  | The colour of the glowing outline. |
| `hero.body.model` | int | waits | number of the body model, nil gives the own one back |
| `hero.body.eyes` | choice(@eyes) | waits | eyes of the hero |
| `hero.body.hair` | choice(@hair) | waits | haircut |

## hero.light — Light

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.light.on` | bool |  | The hero lights up everything around. |
| `hero.light.color` | color |  | The colour of the hero's light. |
| `hero.light.inner` | num |  | Up to this distance the light is brightest. |
| `hero.light.outer` | num |  | There is no light beyond this distance. |

## hero.tattoos — Tattoos

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.tattoos:add(tattoo)` |  | waits | adds a tattoo |
| `hero.tattoos:remove(tattoo)` |  | waits | takes a tattoo off |
| `hero.tattoos:clear()` |  | waits, changes the save | Removes every tattoo from the hero at once. |

## hero.tattoos.<id> — Tattoo

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.tattoos.<id>.worn` | bool | read only | is the tattoo on |

## hero.clothes — Clothes

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.clothes.suits` | Suits |  | suits of clothes |
| `hero.clothes:wear(suit)` |  |  | puts on the pieces of a suit the hero owns |
| `hero.clothes.head_hidden` | bool |  | Still worn: armour and the rest stay the same, it is only not shown. |
| `hero.clothes.torso_hidden` | bool |  | Still worn: armour and the rest stay the same, it is only not shown. |
| `hero.clothes.hands_hidden` | bool |  | Still worn: armour and the rest stay the same, it is only not shown. |
| `hero.clothes.legs_hidden` | bool |  | Still worn: armour and the rest stay the same, it is only not shown. |
| `hero.clothes.feet_hidden` | bool |  | Still worn: armour and the rest stay the same, it is only not shown. |

## hero.clothes.suits — Suits


## hero.clothes.suits.<id> — Suit

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.clothes.suits.<id>:give()` |  | waits | gives the pieces of the suit |

## hero.weapons — Weapons

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.weapons.melee` | Melee |  | the weapon for close fight, nil without one |
| `hero.weapons.ranged` | Ranged |  | the weapon for shooting, nil without one |
| `hero.weapons.sheathed_shown` | bool |  | The sword, bow and quiver on the back are not shown. |
| `hero.weapons.size` | num |  | Your melee and ranged weapons, in hand and on the back. Only the look changes; reach stays the same. |
| `hero.weapons.blast` | choice(@blasts) |  | While the Sword of Aeons is in hand, every creature it hits explodes. The blast hurts the hero too. |
| `hero.weapons.left_hand` | choice(@hand_items) |  | an item in the left hand, none takes it away |
| `hero.weapons:equip_npc(weapon)` |  | waits | equips a weapon of the game's characters |
| `hero.weapons:sheathe()` |  |  | puts the weapons away |
| `hero.weapons:remove_all()` |  | changes the save | takes all weapons for good |
| `hero.weapons:confiscate()` |  | changes the save | takes all weapons until return_all |
| `hero.weapons.augment_slots_limited` | bool |  | Removes the game's limit. Extra slots may affect how the weapon works. |
| `hero.weapons:add_augment_slot()` |  |  | One more augmentation slot on the weapon in hand. |
| `hero.weapons.augments` | text | read only | augmentations in the weapon |
| `hero.weapons.augment_slots` | AugmentSlots |  | the slots of the weapon in the hands |

## hero.weapons.melee — Melee

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.weapons.melee.look` | choice(@melee_looks) | waits | look of the weapon |
| `hero.weapons.melee.damage` | num |  | damage multiplier of the weapon |

## hero.weapons.ranged — Ranged

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.weapons.ranged.look` | choice(@ranged_looks) | waits | look of the bow or crossbow |
| `hero.weapons.ranged.damage` | num |  | damage multiplier of the weapon |

## hero.weapons.augment_slots — AugmentSlots

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.weapons.augment_slots[n]` | choice(@augmentations) |  | what is in a slot, none takes it out |
| `hero.weapons.augment_slots.count` | int | read only | how many slots there are |
| `hero.weapons.augment_slots.damage_multiplier` | num | read only | damage with the augmentations |
| `hero.weapons.augment_slots.experience_multiplier` | num | read only | experience with the augmentations |

## hero.inventory — Inventory

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.inventory:confiscate([item])` |  | changes the save | takes items until return_all, all without a name |
| `hero.inventory:return_all()` |  |  | gives the taken items back |
| `hero.inventory.groups` | ItemGroups |  | items by kind |
| `hero.inventory:give_all()` |  | waits | gives every item of the game |
| `hero.inventory:given()` |  |  | how the last giving went, {running=, stopped=, total=, added=, failed=, existing=, skipped=, learned=, styles=} |
| `hero.inventory:stop_giving()` |  |  | stops the giving that runs |

## hero.inventory.groups — ItemGroups


## hero.inventory.groups.<id> — ItemGroup

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.inventory.groups.<id>:items()` |  |  | their definitions |
| `hero.inventory.groups.<id>:give([count])` |  | waits | gives all of them, count of each that stacks |

## hero.abilities — Abilities

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities:learn_all()` |  |  | The hero learns every ability at level one. |
| `hero.abilities:train_all()` |  |  | The hero learns every ability at the top level at once. |
| `hero.abilities:reset()` |  | changes the save | Restores the power of all abilities as in the game. |
| `hero.abilities:swap_effect(from [, to])` |  |  | shows one ability effect as another, without to it is own again |
| `hero.abilities:reset_effects()` |  |  | Forgets the effects that got into the list. |

## hero.abilities.<id> — Ability

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.<id>.level` | int |  | level, 0 when not learned |
| `hero.abilities.<id>.max_level` | int | read only | top level |
| `hero.abilities.<id>.price` | int | read only | experience for the next level |
| `hero.abilities.<id>.tuning` | Tuning |  | numbers of the ability |
| `hero.abilities.<id>:learn()` |  |  | teaches the ability |
| `hero.abilities.<id>:train(level)` |  |  | raises the level paying experience |

## hero.abilities.<id>.tuning — Tuning

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.<id>.tuning:reset()` |  |  | numbers as in the game |

## hero.abilities.<id>.tuning.<id> — Parameter

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.<id>.tuning.<id>.value` | num |  | the number at all levels, false brings the game's own back |
| `hero.abilities.<id>.tuning.<id>[n]` | num |  | the number at one level |

## hero.abilities.summon — SummonAbility : Ability

Everything of Ability.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.summon.creature` | text |  | who Summon calls next, nil for the game's own |
| `hero.abilities.summon.keep_creature` | bool |  | Kills no longer change who Summon calls. |

## hero.abilities.ghost_sword — GhostSwordAbility : Ability

Everything of Ability.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.ghost_sword.creature` | text |  | who fights instead of the ghost swords |

## hero.abilities.assassin_rush — AssassinRushAbility : Ability

Everything of Ability.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.assassin_rush.straight` | bool |  | The hero flies straight even with an enemy nearby. |

## hero.abilities.physical_shield — ShieldAbility : Ability

Everything of Ability.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.abilities.physical_shield.thorns` | bool |  | Whoever hits the hero's shield gets a share of the damage back. Allies are safe. |
| `hero.abilities.physical_shield.thorns_share` | num |  | The share of the damage of a hit the shield takes. |
| `hero.abilities.physical_shield.sound` | choice(@shield_sounds) |  | Any looped sound of the game in place of the hum of the shield, the list lets you listen. Takes effect with the next shield. |
| `hero.abilities.physical_shield.sound_muted` | bool |  | Mutes the hum of the shield. Takes effect from the next shield. |
| `hero.abilities.physical_shield.volume` | num |  | The hum of the shield only. Takes effect from the next shield. |

## hero.stats — Stats


## hero.stats.<id> — Stat

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.stats.<id>.level` | int |  | level of the stat |
| `hero.stats.<id>.max_level` | int | read only | top level |
| `hero.stats.<id>:train(level)` |  |  | raises the level paying experience |

## hero.expressions — Expressions

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.expressions:learn_all()` |  |  | The hero learns every gesture and expression. They cannot be forgotten later. |
| `hero.expressions:reset_all()` |  | waits, changes the save | Undoes the changes of all expressions. |

## hero.expressions.<id> — Expression

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.expressions.<id>.known` | bool | read only | is it learned |
| `hero.expressions.<id>:learn()` |  |  | teaches the expression |
| `hero.expressions.<id>.reaction` | choice(@expressions) |  | how people take it: another expression, "none" or nil |
| `hero.expressions.<id>.gesture` | choice(@expressions) |  | whose gesture and voice it plays, nil gives the own back |

## hero.modes — Modes

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.modes:list()` |  |  | the modes on now |
| `hero.modes:add(mode)` |  |  | puts a mode on |
| `hero.modes:remove(mode)` |  |  | takes a mode off |

## hero.modes.<id> — Mode


## hero.fishing — Fishing

| Name | Type | Notes | What it does |
|---|---|---|---|
| `hero.fishing.level` | int |  | The higher the level is above that of the fish, the heavier the catch. |
| `hero.fishing.own_weight` | bool |  | While on, every new fish weighs as much as set below. One already on the line keeps its weight. Off again after the game is restarted. |
| `hero.fishing.weight` | num |  | Used when the own weight of the catch is on. |

## world — World

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.time` | num | unit: hours | Drag the slider to change the time of day. |
| `world.time_speed` | num |  | How fast the clock runs: the higher, the faster. Freeze time overrides it. |
| `world.time_frozen` | bool |  | The clock stands still. Everything else in the world moves. |
| `world:advance_time(hour, seconds)` |  |  | moves the time to an hour |
| `world:stop_sounds()` |  |  | Cuts off every sound started from the list and by scripts. |
| `world.region` | text | read only | name of the region |
| `world.hero` | Hero |  | the hero |
| `world:reload_region()` |  |  | Loads the area again. Helps if something got stuck. |
| `world:find(definition)` |  |  | all objects of a definition |
| `world:nearby([options])` |  |  | objects around the hero, {radius=, kind="creature" or "object"} |
| `world:creatures([options])` |  |  | creatures of the location, {kind=, dead=false} |
| `world:buildings()` |  |  | buildings of the location |
| `world:objects()` |  |  | objects of the location |
| `world:open_doors()` |  |  | opens all doors of the location |
| `world:own_all_houses()` |  |  | gives the hero all houses of the location |
| `world:evict_all_houses()` |  |  | takes all houses of the location from everyone |
| `world:create(definition, pos [, options])` |  |  | creates an object or a creature, {count=, faction=, follower=} |
| `world:create_orb(pos, experience)` |  |  | an experience orb |
| `world:place(definition, pos [, options])` |  |  | puts a thing or a building the way the editor does, {facing=} |
| `world.weather` | Weather |  | the weather over the hero |
| `world.region_bounds` | bool |  | You can get into areas that are not loaded and get stuck. |
| `world.quest_region_lock` | bool |  | During a quest the game warns when leaving the area and forbids saving. |
| `world.invisible_walls_shown` | bool |  | Red lines where something unseen stops the hero, within 9 m. |
| `world.enemies_invulnerable` | bool |  | Enemies take no damage. A fight or quest may become impossible to finish. |
| `world.assassin_mode` | bool |  | The game's kill mode for the hero. |
| `world.bodyguards_limited` | bool |  | The game allows no more than two. |
| `world.fishing_on_land` | bool |  | You can fish anywhere. |
| `world.shop_theft` | bool |  | Switch on at the shop, close the menu, look at an item on the counter and press the action key. For goods laid out later, switch off and on again. |
| `world.item_limit` | bool |  | Up to 999999 potions, food, gifts and other stackable items. |
| `world.bodies_disappear` | bool |  | The bodies of the killed disappear over time. |
| `world.shop_prices` | num |  | How many times more goods cost in shops. 1 is as in the game. |
| `world.particles` | bool |  | Fire, smoke, magic and other effects. |
| `world.character_ai` | bool |  | When off, characters stop acting. |
| `world.object_updates` | bool |  | Turning this off may break scripts. |
| `world.detail_distance` | num |  | At what distance small objects disappear. 0 is as in the game. |
| `world:open_beds()` |  | changes the save | You can sleep in the beds nearby. |
| `world:open_portals()` |  | changes the save | Opens all portals for fast travel. |
| `world.creature_spawn_delay` | num | reset() | frames between creature spawns |
| `world.marker` | Marker |  | a point to come back to |
| `world.places` | Places |  | places of the game to travel to |
| `world.portals` | Portals |  | the gates between regions |
| `world.beds_opened` | int | read only | beds opened by open_beds, -1 before it |
| `world.beds` | int | read only | beds found by open_beds |
| `world.guild_seal` | GuildSeal |  | where the guild seal leads |
| `world.guard_reinforcements` | bool |  | Killed guards are no longer replaced. |
| `world.villages` | Villages |  | villages loaded now |
| `world.village` | Village |  | the village the hero is in, nil outside |
| `world.effects` | Effects |  | particle effects |
| `world.groups` | Groups |  | groups of characters |
| `world.npc_names_hidden` | bool |  | no names over the heads of characters |
| `world.layouts` | Layouts |  | saved arrangements of buildings |

## world.weather — Weather

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.weather.rain` | choice(auto, off, on) |  | Auto lets the game control the weather. |
| `world.weather.snow` | choice(auto, off, on) |  | Auto lets the game control the weather. |
| `world.weather.mist` | choice(auto, off, on) |  | Auto lets the game control the weather. |

## world.marker — Marker

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.marker.pos` | vector | read only | where the marker stands |
| `world.marker:place()` |  |  | Marks the spot where the hero stands on the minimap. |
| `world.marker:teleport_hero()` |  |  | Takes the hero to the mark. |
| `world.marker:remove()` |  |  | Removes the mark from the minimap. |
| `world.marker.failed` | bool | read only | could the marker not be placed |

## world.places — Places

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.places:teleport_hero_to(name)` |  |  | moves the hero to a place by the name the game has for it |

## world.places.<id> — Place

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.places.<id>:teleport_hero()` |  |  | moves the hero there |

## world.portals — Portals


## world.portals.<id> — Portal

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.portals.<id>.open` | bool |  | is the gate active, stays so in the save |

## world.guild_seal — GuildSeal

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.guild_seal.pos` | vector | read only | point of the guild seal |
| `world.guild_seal.angle` | num | read only, unit: degrees | direction of the guild seal |
| `world.guild_seal:set(pos, angle)` |  |  | moves the point of the guild seal |
| `world.guild_seal:set_here()` |  |  | The Guild Seal will return the hero to this spot. |
| `world.guild_seal:reset()` |  |  | The Guild Seal returns the hero where it did before. |

## world.villages — Villages


## world.villages.<id> — Village

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.villages.<id>.wanted` | bool | read only | is the hero wanted here |
| `world.villages.<id>.guards_spawned` | int | read only | how many guards the village has spawned |
| `world.villages.<id>.residents` | Residents |  | kinds of villagers |
| `world.villages.<id>.guards` | bool |  | guards of the village |
| `world.villages.<id>.guard_level` | int |  | level of the guard reinforcements |
| `world.villages.<id>.attitude` | choice(neutral, hostile, friendly) | changes the save | attitude to the hero |
| `world.villages.<id>:clear_crimes()` |  |  | forgets the crimes of the hero |
| `world.villages.<id>:disable_resident(definition)` |  |  | a kind of villager does not appear |
| `world.villages.<id>:enable_resident(definition)` |  |  | a kind of villager appears again |
| `world.villages.<id>:repopulate()` |  | changes the save | fills the village with people again |
| `world.villages.<id>:hide()` |  | changes the save | the village is left out of the game |

## world.villages.<id>.residents — Residents


## world.villages.<id>.residents.<id> — Resident

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.villages.<id>.residents.<id>.here` | int | read only | how many are here now |
| `world.villages.<id>.residents.<id>.enabled` | bool |  | do they appear in the village |

## world.effects — Effects

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.effects:create(name, target)` |  |  | a particle effect at a point or a thing, returns it |
| `world.effects:detach_all()` |  |  | Effects stay in place and stop following the hero. |
| `world.effects:remove_all()` |  |  | Removes every effect created from the menu. |

## world.groups — Groups

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.groups:create(name)` |  |  | a new group, returns it |

## world.groups.<id> — Group

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.groups.<id>.title` | text |  | name of the group |
| `world.groups.<id>.xp` | int |  | experience for killing one of them, -1 as in the game |
| `world.groups.<id>.name_shown` | bool |  | are their names shown |
| `world.groups.<id>.own_name` | text |  | a name over their heads |
| `world.groups.<id>:remove()` |  | changes the save | removes the group |

## world.layouts — Layouts

| Name | Type | Notes | What it does |
|---|---|---|---|
| `world.layouts:save(name)` |  |  | saves the arrangement of buildings |
| `world.layouts:load(name)` |  | changes the save | puts a saved arrangement in place |
| `world.layouts.load_with_region` | bool |  | The layout appears by itself when you come to this place. |
| `world.layouts.name` | text | read only | the arrangement saved or loaded last |
| `world.layouts.count` | int | read only | changes of the world it holds |
| `world.layouts.unsaved` | bool | read only | are there changes not saved |

## camera — Camera

| Name | Type | Notes | What it does |
|---|---|---|---|
| `camera.free` | bool |  | The camera flies apart from the hero. Keys: numeric keypad. |
| `camera.speed` | num |  | How fast the free camera flies. |
| `camera.controls` | choice(original, custom, editor) |  | Editor: the right mouse button turns the camera, the cursor stays for the menu. |
| `camera.pos` | vector | reset() | Where the camera stands: X, Y and height. |
| `camera.fov` | num | unit: degrees, reset() | The larger it is, the wider you see. Ctrl+click the slider to type any number; values that are too large or small spoil the picture. |
| `camera.distance` | num |  | How many times farther or closer than usual the camera stands. 1 is as in the game. |
| `camera.height` | num |  | How many metres higher or lower than usual the camera looks. Raise it for big body models. |
| `camera.side` | num |  | How many metres to the right of the hero the camera looks, below zero to the left. |
| `camera.free_tilt` | bool |  | The camera can go down to the ground or right above the hero. The game limits the tilt. |
| `camera:reset_follow()` |  |  | Resets the distance, the height, the shift and the tilt. |
| `camera.head` | Head |  | a camera at the head of the hero |
| `camera:teleport_hero()` |  |  | Takes the hero to where the camera is now. |
| `camera.scripted` | bool | read only | is the camera held by the game |
| `camera:reset()` |  |  | gives the usual camera back |
| `camera:circle(center, dolly, seconds)` |  |  | the camera circles a point |
| `camera:move(from, to, seconds)` |  |  | moves the camera and looks at a point |
| `camera:move_looking_at(from, to, look, seconds, fov)` |  |  | moves the camera looking at a point |
| `camera:shake(intensity, seconds)` |  |  | shakes the camera |
| `camera:earthquake(pos, intensity, seconds)` |  |  | an earthquake at a point |
| `camera:sees(pos)` |  |  | is the point on the screen |

## camera.head — Head

| Name | Type | Notes | What it does |
|---|---|---|---|
| `camera.head.on` | bool |  | The game's camera moves to the head and turns as usual. Talks and the inventory keep the usual camera. |
| `camera.head.ahead` | num |  | So that the face and hair stay out of sight. |
| `camera.head.above` | num |  | How far the camera is raised above the head. |

## screen — Screen

| Name | Type | Notes | What it does |
|---|---|---|---|
| `screen.hud` | bool |  | Health, will, map and everything else over the game. |
| `screen.minimap` | bool |  | The map in the corner of the screen. |
| `screen.autosave_icon` | bool |  | Saving works, but there is no icon on screen. |
| `screen.clock` | bool |  | shows the clock of the game |
| `screen.money_bag` | bool |  | shows the money bag |
| `screen:minigame_info(on, kind)` |  |  | information of a minigame |
| `screen:message(text [, seconds])` |  |  | text on the screen |
| `screen:title(text [, seconds])` |  |  | a title across the screen |
| `screen:info_message(tag)` |  |  | shows a game info message |
| `screen.info_allowed` | bool | read only | can a game info message be shown now |
| `screen:fade_out(fade_in, fade_out)` |  |  | fades the screen to black |
| `screen:fade_in()` |  |  | brings the screen back |
| `screen.overlay` | Overlay |  | values over the game |
| `screen:minimap_graphic(name)` |  |  | number of a minimap picture |

## screen.overlay — Overlay

| Name | Type | Notes | What it does |
|---|---|---|---|
| `screen.overlay.position` | bool |  | Shown in a corner of the screen while the menu is closed. |
| `screen.overlay.health` | bool |  | Shown in a corner of the screen while the menu is closed. |
| `screen.overlay.will` | bool |  | Shown in a corner of the screen while the menu is closed. |
| `screen.overlay.time` | bool |  | Shown in a corner of the screen while the menu is closed. |
| `screen.overlay.region` | bool |  | Shown in a corner of the screen while the menu is closed. |
| `screen.overlay.village` | bool |  | Shown in a corner of the screen while the menu is closed. |
| `screen.overlay.corner` | choice(top_left, top_right, bottom_left, bottom_right) |  | the corner of the values |

## quests — Quests

| Name | Type | Notes | What it does |
|---|---|---|---|
| `quests.on_quest` | bool | read only | is the hero on a quest |
| `quests.guild_messages` | bool |  | advice of the guild master |
| `quests:remove_cards()` |  | changes the save | removes quest cards from the guild |
| `quests:remove_info()` |  | changes the save | removes quest information from the screen |
| `quests:active([filter])` |  |  | the quests under way, {core=, optional=, scripts=, localized=} |
| `quests:activate(name)` |  | changes the save | starts a quest by the name the game has for it |
| `quests:deactivate(name)` |  | changes the save | stops a quest by the name the game has for it |

## quests.<id> — Quest

| Name | Type | Notes | What it does |
|---|---|---|---|
| `quests.<id>.active` | bool | read only | is the quest active |
| `quests.<id>.completed` | bool | read only | is the quest completed |
| `quests.<id>:activate()` |  | changes the save | starts the quest |
| `quests.<id>:deactivate()` |  | changes the save | stops the quest |
| `quests.<id>.has_card` | bool | read only | does the active quest have a card |
| `quests.<id>:complete()` |  | changes the save | completes an active quest that has a card |

## timers — Timers

| Name | Type | Notes | What it does |
|---|---|---|---|
| `timers:create([seconds])` |  |  | a new timer |

## game — Game

| Name | Type | Notes | What it does |
|---|---|---|---|
| `game:save()` |  |  | Writes the Autosave slot; your own slots are not touched. |
| `game:checkpoint()` |  |  | If the hero dies, the game continues from here. |
| `game.can_save` | bool | read only | can the game be saved now |
| `game.save_blocked` | text | read only | why the game can't be saved now, empty when it can |
| `game:last_save()` |  |  | true or false and why, nil before the first save |
| `game:return_point()` |  |  | what snapshot took and how the last use went, {taken=, time=, health=, gold=, result=} |
| `game:set_save_point(pos)` |  |  | moves the save point |
| `game:snapshot()` |  |  | Place, health, will, gold, experience, morality, body looks, time of day and the weather of the menu. |
| `game:rollback()` |  |  | Without loading a save. Items, abilities, quests, renown, clothes, hair, tattoos, the dead and the broken do not come back. The point lasts until you quit and goes into a save loaded later. |
| `game:exit_to_menu()` |  | changes the save | leaves to the main menu |
| `game.cutscene` | Cutscene |  | the cutscene being shown |
| `game.combat_music` | bool |  | combat music |
| `game.speed` | num |  | Game speed |
| `game.slow_motion` | bool |  | The whole world moves slower. |
| `game.slow_motion_everywhere` | bool | kept between launches | Needs a restart. |
| `game.update_rate` | int | kept between launches | How often the game updates its events: movement, combat, character behaviour. This is not the picture FPS. The game uses 15; other values may break it. Needs a restart. |
| `game.window` | Window |  | the window of the game |
| `game.mouse` | Mouse |  | the mouse in the game |
| `game.version` | text | read only | version of the mod |
| `game.api_version` | int | read only | grows when a change of the API can break scripts |

## game.cutscene — Cutscene

| Name | Type | Notes | What it does |
|---|---|---|---|
| `game.cutscene.playing` | bool | read only | is a cutscene playing |
| `game.cutscene.skippable` | bool |  | can the cutscene be skipped |
| `game.cutscene.always_skippable` | bool |  | Some cutscenes are not made to be skipped, and a quest may break. |

## game.window — Window

| Name | Type | Notes | What it does |
|---|---|---|---|
| `game.window.windowed` | bool | kept between launches | The game runs in a window, not full screen. Needs a game restart. |
| `game.window.desktop_resolution` | bool | kept between launches | Fixes the stretched main menu. Needs a restart. |
| `game.window.width` | int | kept between launches | Picture width in pixels. Needs a game restart. |
| `game.window.height` | int | kept between launches | Picture height in pixels. Needs a game restart. |

## game.mouse — Mouse

| Name | Type | Notes | What it does |
|---|---|---|---|
| `game.mouse.sensitivity` | num | kept between launches | How fast the free camera turns with the mouse. |
| `game.mouse.possess_sensitivity` | num | kept between launches | How fast the camera of a controlled creature turns, as a part of the sensitivity above. |
| `game.mouse.invert_x` | bool | kept between launches | Mouse right, camera left. |
| `game.mouse.invert_y` | bool | kept between launches | Mouse up, camera down. |
| `game.mouse.absolute` | bool | kept between launches | For remote desktop, virtual machines and tablets. |

## menu — Menu

| Name | Type | Notes | What it does |
|---|---|---|---|
| `menu.theme` | choice(@themes) | kept between launches | The look of the menu from a folder in FableMenu\\themes. Put your own theme folder there. |
| `menu.color` | choice(gold, blue, green, purple, custom) | kept between launches | The colour of highlighted buttons in the menu. |
| `menu.side` | choice(left, right) | kept between launches | Puts the menu to the left or right side. With the mouse it can be moved anywhere. |
| `menu.opacity` | num | kept between launches | How much the game shows through the menu. |
| `menu.scale` | num | kept between launches | Scale of text and buttons. |
| `menu.language` | choice(@languages) | kept between launches | The language changes at once. New translations appear in this list by themselves. |
| `menu.remember_toggles` | bool | kept between launches | What is on stays on after a restart. |
| `menu.show_hidden` | bool | kept between launches | Hidden creatures, objects and spells appear in the lists. They can crash the game. |
| `menu.detailed_log` | bool | kept between launches | More messages in FableMenu.log. |
| `menu:reload_theme()` |  |  | Reads the files of the theme again, handy while you edit them. |
| `menu:edit_theme()` |  |  | Colors, sizes, fonts and pictures of the menu. Changes show at once, the theme is saved as its own folder. |
| `menu:reset_panel()` |  |  | Gives the menu its usual size and place back. It is dragged by an empty spot and resized by its edges. |
| `menu:reload_language()` |  |  | If you edit the translation files, changes are picked up without a restart. |
| `menu:reset_warnings()` |  |  | Bring back all warnings |
| `menu:reset_keys()` |  | changes the save | All keys go back to the defaults. |
| `menu.mark_open_cards` | bool | kept between launches | mark what has its card open |

## building — Building : Thing

Everything of Thing.

| Name | Type | Notes | What it does |
|---|---|---|---|
| `building.house` | bool | read only | can it be owned |
| `building.shop` | bool | read only | is it a shop |
| `building.occupied` | bool | read only | is the house lived in |
| `building.owned` | bool | read only | does the house belong to the hero |
| `building:own()` |  | changes the save | gives the house to the hero |
| `building:rent()` |  | changes the save | rents the house out |
| `building:evict()` |  | changes the save | takes the house from everyone |
| `building.doors_locked` | bool |  | are the doors locked |
| `building:release_doors()` |  |  | gives the doors back to the schedule of the village |

## timer — Timer

| Name | Type | Notes | What it does |
|---|---|---|---|
| `timer.seconds` | int |  | seconds left |
| `timer:remove()` |  |  | removes the timer |

## effect — Effect

| Name | Type | Notes | What it does |
|---|---|---|---|
| `effect.pos` | vector | read only | where it is |
| `effect.valid` | bool | read only | false when it has played out or was removed |
| `effect:remove()` |  |  | takes this effect away |

## sound — Sound

| Name | Type | Notes | What it does |
|---|---|---|---|
| `sound.name` | text | read only | the event of the sound |
| `sound.looped` | bool | read only | it goes round until stopped |
| `sound:stop()` |  |  | stops it |
