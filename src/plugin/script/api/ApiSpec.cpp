#include "ApiSpec.h"

namespace Api {

// "=id" is a function of the menu, "@key" a function of the mod.
// "# covers:" names the functions of the menu a member of the mod stands for,
// "# excluded:" the ones that have no place in scripts.
// The compiler has a limit on the length of one literal, hence the pieces.
const char *const spec =
    R"spec(
class Thing -- an object of the world
  health num @thing_health -- health
  max_health num @thing_max_health -- health limit
  pos vector @thing_pos -- position {x, y, z}
  definition text @thing_definition ro -- the name of the object definition
  name text @thing_name ro -- the name as the menu shows it
  valid bool @thing_valid ro -- false when the object is gone
  map_mark bool @thing_map_mark -- a red dot on the minimap
  bring() @thing_bring -- moves the object to the hero
  teleport_hero() @thing_teleport_hero -- moves the hero to the object
  hidden bool @thing_hidden danger -- the game leaves the object out
  physics bool @thing_physics -- is the object moved by physics
  facing vector @thing_facing -- where it looks
  up_direction vector @thing_up -- where its top points
  open_door() @thing_open_door -- opens a door
  close_door() @thing_close_door -- closes a door
  take() @thing_take -- moves the object into the hero's inventory
  delete() @thing_delete danger -- removes the object for good
  play_sound(name [, volume]) @thing_play_sound -- plays a sound on the object, volume 0 to 1, returns it
  text text @thing_text reset:@thing_text -- what is written on it
  container Container @thing_container -- the contents, nil when it holds nothing
  look Look -- how the object looks
  light ThingLight @thing_light -- the light of the object, nil without one

class Creature : Thing -- a living thing
  speed num @creature_speed -- action speed multiplier, above zero
  killable bool @creature_killable -- can the creature be killed
  attitude Attitude -- how the creature treats the hero
  kill() @creature_kill danger -- kills the creature
  opinion(kind) @creature_opinion -- what the creature thinks of the hero, kind 0 to 4
  post_deed(deed, recipient) @creature_post_deed -- tells another creature of a deed
  dead bool @creature_dead ro -- a dead creature or a body
  enemy bool @creature_enemy -- is it the hero's enemy
  ally bool @creature_ally ro -- is it on the hero's side
  replace() @creature_replace danger -- puts a new creature of the kind in place of a body
  bodyguard bool @creature_bodyguard danger -- goes with the hero
  stop_action() @creature_stop -- stops what it is doing
  name_shown bool @creature_name_shown -- is the name over the head shown
  own_name text @creature_own_name reset:@creature_own_name -- a name of your own over the head
  group choice(@npc_group_choices) @creature_group -- the group of characters, none takes it out
  death_xp int @creature_death_xp reset:@creature_death_xp -- experience for killing this one
  kind_death_xp int @creature_kind_xp reset:@creature_kind_xp -- experience for killing any of this kind
  faction choice(@factions) @creature_faction -- the faction
  brain choice(@brains) @creature_brain danger -- how the creature thinks
  combat_style choice(@combat_styles) @creature_style -- how the creature fights
  fixed_attitude choice(@attitudes) @creature_fixed_attitude -- the attitude kept to, game lets it change
  set_opinion(kind, value) @creature_set_opinion -- sets what it thinks of the hero, kind 0 to 4, value -1 to 1
  forget_hero() @creature_forget_hero -- forgets what the hero did
  hero_deed(deed) @creature_hero_deed -- the hero does something to this one
  deeds() @creature_deeds -- the deeds hero_deed takes
  hands Hands @creature_hands -- what is held, nil for one that holds nothing
  fight_with(weapon) @creature_fight_with -- fights with this weapon from now on
  own_weapons() @creature_own_weapons -- gives the own weapons back
  marriage Marriage -- marriage
  animate(name [, options]) @creature_animate wait -- plays an animation, {loop=, physics=, movement=, look=, freeze=, wait=, priority=, repeats=}
  modes CreatureModes -- modes of the creature

class Hands -- what a creature holds, none empties a place
  right choice(@hold_choices) @hands_right -- the right hand
  left choice(@hold_choices) @hands_left -- the left hand
  back1 choice(@hold_choices) @hands_back1 -- the first place on the back, weapons only
  back2 choice(@hold_choices) @hands_back2 -- the second place on the back, weapons only
  hold_both(item) @hands_both -- a weapon into both hands

class Marriage -- marriage of a character
  marriageable bool @marriage_marriageable ro -- can the hero marry this one
  make_marriageable() @marriage_make danger -- lets the hero marry this one
  marry() @marriage_marry -- marries the hero
  divorce() @marriage_divorce -- divorces
  have_sex() @marriage_sex -- with the hero
  dowry int @marriage_dowry reset:@marriage_dowry -- dowry of the group of the character
  game_dowry int @marriage_game_dowry ro -- dowry of the group in the game
  own_dowry int @marriage_own_dowry reset:@marriage_own_dowry -- what this one brings
  take_dowry_of(group) @marriage_dowry_of -- brings what another group brings, by its number

class CreatureModes -- modes of a creature
  add(mode) @creature_add_mode -- puts a mode on
  remove(mode) @creature_remove_mode -- takes a mode off
  reset() @creature_reset_modes -- takes all modes off

class Look -- how an object looks
  size num @look_size -- size, 0.3 to 2.5
  opacity num @look_opacity -- 0 to 1
  tint color @look_tint -- tint
  glow bool @look_glow -- outline
  glow_color color @look_glow_color -- color of the outline
  eyes choice(@eyes) @look_eyes wait -- eyes of a creature
  model int @look_model wait reset:@look_model -- number of the model
  weapon_models(slot) @look_weapon_models -- models for the weapon in back1, back2, right, left or both
  set_weapon_model(slot, model) @look_set_weapon_model wait -- changes the model of a weapon, 0 gives the own one back

class ThingLight -- the light of an object
  on bool @light_on -- is it on
  inner num @light_inner -- inner radius, 0 to 20
  outer num @light_outer -- outer radius, 0 to 50
  color color @light_color -- color

class Container -- the contents of a chest or another container
  chest bool @container_chest ro -- is it a chest
  open bool @container_open -- is the chest open
  gold int @container_gold -- gold in it
  items() @container_items -- what is in it
  add(definition) @container_add -- puts an item in
  remove(definition) @container_remove -- takes an item out
  keys int @container_keys reset:@container_keys -- keys this chest asks for
  kind_keys int @container_kind_keys reset:@container_kind_keys -- keys chests of this kind ask for

class Attitude -- how a creature treats the hero
  id text @attitude_id ro -- number of the attitude
  name text @attitude_name ro -- name of the attitude

class Building : Thing -- a house or a shop
  house bool @building_house ro -- can it be owned
  shop bool @building_shop ro -- is it a shop
  occupied bool @building_occupied ro -- is the house lived in
  owned bool @building_owned ro -- does the house belong to the hero
  own() @building_own danger -- gives the house to the hero
  rent() @building_rent danger -- rents the house out
  evict() @building_evict danger -- takes the house from everyone
  doors_locked bool @building_doors_locked -- are the doors locked
  release_doors() @building_release_doors -- gives the doors back to the schedule of the village

class Hero : Creature -- the hero
  pos vector =pos
  speed num =spdmul
  will int =mp
  max_will int =maxmp
  gold int =gold
  age num =age
  drunkenness num =drunk
  drink_animation bool =drink_anim -- potions are drunk with the animation, as beer is
  quick_beer bool =beer_quick -- beer and other drinks are drunk at once
  body_shape bool =bodyshape -- with another body the hero also takes its bone morphs
  body_eyes bool =bodyeyes -- and its eyes
  body_anims bool =bodyanims -- and its animations
  morality int =moral
  renown int =rentotal
  renown_level int =renlvl
  renown_in_level int =reninlvl
  add_renown(points) @hero_add_renown -- gives renown
  experience Experience -- experience points by kind
  records Records -- marks the game keeps about the hero
  can_use_weapons bool =canweapon
  can_use_will bool =canwill
  input_enabled bool @hero_input danger -- whether the player steers the hero
  loudness num =sndmul
  visibility num =vismul
  facing vector =fwd
  up_direction vector =up
  adrenaline num =adr
  velocity vector =vel
  young bool =teen
  title text @hero_title -- the title of the hero, OBJECT_HERO_TITLE...
  aggressive bool =aggr
  god bool =god
  infinite_health bool =inf_hp
  infinite_will bool =inf_will
  can_jump bool =jump
  sprint bool =sprint
  movement Movement -- how the hero walks
  gravity bool =grav
  collisions bool =coll
  physics bool =physon
  give(item [, count]) @hero_give -- puts items into the inventory, returns how many
  respawn(definition [, options]) @hero_respawn wait danger -- respawns as a definition, {pos=, recreate=}
  stop_action() =finish
  drop_weapon([destroy]) @hero_drop_weapon -- drops what the hero carries, true destroys it
  take_crate() =crate
  gather_followers() =gather
  followers int @hero_followers ro -- found by the last gathering, -1 before it
  body Body -- the look of the body
  light Light -- the light around the hero
  tattoos Tattoos -- tattoos
  clothes Clothes -- clothes and suits
  weapons Weapons -- weapons
  inventory Inventory -- things the hero carries
  abilities Abilities -- abilities
  stats Stats -- stats of the level up window
  expressions Expressions -- expressions
  modes Modes -- player modes
  fishing Fishing -- fishing
# covers: hp maxhp mp maxmp rengive renpts title chardef resppos reinit resp
# covers: anim aloop aphys amove alook alast await aprio anum aplay dropit destroydrop inoff inon

class Experience -- experience points by kind
  general int =xpg
  strength int =xps
  skill int =xpk
  will int =xpw

class Records -- marks the game keeps about the hero
  chicken_kick num =chicken
  had_sex bool =sexdone
  had_gay_sex bool =gaydone

class Movement -- how the hero walks
  type choice(default,walk,jog,run) =movetype
  slow_speed num =mvslow
  walk_speed num =mvwalk
  jog_speed num =mvjog
  run_speed num =mvrun
  roll_speed num =mvroll

class Body -- the look of the body
  strength num =mstr
  fatness num =mfat
  height num =mskl
  old_age num =mage
  horns num =malign
  will_marks num =mwill
  berserk num =mbers
  scar_visibility num =scarsvis
  no_scars bool =scarsoff
  remove_scars() =scarsclear wait danger
  size num =scale
  opacity num =alpha scale:255
  tint color =hcolor
  outline bool =hion reset:hloff
  outline_color color =hlcolor
  model int @hero_model wait -- number of the body model, nil gives the own one back
  eyes choice(@eyes) @hero_eyes wait -- eyes of the hero
  hair choice(@hair) @hero_hair wait -- haircut
# covers: bodymodel eyes hair hloff

class Light -- the light around the hero
  on bool =lon
  color color =lcolor
  inner num =lin
  outer num =lout

set Tattoos of Tattoo = tattoos -- tattoos
  add(tattoo) @tattoo_add wait -- adds a tattoo
  remove(tattoo) @tattoo_remove wait -- takes a tattoo off
  clear() =tatoff wait danger

class Tattoo -- a tattoo
  worn bool @tattoo_worn ro -- is the tattoo on
# covers: tattoo

class Clothes -- clothes and suits
  suits Suits -- suits of clothes
  wear(suit) @clothes_wear -- puts on the pieces of a suit the hero owns
  head_hidden bool =hidehead
  torso_hidden bool =hidetorso
  hands_hidden bool =hidehands
  legs_hidden bool =hidelegs
  feet_hidden bool =hidefeet
# covers: wear

set Suits of Suit = suits -- suits of clothes

class Suit -- a suit of clothes
  give() @suit_give wait -- gives the pieces of the suit

class Weapons -- the weapons of the hero
  melee Melee @weapons_melee -- the weapon for close fight, nil without one
  ranged Ranged @weapons_ranged -- the weapon for shooting, nil without one
  sheathed_shown bool =hidesheath inverted
  size num =wsize
  blast choice(@blasts) =blast
  left_hand choice(@hand_items) @weapons_left_hand -- an item in the left hand, none takes it away
  equip_npc(weapon) @weapons_equip_npc wait -- equips a weapon of the game's characters
  sheathe() @weapons_sheathe -- puts the weapons away
  remove_all() @weapons_remove_all danger -- takes all weapons for good
  confiscate() @weapons_confiscate danger -- takes all weapons until return_all
  augment_slots_limited bool =auglimit inverted
  add_augment_slot() =augslot
  augments text @weapons_augments ro -- augmentations in the weapon
  augment_slots AugmentSlots -- the slots of the weapon in the hands
# covers: npcweapon augname

class AugmentSlots -- augmentation slots of the weapon in the hands
  [] choice(@augmentations) @augment_slot -- what is in a slot, none takes it out
  count int @augment_count ro -- how many slots there are
  damage_multiplier num @augment_damage ro -- damage with the augmentations
  experience_multiplier num @augment_experience ro -- experience with the augmentations

class Melee -- the weapon for close fight
  look choice(@melee_looks) @melee_look wait -- look of the weapon
  damage num @melee_damage -- damage multiplier of the weapon
# covers: meleelook wdmg wdmgreset

class Ranged -- the weapon for shooting
  look choice(@ranged_looks) @ranged_look wait -- look of the bow or crossbow
  damage num @ranged_damage -- damage multiplier of the weapon
# covers: rangedlook lefthand

class Inventory -- the things the hero carries
  confiscate([item]) @inventory_confiscate danger -- takes items until return_all, all without a name
  return_all() @inventory_return_all -- gives the taken items back
  groups ItemGroups -- items by kind
  give_all() @inventory_give_all wait -- gives every item of the game
  given() @inventory_given -- how the last giving went, {running=, stopped=, total=, added=, failed=, existing=, skipped=, learned=, styles=}
  stop_giving() @inventory_stop_giving -- stops the giving that runs

set ItemGroups of ItemGroup = item_groups -- items by kind

class ItemGroup -- items of one kind
  items() @group_items -- their definitions
  give([count]) @group_give wait -- gives all of them, count of each that stacks
)spec"
    R"spec(
