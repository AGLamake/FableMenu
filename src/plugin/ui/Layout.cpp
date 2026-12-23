#include "Layout.h"
#include "../../gui/log.h"

// Made from the menu mockup, kept by hand since.
// The syntax is in LayoutSpec.h; titles and names are in lang.ini.
// The pages of the game's own menu are named and ordered as there.
const char *const menuLayoutText = R"(
@ home home
# -
= - : ~home
| game
@ world sun
# -
# world_time_weather
= world_time_day : ~clock freeze tspeed
= world_weather : rain snow mist
+ time tmid tmor tnoon teve tman
# world_rules
= world_enemies_combat : enemygod killmode bodyguards
= world_world : landfish takeshop itemlimit decay skipcut
= world_screen : hud minimap hideauto parton
= world_overlay : ovpos ovhp ovwill ovtime ovregion ovvillage ovcorner
=> world_careful : updai updobj trade fade spdmul
@ near eye
# -
# near_creatures
= - : ~near:crt
+ cfilter killall tpall mpin mpinall
# near_objects
= - : ~near:obj
@ vil house
# -
# vil_attitude_guards
= - : ~vilhead
= vil_attitude_hero : ~vatt
= vil_guards : vguards vglvl vgstop ~guards
+ vatt vcrimes
# vil_residents
= - : ~residents
=> vil_other_kinds : vdef vdis ven
= vil_whole_village : vrepop vlimbo
# vil_buildings
= - : ~near:bld
+ doors evict ownall
@ make plus
# -
# make_creature
= - : ~make:crt
+ cpos getpos cadv cowner cfac cfollow cname cid ccount cmodel cspawn bfollow bdist bturn
# make_object
= - : ~make:obj
+ oname oid ospawn
# make_building
= - : ~make:bld
# make_effect
= - : ~make:fx
# make_sound
= - : sndstop ~sounds
+ partname partpos partat partgo partdet partkill
# make_experience_orb
= - : ~make_orb
+ orbval orbmake
# make_layout
= make_file : lname lsave lload lauto ~layoutstate
= make_mouse_grid : gmode gspace gsnap gstep gang gundo
| hero
@ items bag
# -
= - : ~give
+ givemodel
# items_weapon_hand
= items_damage : wdmg wdmgreset
= items_augmentations : ~augs auglimit augslot
=> items_give_augments : ~kind:augment
=? items_npc_weapons : npcweapon
+ augname
## give_melee
= - : ~kind:melee
= items_sword_aeons : blast
## give_ranged
= - : ~kind:ranged
# items_give
## items_trophies
= - : ~kind:trophies
## give_potions
= - : ~kind:potions
## give_gifts
= - : ~kind:gifts
## give_produce
= - : ~kind:produce
## give_other
= - : ~kind:other
# items_clothing_sets
= hero_gear_hero : hidesheath ~worn keephair keepclothes meleelook rangedlook ?lefthand
+ hidehead hidetorso hidehands hidelegs hidefeet lockhead locktorso lockhands locklegs lockfeet
## give_head
= - : ~kind:head
## give_hands
= - : ~kind:hands
## give_torso
= - : ~kind:torso
## give_suits
= - : ~suits
## give_legs
= - : ~kind:legs
## give_feet
= - : ~kind:feet
# items_hair
= hero_hair_worn : hair
## give_haircuts
= - : ~kind:haircuts
## give_beards
= - : ~kind:beards
## give_tattoos
= items_tattoo_apply : tattoo ~tattoos tatoff
= - : ~kind:tattoos
## give_styles
= - : ~kind:styles
@ skills wand
# -
# skills_magic
= - : abresetall
= lvl_other : ~spells:other
=> skills_learn_magic : ~learn
=? - : ~effects
+ fxsrc fxdst fxclear
## lvl_attack
= - : ~spells:attack
+ ability abreset
## lvl_surround
= - : ~spells:surround
+ summonwho keepsummon
## lvl_physical
= - : ~spells:physical
+ norush ghostwho
+ shieldmute shieldsound shieldvol
+ thorns thornspct
# hero_expressions
= - : learnexp
= expr_setup : exsel exreact exgest exreset exresetall
## expr_talk
= - : ~expr:talk
## expr_fame
= - : ~expr:fame
## expr_character
= - : ~expr:character
## expr_stealth
= - : ~expr:stealth
@ status hero
# -
# status_quests
= quests_active_now : ~quests_on
=> quests_all_quests : ~quests_all
+ qcore qopt qscr qloc
+ qname qon qoff
# status_journal
= give_books : ~kind:books
# status_progress
= hero_experience : ~orbs
= hero_abilities : ~lvlhead
+ xpg xps xpw xpk learnall maxall
## lvl_strength
= - : ~lvl:str
## lvl_skill
= - : ~lvl:skill
## lvl_will
= - : ~lvl:power
### lvl_attack
= - : ~lvl:attack
### lvl_surround
= - : ~lvl:surround
### lvl_physical
= - : ~lvl:physical
### lvl_other
= - : ~lvl:other
# status_personality
= hero_good_evil : ~moral
= hero_renown : renlvl renpts rengive ?rentotal ?reninlvl
= hero_title : title
= hero_age : age
= hero_drunk : drunk
= hero_fishing : fishlvl ~fishcast fishset fishwgt
+ moral
# hero_state
= hero_health_mana : ~vitals inf_hp inf_will god
= hero_gold : ~gold
= hero_eat : eat drink_anim beer_quick
= hero_movement : jump sprint slowmo
=> hero_movement_speed : movetype mvslow mvwalk mvjog mvrun mvroll adr
=> hero_limits_physics : canweapon canwill grav coll physon inoff inon
=> hero_exact_position : ~herocopy pos vel fwd up
=> hero_flags_multipliers : sndmul vismul chicken sexdone gaydone
+ hp maxhp mp maxmp gold
# hero_appearance
= hero_body : mstr mfat mskl mage malign mwill mbers teen
= hero_scars : scarsoff scarsvis scarsclear
=> hero_size_colour_outline : scale wsize alpha hcolor hion hlcolor hloff
=> hero_light : lon lcolor lin lout
=> hero_model_swap : bodymodel ?bodyshape ?bodyeyes ?bodyanims ?eyes
#? hero_debug
= hero_player_mode : pmode pmodeadd aggr
= hero_animation : anim aloop aphys amove alook alast await aprio anum aplay
= hero_hands : crate dropit finish destroydrop
= hero_another_character : chardef reinit resppos resp
@ travel map
# -
# travel_places
= - : ~places
# travel_portals
= - : ~portals
+ portall
# travel_marks_followers
= travel_minimap_mark : mark marktp markoff ~markstate
= travel_where_guild_seal : recall recallback ~recallstate
= travel_followers : gather ~followerstate
= travel_region : qreg nobounds reload
@ cam cam
# -
= cam_flight : freecam camspeed cammode tpcam
= cam_view : fovon fov ?walls
= cam_follow : cdist cheight cside ctilt creset
=? cam_first_person : ?fphead ?fpahead ?fpabove
= cam_building : ~buildlink
=> cam_exact_position : campos camxyz
+ buildwin
| lua
@? scripts lua
# -
= - : console scriptnew scriptstop scriptfolder ~foldernote
# lua_mine
= - : ~scripts
# lua_keys
= - : ~luakeys
# lua_events
= - : ~luaevents
# lua_help
= - : ~luahelp
| set
@ names scroll
# -
= - : ~names
@ set gear
# -
# set_menu
= set_look : ~look mscale setsave
= set_language : mlang langre
= set_behaviour : remember showcrash dev askagain
+ mcolor mside mopacity panelreset
+ mtheme themere themeedit
# set_game
= set_screen : ~screen
= set_running : ~fps islow ilog
+ iwin inative iw ih ifps
# world_saving
= world_save : save checkpoint ~savestate
= world_sleep : beds ~bedstate
= world_return : snapshot rollback ~snapstate
# set_mouse
= - : msens psens minvx minvy mabs
# set_keys
= - : ~keys
+ keyreset)";

const std::vector<LayoutSpec::Section> &MenuLayout() {
  static const std::vector<LayoutSpec::Section> layout = [] {
    std::vector<std::string> errors;
    std::vector<LayoutSpec::Section> parsed = LayoutSpec::ParseLayout(menuLayoutText, &errors);
    for (const std::string &error : errors)
      LogError("Menu layout, %s", error.c_str());
    return parsed;
  }();
  return layout;
}
