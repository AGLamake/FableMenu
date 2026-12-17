#include "Sounds.h"

#include "WorldActions.h"
#include "menu/MenuCommon.h"
#include "../fable/GameAccess.h"
#include "../fable/Pointer.h"
#include "../gui/log.h"
#include <algorithm>
#include <memory>
#include <vector>

namespace Sounds {

namespace {

// CTCSoundPlayer: plays an event of a bank on its thing and returns the number
constexpr uintptr_t playEvent = 0x66B120;
// CTCSoundPlayer: stops the sound of a number
constexpr uintptr_t stopSound = 0x66ADD0;
// CTCSoundPlayer: the volume of the sound of a number
constexpr uintptr_t setVolume = 0x66AFF0;
// returns the sound bank of the game
constexpr uintptr_t getBank = 0x4C7A80;
// the sound system, null with the sound off
constexpr uintptr_t soundSystem = 0x13B8394;
constexpr uintptr_t mainGame = 0x13B8A1C;
// the number of no sound
constexpr uintptr_t noSound = 0x129D25C;
constexpr int soundPlayer = 0x10;
// CASoundBank: is there an event of this name
constexpr int hasSymbol = 0x24 / 4;
// stopping takes them all, the oldest are of no use by then
constexpr size_t remembered = 64;

using PlayFn = unsigned(__thiscall *)(void *, void *, CCharString *, bool, bool, int, int);
using StopFn = void(__thiscall *)(void *, unsigned);
using VolumeFn = void(__thiscall *)(void *, unsigned, float);
using HasFn = bool(__thiscall *)(void *, CCharString *);
using BankFn = void *(__cdecl *)();

struct Sound {
  unsigned id, number;
  std::string tag;
  bool looped;
  std::shared_ptr<CIntelligentPointer> on;
};

std::vector<Sound> sounds;
unsigned lastId = 0;
// a new hero after a load, the old sounds are gone
CThing *owner = nullptr;

void *Bank() {
  if (!*reinterpret_cast<void **>(soundSystem) || !*reinterpret_cast<void **>(mainGame) || !Game::Hero())
    return nullptr;
  return reinterpret_cast<BankFn>(getBank)();
}

void *Player(CThing *thing = Game::Hero()) {
  return thing ? thing->GetTC(static_cast<ETCInterfaceType>(soundPlayer)) : nullptr;
}

void Forget() {
  if (Game::Hero() != owner) {
    owner = Game::Hero();
    sounds.clear();
  }
}

// stops those the test picks
template <typename Test> void StopNow(Test test) {
  Forget();
  for (auto it = sounds.begin(); it != sounds.end();) {
    if (test(*it)) {
      // the sounds of a thing that is gone went with it
      CThing *thing = **it->on;
      if (void *player = thing ? Player(thing) : nullptr)
        reinterpret_cast<StopFn>(stopSound)(player, it->number);
      it = sounds.erase(it);
    } else {
      ++it;
    }
  }
}

template <typename Test> void StopWhere(Test test) {
  WorldActions::Queue([test](CWorld *) { StopNow(test); });
}

} // namespace

bool Install() {
  static bool checked = false, installed = false;
  if (checked)
    return installed;
  checked = true;
  installed = Memory::MemEquals(playEvent, {0xA1, 0x94, 0x83, 0x3B, 0x01, 0x83, 0xEC, 0x20}) &&
              Memory::MemEquals(stopSound, {0xA1, 0x94, 0x83, 0x3B, 0x01, 0x85, 0xC0, 0x74}) &&
              Memory::MemEquals(getBank, {0xA1, 0x1C, 0x8A, 0x3B, 0x01, 0x8B, 0x48, 0x1C});
  if (!installed)
    LogWarning("Sound code does not match this Fable.exe, sounds can't be played");
  return installed;
}

bool Available(const std::string &tag) {
  void *bank = Install() ? Bank() : nullptr;
  if (!bank)
    return false;
  CCharString name((char *)tag.c_str());
  return (*reinterpret_cast<HasFn **>(bank))[hasSymbol](bank, &name);
}

unsigned PlayOn(CThing *thing, const std::string &tag, bool looped) {
  const unsigned none = *reinterpret_cast<unsigned *>(noSound);
  if (!Available(tag))
    return none;
  void *bank = Bank();
  void *player = Player(thing);
  if (!bank || !player)
    return none;
  CCharString name((char *)tag.c_str());
  return reinterpret_cast<PlayFn>(playEvent)(player, bank, &name, false, looped, 0, -1);
}

unsigned Start(CThing *thing, const std::string &tag, bool looped, float volume) {
  if (!Install())
    return 0;
  Forget();
  const unsigned number = PlayOn(thing, tag, looped);
  if (number == *reinterpret_cast<unsigned *>(noSound))
    return 0;
  if (volume < 1.0f)
    reinterpret_cast<VolumeFn>(setVolume)(Player(thing), number, volume);
  if (sounds.size() >= remembered) {
    // the looped ones stay, they are still heard
    const auto done = std::find_if(sounds.begin(), sounds.end(), [](const Sound &s) { return !s.looped; });
    sounds.erase(done != sounds.end() ? done : sounds.begin());
  }
  sounds.push_back({++lastId, number, tag, looped, std::make_shared<CIntelligentPointer>(thing)});
  return lastId;
}

void StopStarted(unsigned id) {
  StopNow([id](const Sound &sound) { return sound.id == id; });
}

void Play(const std::string &tag, bool looped) {
  if (!Install())
    return;
  WorldActions::Queue([tag, looped](CWorld *) { Start(Game::Hero(), tag, looped, 1.0f); });
}

bool Playing(const std::string &tag) {
  return Game::Hero() == owner && std::any_of(sounds.begin(), sounds.end(), [&](const Sound &s) {
           return s.looped && s.tag == tag && **s.on == owner;
         });
}

void Stop(const std::string &tag) {
  StopWhere([tag](const Sound &sound) { return sound.tag == tag && **sound.on == Game::Hero(); });
}

void StopAll() {
  StopWhere([](const Sound &) { return true; });
}

} // namespace Sounds