set Abilities of Ability = abilities -- abilities
  learn_all() =learnall
  train_all() =maxall
  reset() =abresetall danger
  swap_effect(from [, to]) @abilities_swap_effect -- shows one ability effect as another, without to it is own again
  reset_effects() =fxclear
# covers: ability abresetall abreset fxsrc fxdst

class Ability -- an ability
  level int @ability_level -- level, 0 when not learned
  max_level int @ability_max_level ro -- top level
  price int @ability_price ro -- experience for the next level
  tuning Tuning -- numbers of the ability
  learn() @ability_learn -- teaches the ability
  train(level) @ability_train -- raises the level paying experience

set Tuning of Parameter = tuning -- numbers of an ability
  reset() @tuning_reset -- numbers as in the game

class Parameter -- a number of an ability
  value num @tuning_value -- the number at all levels, false brings the game's own back
  [] num @tuning_level -- the number at one level
# covers: abreset

class SummonAbility : Ability -- summoning
  creature text @summon_creature -- who Summon calls next, nil for the game's own
  keep_creature bool =keepsummon
# covers: summonwho

class GhostSwordAbility : Ability -- ghost sword
  creature text @ghost_creature -- who fights instead of the ghost swords
# covers: ghostwho

class AssassinRushAbility : Ability -- assassin rush
  straight bool =norush

