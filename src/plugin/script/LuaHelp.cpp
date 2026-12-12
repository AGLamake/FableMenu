#include "LuaHelp.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace LuaHelp {

namespace {

struct Entry {
  // the name in scripts, also the key of [ConsoleHelp]
  const char *name;
  // "" for a value
  const char *args;
  const char *text;
};

// hero is a thing too, what only the hero has is under its own name
const Entry entries[] = {
    {"help", "([name])", "modules and functions, or one of them"},
    {"print", "(...)", "writes to the console and the log"},
    {"notify", "(text)", "a message on the screen"},
    {"wait", "(seconds)", "pauses the task, the game goes on"},
    {"wait_frames", "([count])", "pauses the task for frames"},
    {"spawn", "(fn)", "runs a function as a new task"},
    {"tasks", "()", "lists the tasks"},
    {"stop", "(id or name)", "stops tasks"},
    {"stopall", "()", "stops all other tasks"},
    {"on", "(event, fn)", "calls a function on an event: load, region, hour, hero_death, quest, combat, hit, use, death, pickup, xp"},
    {"off", "(id)", "removes a handler of on()"},
    {"run", "(name, ...)", "runs a script of FableMenu\\scripts"},
    {"require", "(name)", "loads a script of FableMenu\\scripts as a module"},
    {"bind", "(key, fn or code or script)", "does it when the key is pressed"},
    {"unbind", "(key)", "removes a bind"},
    {"binds", "()", "lists the binds"},

    {"hero.give", "(def [, count])", "puts items into the inventory"},
    {"world.spawn", "(def, pos)", "creates an object or a creature"},

    {"thing.health", "", "health"},
    {"thing.max_health", "", "health limit"},
    {"thing.pos", "", "position {x, y, z}"},
    {"thing.speed", "", "action speed multiplier, above zero"},
    {"thing.def", "", "name of the object definition, read only"},
    {"thing.valid", "", "false when the object is gone, read only"},
    {"hero.will", "", "will"},
    {"hero.max_will", "", "will limit"},
    {"hero.gold", "", "gold"},
    {"hero.age", "", "age in years"},
    {"hero.morality", "", "good and evil"},
    {"hero.renown", "", "renown"},

    {"world.time", "", "time of day in hours, 0 to 24"},
    {"world.region", "", "name of the region, read only"},
    {"world.hero", "", "the hero"},
    {"world.find", "(def)", "all objects of a definition"},

    {"native.read", "(address, type)", "reads memory"},
    {"native.write", "(address, type, value)", "writes memory"},
    {"native.call", "(address, convention, result, ...)", "calls a function of the game"},
    {"native.hook", "(address, convention, signature, fn)", "calls fn instead of a function, returns an id"},
    {"native.unhook", "(id)", "takes a hook off"},
    {"call_original", "(...)", "in a hook: calls the function, without arguments with its own"},

    {"game.register_timer", "()", "a new timer, returns its id"},
    {"game.deregister_timer", "(id)", "removes a timer"},
    {"game.set_timer", "(id, seconds)", "sets a timer"},
    {"game.get_timer", "(id)", "seconds left on a timer"},
    {"game.set_creature_creation_delay", "(frames)", "delay between creature spawns"},
    {"game.reset_creature_creation_delay", "()", "the usual delay between creature spawns"},
    {"game.message", "(text [, seconds])", "text on the screen"},
    {"game.title", "(text [, seconds])", "a title across the screen"},
    {"game.show_info", "(tag)", "shows a game info message"},
    {"game.is_info_safe", "()", "can a game info message be shown now"},
    {"game.sheathe_weapons", "()", "the hero puts the weapons away"},
    {"game.remove_all_weapons", "()", "takes all weapons from the hero for good"},
    {"game.confiscate_items", "()", "takes all items until return_items"},
    {"game.confiscate_weapons", "()", "takes all weapons until return_items"},
    {"game.confiscate_item", "(def)", "takes items of a kind until return_items"},
    {"game.return_items", "()", "gives the taken items back"},
    {"game.is_on_quest", "()", "is the hero on a quest"},
    {"game.create_experience_orb", "(pos, experience)", "an experience orb"},
    {"game.set_killable", "(thing, on)", "can the creature be killed"},
    {"game.opinion", "(thing, kind 0..4)", "what a creature thinks of the hero"},
    {"game.attitude", "(thing)", "attitude of a creature to the hero"},
    {"game.attitude_name", "(thing)", "name of the attitude"},
    {"game.post_deed", "(doer, deed, recipient)", "tells a creature of a deed"},
    {"game.set_village_attitude", "(village, 0..2)", "neutral, hostile or friendly village"},
    {"game.repopulate_village", "(village)", "fills a village with people again"},
    {"game.set_guild_master_messages", "(on)", "advice of the guild master"},
    {"game.remove_quest_cards", "()", "removes quest cards from the guild"},
    {"game.remove_quest_info", "()", "removes quest information from the screen"},
    {"game.display_time", "(on)", "shows the time"},
    {"game.display_money_bag", "(on)", "shows the money bag"},
    {"game.display_minigame_info", "(on, type)", "information of a minigame"},
    {"game.is_in_cutscene", "()", "is a cutscene playing"},
    {"game.set_cutscene_skippable", "(on)", "can the cutscene be skipped"},
    {"game.fade_out", "(fade_in, fade_out)", "fades the screen to black"},
    {"game.fade_in", "()", "brings the screen back"},
    {"game.fast_forward_time", "(hour, seconds)", "moves the time to an hour"},
    {"game.danger_music", "(on)", "switches the combat music"},
    {"game.is_danger_music", "()", "is the combat music on"},
    {"game.set_save_marker", "(pos)", "moves the save point"},
    {"game.is_saving_enabled", "()", "can the game be saved now"},
    {"game.set_guild_seal", "(pos, angle)", "where the guild seal brings the hero"},
    {"game.guild_seal", "()", "position and angle of the guild seal"},
    {"game.teleport_followers", "()", "moves followers to the hero"},
    {"game.minimap_graphic", "(name)", "number of a minimap picture"},
    {"game.reset_to_front_end", "()", "leaves to the main menu"},
    {"game.camera_circle", "(center, dolly, seconds)", "the camera circles a point"},
    {"game.camera_move", "(from, to, seconds)", "moves the camera and looks at a point"},
    {"game.camera_move_looking_at", "(start, end, look, seconds, fov)", "moves the camera looking at a point"},
    {"game.camera_default", "()", "gives the usual camera back"},
    {"game.is_camera_scripted", "()", "is the camera held by a script"},
    {"game.is_on_screen", "(pos)", "is the position on the screen"},
    {"game.camera_earthquake", "(pos, intensity, seconds)", "an earthquake at a position"},
    {"game.camera_shake", "(intensity, seconds)", "shakes the camera"},
    {"game.give_renown", "(points)", "adds renown"},
    {"game.set_age", "(years)", "age of the hero"},
    {"game.set_teenager", "(on)", "the hero as a teenager"},
    {"game.give_morality", "(amount)", "moves the morality of the hero"},
};

const char *const modules[] = {"hero", "thing", "world", "game", "native"};

struct State {
  Translate translate;
  Messages messages;
};

bool StartsWith(const std::string &text, const std::string &prefix) {
  return text.compare(0, prefix.size(), prefix) == 0;
}

std::string Format(const std::string &format, const char *value) {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), value);
  return text;
}

