#pragma once

// Bodies of the game's creatures the hero can be shown with: the skinned meshes
// of graphics.big whose skeleton passes FableBody::HumanoidSkeleton against
// MESH_HERO, each named after one of the creatures that use it.
namespace NpcModels {

struct Model {
  unsigned int id;
  const char *definition;
  // the game puts the clothes of these on as separate meshes
  bool undressed;
};

constexpr Model models[] = {
    {3902, "CREATURE_NW_BALVERINE_01", false},
    {3903, "CREATURE_MONSTER_GUARD", false},
    {3904, "CREATURE_BALVERINE_01", false},
    {3917, "CREATURE_HOBBE_BASIC", false},
    {3924, "CREATURE_HOBBE_LIEUTENANT", false},
    {3927, "CREATURE_HOBBE_SPELLCASTER", false},
    {3934, "CREATURE_QUEEN_NYMPH_01", false},
    {3935, "CREATURE_WOOD_NYMPH_01", false},
    {3936, "CREATURE_LAKE_NYMPH_01", false},
    {3937, "CREATURE_SUCCUBUS_NYMPH_01", false},
    {3938, "CREATURE_ICE_NYMPH_01", false},
    {3943, "CREATURE_MINION_DREADWINGS", false},
    {3946, "CREATURE_MINION_WARDOG", false},
    {3954, "CREATURE_EARTH_TROLL", false},
    {4519, "CREATURE_BOSS_BANDIT_KING", false},
    {4520, "CREATURE_BANDIT_LEADER", false},
    {4527, "CREATURE_HERO_RIVAL_GOOD_01", false},
    {4528, "CREATURE_SISTER", false},
    {4531, "CREATURE_ASSASSIN", false},
    {4532, "CREATURE_BANDIT_GRUNT", false},
    {4533, "CREATURE_BANDIT_MAULED", false},
    {4703, "CREATURE_FEARLESS_MAN", false},
    {5086, "CREATURE_WITCH", false},
    {5087, "CREATURE_BS_VILLAGER_BULLY_MALE", false},
    {5088, "CREATURE_BOWERSTONE_BARD", false},
    {5089, "CREATURE_BOWERSTONE_BARBER", false},
    {5090, "CREATURE_SS_GAMES_MASTER", false},
    {5091, "CREATURE_BS_VILLAGER_INNKEEPER", false},
    {5092, "CREATURE_BOWERSTONE_SMITH", false},
    {5093, "CREATURE_ARENA_SHOPKEEPER", false},
    {5094, "CREATURE_LUNA", false},
    {5099, "CREATURE_LADY_GREYS_SISTER", false},
    {5100, "CREATURE_LADY_GREY", false},
    {5101, "CREATURE_BS_VILLAGER_GIRL", true},
    {5109, "CREATURE_BS_VILLAGER_BOY", true},
    {5120, "CREATURE_BS_VILLAGER_FEMALE", true},
    {5139, "CREATURE_BS_SHERIFF", false},
    {5140, "CREATURE_GUARD", true},
    {5149, "CREATURE_SS_TRADER", true},
    {5363, "CREATURE_BEGGAR_01", false},
    {5364, "CREATURE_TEEN_CAPTIVE", false},
    {5365, "CREATURE_GRANNY", false},
    {5366, "CREATURE_FISHERMAN", false},
    {5367, "CREATURE_HERO_FATHER", false},
    {5368, "ORCHARD_FARMER_FEMALE", false},
    {5369, "ORCHARD_FARMER_MALE", false},
    {5370, "CREATURE_TRADER_02", false},
    {5458, "CREATURE_CHEAP_PROSTITUTE", false},
    {5459, "CREATURE_HIGHCLASS_PROSTITUTE", false},
    {5460, "CREATURE_NORMAL_PROSTITUTE", false},
    {5461, "CREATURE_MADAME_MINCHE", false},
    {5462, "CREATURE_EXOTIC_PROSTITUTE", false},
    {5463, "CREATURE_DOMINATRIX", false},
    {5726, "CREATURE_GRAVEYARD_CARETAKER", false},
    {5753, "CREATURE_MADBOMBER", false},
    {5754, "CREATURE_MAPKEEPER", false},
    {5817, "CREATURE_ARENA_CHAMPION_01", false},
    {6127, "CREATURE_GUARDIAN", false},
    {6653, "CREATURE_KHG_CHIEFS_SON", false},
    {6654, "CREATURE_KG_CHIEF", false},
    {6655, "CREATURE_TRADER_STOCKED_TATTOOIST_01", false},
    {6656, "CREATURE_PUNCH_CLUB_CHAMPION_01", false},
    {6889, "CREATURE_NW_ICE_HORDE_01", false},
    {6890, "CREATURE_NW_ICE_HORDE_02", false},
    {6891, "CREATURE_YOUNG_SISTER", false},
    {7062, "CREATURE_NOSTRO_01", false},
    {7063, "CREATURE_OK_UNDEAD_GENERAL", false},
    {7067, "CREATURE_OK_UNDEAD_LIEUTENANT", false},
    {7074, "CREATURE_UNDEAD_NOSTRO_MINION", false},
    {7351, "CREATURE_PRISONER", false},
    {7352, "CREATURE_SCARLET_ROBE_GHOST", false},
    {7353, "CREATURE_SCARLET_ROBE", false},
    {7508, "CREATURE_SS_CHARITY_WORKER", false},
    {7509, "CREATURE_SS_TAILOR", false},
    {7511, "CREATURE_SS_VILLAGER_SMITH", false},
    {7512, "CREATURE_SS_VILLAGER_INNKEEPER", false},
    {7514, "CREATURE_SS_VILLAGER_FEMALE", false},
    {7651, "CREATURE_GUILD_APPRENTICE_FEMALE", false},
    {7653, "CREATURE_PROPHET_01", false},
    {7654, "CREATURE_RIVAL_HERO_MAZE", false},
    {7655, "CREATURE_BRIAR", false},
    {7657, "CREATURE_RIVAL_HERO_SCYTHE", false},
    {7659, "CREATURE_RIVAL_HERO_WHISPER", false},
    {7660, "CREATURE_RIVAL_HERO_WHISPER_TEEN_APPRENTICE", false},
    {7661, "CREATURE_RIVAL_HERO_WHISPER_APPRENTICE", false},
    {7666, "CREATURE_RIVAL_HERO_THUNDER", false},
    {7670, "CREATURE_RIVAL_HERO_JACK_OF_BLADES", false},
};

inline const Model *Find(unsigned int id) {
  for (const Model &model : models) {
    if (model.id == id)
      return &model;
  }
  return nullptr;
}

} // namespace NpcModels