class ShieldAbility : Ability -- physical shield
  thorns bool =thorns
  thorns_share num =thornspct scale:100
  sound choice(@shield_sounds) =shieldsound
  sound_muted bool =shieldmute
  volume num =shieldvol scale:100

set Stats of Stat = stats -- the stats of the level up window

class Stat -- a stat
  level int @stat_level -- level of the stat
  max_level int @stat_max_level ro -- top level
  train(level) @stat_train -- raises the level paying experience

set Expressions of Expression = expressions -- expressions
  learn_all() =learnexp
  reset_all() =exresetall wait danger
# covers: exsel exreact exgest exreset

class Expression -- an expression
  known bool @expression_known ro -- is it learned
  learn() @expression_learn -- teaches the expression
  reaction choice(@expressions) @expression_reaction -- how people take it: another expression, "none" or nil
  gesture choice(@expressions) @expression_gesture -- whose gesture and voice it plays, nil gives the own back

set Modes of Mode = modes -- player modes
  list() @mode_list -- the modes on now
  add(mode) @mode_add -- puts a mode on
  remove(mode) @mode_remove -- takes a mode off
# covers: pmode pmodeadd

class Mode -- a player mode

class Fishing -- fishing
  level int =fishlvl
  own_weight bool =fishset
  weight num =fishwgt
)spec"
    R"spec(
