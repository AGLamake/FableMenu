#include "Layout.h"
#include "../../gui/log.h"

// Made from the menu mockup, kept by hand since.
// The syntax is in LayoutSpec.h; titles and names are in lang.ini.
const char *const menuLayoutText = R"(
@ home home
# -
= - : ~home
| hero
@ hero hero
# hero_state
= hero_health_mana : ~vitals inf_hp inf_will god
= hero_gold : ~gold
= hero_movement : jump sprint slowmo
=> hero_movement_speed : movetype mvslow mvwalk mvjog mvrun mvroll adr
=> hero_limits_physics : canweapon canwill grav coll physon inoff inon
=> hero_exact_position : pos vel fwd up
=> hero_flags_multipliers : sndmul vismul chicken sexdone gaydone
+ hp maxhp mp maxmp gold
# hero_progress
= hero_experience : ~orbs
= hero_fishing : fishlvl fishset fishwgt
= hero_good_evil : ~moral
= hero_renown : renlvl renpts rengive ?rentotal ?reninlvl
= hero_title : title
= hero_age : age teen
+ xpg xps xpw xpk moral
# hero_abilities
= - : ~abil
+ learnall maxall keepsummon summonwho norush ghostwho ability abreset abresetall fxsrc fxdst fxclear
# hero_expressions
= - : ~expr
+ learnexp
# hero_appearance
= hero_body : mstr mfat mskl mage malign mwill mbers mkid
= hero_hair_tattoos : hair tattoo ~tattoos tatoff
= hero_gear_hero : hidesheath meleelook rangedlook ?lefthand
=> hero_size_colour_outline : scale wsize alpha hcolor hion hlcolor hloff
=> hero_light : lon lcolor lin lout
=> hero_model_swap : bodymodel ?eyes
#? hero_debug
= hero_player_mode : pmode pmodeadd aggr
= hero_animation : anim aloop aphys amove alook alast await aprio anum aplay
= hero_hands : crate dropit finish destroydrop
= hero_another_character : chardef reinit resppos resp
@ items bag
# items_give
= - : ~give
+ givecheck givemodel
# items_clothing_sets
= - : ~suits
# items_weapon_hand
= items_augmentations : ~augs auglimit augslot
= items_damage : wdmg wdmgreset
= items_sword_aeons : blast
=? items_npc_weapons : npcweapon
+ augname
| game
@ near eye
# near_creatures
= - : ~near:crt
+ cfilter killall tpall mpin mpinall
# near_objects
= - : ~near:obj
@ vil house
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
+ partname partpos partat partgo partdet partkill
# make_experience_orb
= - : ~make_orb
+ orbval orbmake
# make_layout
=? make_file : lname lsave lload lauto ~layoutstate
=? make_mouse_grid : gmode gspace gsnap gstep gang gundo
@ travel map
# travel_places
= - : ~places
+ hsp hsptp
# travel_portals
= - : ~portals
+ portall
# travel_marks_followers
= travel_minimap_mark : mark marktp markoff ~markstate
= travel_where_guild_seal : recall recallback ~recallstate
= travel_followers : gather ~followerstate
= travel_region : qreg nobounds reload
@ world sun
# world_time_weather
= world_time_day : ~clock freeze tspeed
= world_weather : rain snow mist
+ time tmid tmor tnoon teve tman
# world_rules
= world_enemies_combat : enemygod killmode bodyguards
= world_world : landfish takeshop itemlimit decay skipcut
= world_screen : hud minimap hideauto parton
=> world_careful : updai updobj trade fade spdmul
# world_saving
= world_save : save checkpoint ~savestate
= world_sleep : beds ~bedstate
@ quests scroll
# quests_active_now
= - : ~quests_on
+ qcore qopt qscr qloc
# quests_all_quests
= - : ~quests_all
+ qname qon qoff
@ cam cam
# -
= cam_flight : freecam camspeed cammode tpcam
= cam_view : fovon fov ?walls
=? cam_building : ~buildlink
=> cam_exact_position : campos camxyz
+ buildwin
|
@ set gear
# set_menu
= set_look : ~look mscale setsave
= set_language : mlang langre
= set_behaviour : remember dev ?console
+ mcolor mside mopacity
# set_keys
= - : ~keys
+ keyreset
# set_mouse
= - : msens minvx minvy mabs
# set_game
= set_screen : ~screen
= set_running : ~fps islow ilog
+ iwin inative iw ih ifps)";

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
