#include "FishForecast.h"
#include "../core.h"
#include "../fable/GameAccess.h"
#include "../fable/GameDefinitionManager.h"
#include "../fable/Thing.h"
#include "../fable/World.h"
#include "../utils/MemoryMgr.h"
#include <atomic>
#include <cstring>
#include <mutex>

namespace {

std::mutex mutex;
FishForecast::State shown;
std::atomic<bool> wanted{false};

template <class T> T Read(const unsigned char *at) {
  T value;
  memcpy(&value, at, sizeof(value));
  return value;
}

unsigned char *Ptr(const unsigned char *at) { return Read<unsigned char *>(at); }

// definitions are counted references
void Release(unsigned char *def) {
  if (!def || --*reinterpret_cast<long *>(def + 4) != 0)
    return;
  typedef void(__thiscall * FreeType)(void *);
  (*reinterpret_cast<FreeType **>(def))[1](def);
}

bool FishKind(unsigned char *defs, int index, FishWeightMath::Kind &kind) {
  unsigned char *thing = nullptr, *fish = nullptr;
  // CDefinitionManager::GetPDefFromGlobalIndex, then the fish part of the thing
  CallMethod<0x9AD9E0, unsigned char *, unsigned char **, int>(defs, &thing, index);
  if (thing)
    CallMethodAndReturn<bool, 0x7B2600, unsigned char *, unsigned char **>(thing, &fish);
  const bool found = fish != nullptr;
  if (found)
    kind = {index, Read<int>(fish + 0x50), Read<float>(fish + 0x30), Read<float>(fish + 0x34)};
  Release(fish);
  Release(thing);
  return found;
}

std::string DefName(int index) {
  CDefString name;
  CGameDefinitionManager::GetDefinitionManager()->GetDefNameFromGlobalIndex(&name, index);
  CCharString buffer;
  CDefString::GetString(&buffer, name.tablePos);
  return buffer.unk ? buffer.GetStringData() : std::to_string(index);
}

// the same numbers in the same order as CTCFishing::CreateFish takes them
void Multipliers(unsigned char *game, const unsigned char *fishing, const CVector *pos,
                 FishForecast::State &state) {
  unsigned char *map = Ptr(game + 0x28), *world = Ptr(game + 0x24);
  if (!map || !world)
    return;
  const int index = Read<int>(map + 0x9c);
  unsigned char *regions = Ptr(map + 0x2c), *end = Ptr(map + 0x30);
  if (!regions || index < 0 || index >= (end - regions) / 0x58)
    return;
  const unsigned char *region = Ptr(regions + index * 0x58 + 0x24);
  unsigned char *sky = Ptr(world + 0x18);
  if (!region || !sky)
    return;

  state.region = true;
  state.regionMult = Read<float>(region + 0xc0);
  // CWorld::GetEnvironmentFishWeightMult
  state.placeMult = CallMethodAndReturn<float, 0x49F2D0, unsigned char *, const CVector *>(world, pos);
  state.rain = Read<float>(sky + 0x1c4);
  state.snow = Read<float>(sky + 0x1c0);
  state.mist = Read<float>(sky + 0x1c8);
  state.rainMult = FishWeightMath::WeatherMult(Read<float>(fishing + 0x58), state.rain);
  state.snowMult = FishWeightMath::WeatherMult(Read<float>(fishing + 0x5c), state.snow);
  state.mistMult = FishWeightMath::WeatherMult(Read<float>(fishing + 0x60), state.mist);
  state.total = static_cast<float>(static_cast<double>(state.mistMult) * state.snowMult * state.rainMult *
                                   state.placeMult * state.regionMult);
}

FishForecast::State Count() {
  FishForecast::State state;
  CThing *hero = Game::Hero();
  unsigned char *game = *reinterpret_cast<unsigned char **>(0x13B8A1C);
  if (!hero || !game)
    return state;
  auto *rod = reinterpret_cast<unsigned char *>(hero->GetTC(static_cast<ETCInterfaceType>(0xb1)));
  auto *experience = reinterpret_cast<CTCHeroExperience *>(hero->GetTC(TCI_HERO_EXPERIENCE));
  CVector *pos = hero->GetPosition();
  unsigned char *defs = Ptr(game + 0x20);
  if (!rod || !experience || !pos || !defs)
    return state;
  const unsigned char *fishing = Ptr(rod + 0x60);
  if (!fishing)
    return state;
  const int *begin = Read<const int *>(fishing + 0x28), *end = Read<const int *>(fishing + 0x2c);
  if (!begin || end < begin || end - begin > 256)
    return state;

  state.ready = true;
  state.fishing = experience->m_nFishingLevel;
  Multipliers(game, fishing, pos, state);

  std::vector<FishWeightMath::Kind> kinds;
  for (const int *index = begin; index != end; ++index) {
    FishWeightMath::Kind kind;
    if (FishKind(defs, *index, kind))
      kinds.push_back(kind);
  }
  for (int i : FishWeightMath::Candidates(kinds, state.fishing))
    state.fish.push_back({DefName(kinds[i].def), kinds[i].level,
                          FishWeightMath::Weights(kinds[i], state.fishing, state.total)});
  return state;
}

} // namespace

bool FishForecast::Supported() {
  static const bool matches =
      Memory::MemEquals(0x7B1A30, {0x83, 0xEC, 0x28, 0x53, 0x55, 0x56, 0x8B, 0xF1}) &&
      Memory::MemEquals(0x7B1D84, {0x8B, 0x8F, 0xC0, 0x00, 0x00, 0x00}) &&
      Memory::MemEquals(0x7B1DBD, {0xD9, 0x43, 0x58}) &&
      Memory::MemEquals(0x49F2D0, {0x83, 0xEC, 0x14, 0x53, 0x55, 0x8B, 0xE9}) &&
      Memory::MemEquals(0x4FC180, {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x51, 0x2C, 0x6B, 0xC0, 0x58}) &&
      Memory::MemEquals(0x6B2BD0, {0xD9, 0x81, 0xC4, 0x01, 0x00, 0x00}) &&
      Memory::MemEquals(0x7B2600, {0x51, 0x56, 0x57, 0x6A, 0xFF, 0x8B, 0xF1}) &&
      Memory::MemEquals(0x9AD9E0, {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10});
  return matches;
}

FishForecast::State FishForecast::Get() {
  wanted = true;
  std::lock_guard<std::mutex> lock(mutex);
  return shown;
}

void FishForecast::Update(CWorld *world) {
  State state;
  // counted only while somebody looks
  if (world && !world->isLoadRegion() && !world->isLoadSave()) {
    if (!wanted.exchange(false) || !Supported())
      return;
    state = Count();
  }
  std::lock_guard<std::mutex> lock(mutex);
  shown = std::move(state);
}