class World -- the world
  time num =time unit:hours
  time_speed num =tspeed
  time_frozen bool =freeze
  advance_time(hour, seconds) @world_advance_time -- moves the time to an hour
  stop_sounds() =sndstop
  region text @world_region ro -- name of the region
  hero Hero -- the hero
  reload_region() =reload
  find(definition) @world_find -- all objects of a definition
  nearby([options]) @world_nearby -- objects around the hero, {radius=, kind="creature" or "object"}
  creatures([options]) @world_creatures -- creatures of the location, {kind=, dead=false}
  buildings() @world_buildings -- buildings of the location
  objects() @world_objects -- objects of the location
  open_doors() =doors -- opens all doors of the location
  own_all_houses() =ownall -- gives the hero all houses of the location
  evict_all_houses() =evict -- takes all houses of the location from everyone
  create(definition, pos [, options]) @world_create -- creates an object or a creature, {count=, faction=, follower=}
  create_orb(pos, experience) @world_create_orb -- an experience orb
  place(definition, pos [, options]) @world_place -- puts a thing or a building the way the editor does, {facing=}
  weather Weather -- the weather over the hero
  region_bounds bool =nobounds inverted
  quest_region_lock bool =qreg
  invisible_walls_shown bool =walls
  enemies_invulnerable bool =enemygod
  assassin_mode bool =killmode
  bodyguards_limited bool =bodyguards inverted
  fishing_on_land bool =landfish
  shop_theft bool =takeshop
  item_limit bool =itemlimit inverted
  bodies_disappear bool =decay
  shop_prices num =trade
  particles bool =parton
  character_ai bool =updai
  object_updates bool =updobj
  detail_distance num =fade
  open_beds() =beds danger
  open_portals() =portall danger
  creature_spawn_delay num @world_spawn_delay reset:@world_spawn_delay -- frames between creature spawns
  marker Marker -- a point to come back to
  places Places -- places of the game to travel to
  portals Portals -- the gates between regions
  beds_opened int @world_beds_opened ro -- beds opened by open_beds, -1 before it
  beds int @world_beds ro -- beds found by open_beds
  guild_seal GuildSeal -- where the guild seal leads
  guard_reinforcements bool =vgstop inverted
  villages Villages -- villages loaded now
  village Village @world_village -- the village the hero is in, nil outside
  effects Effects -- particle effects
  groups Groups -- groups of characters
  npc_names_hidden bool @world_hide_names -- no names over the heads of characters
  layouts Layouts -- saved arrangements of buildings
