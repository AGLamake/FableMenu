#pragma once
#include <string>

// How long what a function does lasts, for the mark of its row
namespace PersistRule {

enum class Persist {
  None,
  Save,    // the save keeps it
  Session, // gone after a restart of the game
};

// goes into the save
const char *const saved[] = {
    // world
    "time", "tmid", "tmor", "tnoon", "teve", "tman",
    // creatures, villages, things made
    "killall", "tpall", "vguards", "vglvl", "vatt", "vcrimes", "vdef", "vdis", "ven", "vrepop", "vlimbo",
    "doors", "evict", "ownall", "cspawn", "ospawn", "lload",
    // items, abilities, quests
    "augslot", "npcweapon", "hair", "tattoo", "tatoff", "abresetall", "abreset", "ability", "learnexp",
    "learnall", "maxall", "xpg", "xps", "xpw", "xpk", "qon", "qoff", "scarsclear",
    // the hero
    "hp", "maxhp", "mp", "maxmp", "gold", "moral", "renlvl", "renpts", "rengive", "rentotal", "reninlvl",
    "title", "age", "teen", "fishlvl", "canweapon", "canwill", "pos", "chicken", "sexdone", "gaydone", "mstr",
    "mfat", "mskl", "mage", "malign", "mwill", "mbers", "reinit", "resp",
    // travel and saving
    "portall", "recall", "recallback", "gather", "save", "checkpoint", "beds", "rollback"};

// special blocks that write to the save with controls of their own
const char *const savedBlocks[] = {"~kind", "~give", "~suits", "~augs",       "~portals",   "~residents",
                                   "~learn", "~lvl",  "~spells", "~expr",     "~quests_all", "~guards"};

// kept between launches when the player asked for that, see RememberedToggles.h
const char *const remembered[] = {"inf_hp", "inf_will", "god",      "jump",     "sprint",   "enemygod",
                                  "bodyguards", "landfish", "itemlimit", "decay", "skipcut", "hud",
                                  "minimap", "hideauto", "parton", "keepsummon", "norush", "auglimit", "thorns",
                                  "scarsoff", "keephair", "keepclothes",                                 "qreg", "nobounds", "vgstop", "hidesheath"};

const char *const session[] = {"slowmo", "killmode", "takeshop", "freeze", "tspeed", "rain", "snow", "mist",
                               "updai", "updobj", "trade", "fade", "spdmul", "fishset", "fishwgt"};

template <size_t size> bool Among(const std::string &id, const char *const (&ids)[size]) {
  for (const char *each : ids)
    if (id == each)
      return true;
  return false;
}

// kept: the player keeps the toggles between launches
inline Persist PersistOf(const std::string &id, bool kept) {
  if (Among(id, saved))
    return Persist::Save;
  if (Among(id, session) || (!kept && Among(id, remembered)))
    return Persist::Session;
  return Persist::None;
}

} // namespace PersistRule