void Line(lua_State *L, const State &state, const Entry &entry, const std::string &name) {
  LuaSandbox::Charge(L);
  LuaSandbox::Print(L, LuaSandbox::LineKind::Output,
                    name + entry.args + " - " + state.translate(entry.name, entry.text));
}

int Help(lua_State *L) {
  const State &state = **static_cast<State **>(lua_touserdata(L, lua_upvalueindex(1)));
  if (lua_isnoneornil(L, 1)) {
    std::string list;
    for (const char *module : modules)
      list += (list.empty() ? "" : ", ") + std::string(module);
    LuaSandbox::Print(L, LuaSandbox::LineKind::Info, Format(state.messages.modules, list.c_str()));
    for (const Entry &entry : entries) {
      if (!strchr(entry.name, '.'))
        Line(L, state, entry, entry.name);
    }
    return 0;
  }

  const std::string asked = luaL_checkstring(L, 1);
  bool found = false;
  for (const Entry &entry : entries) {
    std::string name = entry.name;
    // hero has what every thing has
    if (asked == "hero" && StartsWith(name, "thing."))
      name = "hero." + name.substr(6);
    if (StartsWith(name, asked + ".")) {
      Line(L, state, entry, name);
      found = true;
    }
  }
  if (!found) {
    const std::string other = StartsWith(asked, "hero.") ? "thing." + asked.substr(5) : asked;
    for (const Entry &entry : entries) {
      if (asked == entry.name || other == entry.name) {
        Line(L, state, entry, asked);
        found = true;
        break;
      }
    }
  }
  if (!found)
    LuaSandbox::Print(L, LuaSandbox::LineKind::Error, Format(state.messages.unknown, asked.c_str()));
  return 0;
}