# covers: tman tmid tmor tnoon teve cfac cfollow cspawn orbmake

class Weather -- the weather over the hero
  rain choice(auto,off,on) =rain
  snow choice(auto,off,on) =snow
  mist choice(auto,off,on) =mist

class Marker -- a point to come back to
  pos vector @marker_pos ro -- where the marker stands
  place() =mark
  teleport_hero() =marktp
  remove() =markoff
  failed bool @marker_failed ro -- could the marker not be placed

set Places of Place = places -- places of the game
  teleport_hero_to(name) @places_go -- moves the hero to a place by the name the game has for it

class Place -- a place of the game
  teleport_hero() @place_go -- moves the hero there

set Portals of Portal = portals -- the gates between regions

class Portal -- a gate between regions
  open bool @portal_open -- is the gate active, stays so in the save

class GuildSeal -- where the guild seal leads
  pos vector @seal_pos ro -- point of the guild seal
  angle num @seal_angle ro unit:degrees -- direction of the guild seal
  set(pos, angle) @seal_set -- moves the point of the guild seal
  set_here() =recall
  reset() =recallback

set Villages of Village = villages -- villages

class Village -- a village
  wanted bool @village_wanted ro -- is the hero wanted here
  guards_spawned int @village_guards_spawned ro -- how many guards the village has spawned
  residents Residents -- kinds of villagers
  guards bool @village_guards -- guards of the village
  guard_level int @village_guard_level -- level of the guard reinforcements
  attitude choice(neutral,hostile,friendly) @village_attitude danger -- attitude to the hero
  clear_crimes() @village_clear_crimes -- forgets the crimes of the hero
  disable_resident(definition) @village_disable_resident -- a kind of villager does not appear
  enable_resident(definition) @village_enable_resident -- a kind of villager appears again
  repopulate() @village_repopulate danger -- fills the village with people again
  hide() @village_hide danger -- the village is left out of the game
# covers: vguards vglvl vatt vcrimes vdis ven vrepop vlimbo

set Groups of Group = npc_groups -- groups of characters
  create(name) @groups_create -- a new group, returns it

class Group -- a group of characters
  title text @group_title -- name of the group
  xp int @group_xp -- experience for killing one of them, -1 as in the game
  name_shown bool @group_name_shown -- are their names shown
  own_name text @group_own_name -- a name over their heads
  remove() @group_remove danger -- removes the group

set Residents of Resident = residents -- kinds of villagers

class Resident -- a kind of villager
  here int @resident_here ro -- how many are here now
  enabled bool @resident_enabled -- do they appear in the village
# covers: vdef cfilter killall tpall

class Effects -- particle effects
  create(name, target) @effects_create -- a particle effect at a point or a thing, returns it
  detach_all() =partdet
  remove_all() =partkill
# covers: partname partpos partat partgo

class Effect -- a particle effect
  pos vector @thing_pos ro -- where it is
  valid bool @effect_valid ro -- false when it has played out or was removed
  remove() @effect_remove -- takes this effect away

class Sound -- a sound a script started
  name text @sound_name ro -- the event of the sound
  looped bool @sound_looped ro -- it goes round until stopped
  stop() @sound_stop -- stops it

class Layouts -- saved arrangements of buildings
  save(name) @layouts_save -- saves the arrangement of buildings
  load(name) @layouts_load danger -- puts a saved arrangement in place
  load_with_region bool =lauto
  name text @layouts_name ro -- the arrangement saved or loaded last
  count int @layouts_count ro -- changes of the world it holds
  unsaved bool @layouts_unsaved ro -- are there changes not saved
# covers: lname lsave lload
)spec"
    R"spec(
class Camera -- the camera
  free bool =freecam
  speed num =camspeed
  controls choice(original,custom,editor) =cammode
  pos vector =camxyz reset:off=campos
  fov num =fov unit:degrees reset:off=fovon
  distance num =cdist
  height num =cheight
  side num =cside
  free_tilt bool =ctilt
  reset_follow() =creset
  head Head -- a camera at the head of the hero
  teleport_hero() =tpcam
  scripted bool @camera_scripted ro -- is the camera held by the game
  reset() @camera_back -- gives the usual camera back
  circle(center, dolly, seconds) @camera_circle -- the camera circles a point
  move(from, to, seconds) @camera_move -- moves the camera and looks at a point
  move_looking_at(from, to, look, seconds, fov) @camera_move_looking_at -- moves the camera looking at a point
  shake(intensity, seconds) @camera_shake -- shakes the camera
  earthquake(pos, intensity, seconds) @camera_earthquake -- an earthquake at a point
  sees(pos) @camera_sees -- is the point on the screen

class Head -- a camera at the head of the hero
  on bool =fphead
  ahead num =fpahead
  above num =fpabove

class Screen -- what is on the screen
  hud bool =hud
  minimap bool =minimap
  autosave_icon bool =hideauto inverted
  clock bool @screen_clock -- shows the clock of the game
  money_bag bool @screen_money_bag -- shows the money bag
  minigame_info(on, kind) @screen_minigame_info -- information of a minigame
  message(text [, seconds]) @screen_message -- text on the screen
  title(text [, seconds]) @screen_title -- a title across the screen
  info_message(tag) @screen_info_message -- shows a game info message
  info_allowed bool @screen_info_allowed ro -- can a game info message be shown now
  fade_out(fade_in, fade_out) @screen_fade_out -- fades the screen to black
  fade_in() @screen_fade_in -- brings the screen back
  overlay Overlay -- values over the game
  minimap_graphic(name) @screen_minimap_graphic -- number of a minimap picture