int Collect(lua_State *L) {
  delete *static_cast<State **>(lua_touserdata(L, 1));
  return 0;
}

// a name a script can write
bool IsName(const char *text) {
  if (!*text || (*text >= '0' && *text <= '9'))
    return false;
  for (; *text; text++) {
    if (!isalnum(static_cast<unsigned char>(*text)) && *text != '_')
      return false;
  }
  return true;
}

// the string keys of the table on top, without metamethods
template <typename Each> void ForKeys(lua_State *L, Each each) {
  lua_pushnil(L);
  while (lua_next(L, -2)) {
    if (lua_type(L, -2) == LUA_TSTRING && IsName(lua_tostring(L, -2)))
      each(lua_tostring(L, -2));
    lua_pop(L, 1);
  }
}

// the properties of the objects of the mod, by the name of their type
void Properties(lua_State *L, const std::string &global, std::vector<std::string> &names) {
  if (!lua_getmetatable(L, -1))
    return;
  lua_pushliteral(L, "__metatable");
  const std::string type = lua_rawget(L, -2) == LUA_TSTRING ? lua_tostring(L, -1) : "";
  lua_pop(L, 2);
  for (const Entry &entry : entries) {
    const std::string name = entry.name;
    if (type == "fm.thing" && (StartsWith(name, "thing.") || (global == "hero" && StartsWith(name, "hero."))))
      names.push_back(global + name.substr(name.find('.')));
    else if (type == "fm.world" && StartsWith(name, "world."))
      names.push_back(global + name.substr(name.find('.')));
  }
}

bool IsWordChar(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.'; }

} // namespace

void Install(lua_State *L, Translate translate, const Messages &texts) {
  // freed with the state
  *static_cast<State **>(lua_newuserdatauv(L, sizeof(State *), 0)) = new State{std::move(translate), texts};
  lua_createtable(L, 0, 1);
  lua_pushcfunction(L, Collect);
  lua_setfield(L, -2, "__gc");
  lua_setmetatable(L, -2);
  lua_pushcclosure(L, Help, 1);
  lua_setglobal(L, "help");
}

std::vector<std::string> Names(lua_State *L) {
  std::vector<std::string> names;
  lua_pushglobaltable(L);
  lua_pushnil(L);
  while (lua_next(L, -2)) {
    if (lua_type(L, -2) == LUA_TSTRING && IsName(lua_tostring(L, -2))) {
      const std::string global = lua_tostring(L, -2);
      names.push_back(global);
      if (lua_istable(L, -1) && global != "_G")
        ForKeys(L, [&](const char *key) { names.push_back(global + "." + key); });
      else if (lua_type(L, -1) == LUA_TUSERDATA)
        Properties(L, global, names);
    }
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
  std::sort(names.begin(), names.end());
  return names;
}

Completion Complete(const std::vector<std::string> &names, const std::string &word) {
  Completion result{word, {}};
  if (word.empty())
    return result;
  const size_t dot = word.rfind('.');
  const size_t module = dot == std::string::npos ? 0 : dot + 1;
  std::vector<std::string> matches;
  for (const std::string &name : names) {
    if (StartsWith(name, word) && name.find('.', word.size()) == std::string::npos)
      matches.push_back(name);
  }
  if (matches.empty())
    return result;
  result.word = matches[0];
  for (const std::string &match : matches) {
    size_t same = 0;
    while (same < result.word.size() && same < match.size() && result.word[same] == match[same])
      same++;
    result.word.resize(same);
  }
  if (matches.size() > 1) {
    for (const std::string &match : matches)
      result.options.push_back(match.substr(module));
  }
  return result;
}

size_t WordStart(const char *text, size_t cursor) {
  while (cursor > 0 && IsWordChar(text[cursor - 1]))
    cursor--;
  return cursor;
}

} // namespace LuaHelp