class Overlay -- the values over the game
  position bool =ovpos
  health bool =ovhp
  will bool =ovwill
  time bool =ovtime
  region bool =ovregion
  village bool =ovvillage
  corner choice(top_left,top_right,bottom_left,bottom_right) =ovcorner -- the corner of the values

set Quests of Quest = quests -- quests
  on_quest bool @quests_on_quest ro -- is the hero on a quest
  guild_messages bool @quests_guild_messages -- advice of the guild master
  remove_cards() @quests_remove_cards danger -- removes quest cards from the guild
  remove_info() @quests_remove_info danger -- removes quest information from the screen
  active([filter]) @quests_active -- the quests under way, {core=, optional=, scripts=, localized=}
  activate(name) @quests_activate danger -- starts a quest by the name the game has for it
  deactivate(name) @quests_deactivate danger -- stops a quest by the name the game has for it

class Quest -- a quest
  active bool @quest_active ro -- is the quest active
  completed bool @quest_completed ro -- is the quest completed
  activate() @quest_activate danger -- starts the quest
  deactivate() @quest_deactivate danger -- stops the quest
  has_card bool @quest_has_card ro -- does the active quest have a card
  complete() @quest_complete danger -- completes an active quest that has a card
# covers: qon qoff

class Timers -- timers of the game
  create([seconds]) @timers_create -- a new timer

class Timer -- a timer of the game
  seconds int @timer_seconds -- seconds left
  remove() @timer_remove -- removes the timer
)spec"
    R"spec(
class Game -- the game itself
  save() =save
  checkpoint() =checkpoint
  can_save bool @game_can_save ro -- can the game be saved now
  save_blocked text @game_save_blocked ro -- why the game can't be saved now, empty when it can
  last_save() @game_last_save -- true or false and why, nil before the first save
  return_point() @game_return_point -- what snapshot took and how the last use went, {taken=, time=, health=, gold=, result=}
  set_save_point(pos) @game_set_save_point -- moves the save point
  snapshot() =snapshot
  rollback() =rollback
  exit_to_menu() @game_exit_to_menu danger -- leaves to the main menu
  cutscene Cutscene -- the cutscene being shown
  combat_music bool @game_combat_music -- combat music
  speed num =spdmul
  slow_motion bool =slowmo
  slow_motion_everywhere bool =islow saved
  update_rate int =ifps saved
  window Window -- the window of the game
  mouse Mouse -- the mouse in the game
  version text @game_version ro -- version of the mod
  api_version int @game_api_version ro -- grows when a change of the API can break scripts

class Cutscene -- the cutscene being shown
  playing bool @cutscene_playing ro -- is a cutscene playing
  skippable bool @cutscene_skippable -- can the cutscene be skipped
  always_skippable bool =skipcut

class Window -- the window of the game
  windowed bool =iwin saved
  desktop_resolution bool =inative saved
  width int =iw saved
  height int =ih saved

class Mouse -- the mouse in the game
  sensitivity num =msens saved
  possess_sensitivity num =psens saved
  invert_x bool =minvx saved
  invert_y bool =minvy saved
  absolute bool =mabs saved

class Menu -- the mod itself
  theme choice(@themes) =mtheme saved
  color choice(gold,blue,green,purple,custom) =mcolor saved
  side choice(left,right) =mside saved
  opacity num =mopacity scale:100 saved
  scale num =mscale saved
  language choice(@languages) =mlang saved
  remember_toggles bool =remember saved
  show_hidden bool =showcrash saved
  detailed_log bool =ilog saved
  reload_theme() =themere
  edit_theme() =themeedit
  reset_panel() =panelreset
  reload_language() =langre
  reset_warnings() =askagain
  reset_keys() =keyreset danger
  mark_open_cards bool @menu_mark_open saved -- mark what has its card open

global hero Hero
global world World
global camera Camera
global screen Screen
global quests Quests
global timers Timers
global game Game
global menu Menu

# excluded: eat console scriptnew scriptstop scriptfolder dev givemodel buildwin mpinall setsave cmodel cadv
# excluded: qcore qopt qscr qloc cname cid ccount cpos getpos oname oid ospawn orbval qname
# excluded: bfollow bdist bturn gmode gspace gsnap gstep gang gundo
)spec";

} // namespace Api
