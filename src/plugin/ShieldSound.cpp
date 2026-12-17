#include "ShieldSound.h"

#include "Settings.h"
#include "ShieldSoundRule.h"
#include "Sounds.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"

namespace ShieldSound {

namespace {

// CTCPhysicalShieldSpell starts its loop when cast, after a cutscene and after a pause
constexpr uintptr_t castCall = 0x79E8CC;
constexpr uintptr_t cutsceneCall = 0x79E55C;
constexpr uintptr_t unpauseCall = 0x79EC53;
// plays a sound on the thing of the component and returns its number
constexpr uintptr_t playSound = 0x79DE00;
// CTCSoundPlayer::SetSpecificSampleVolume
constexpr uintptr_t setVolume = 0x66AFF0;
// the number of no sound
constexpr uintptr_t noSound = 0x129D25C;
constexpr int soundPlayer = 0x10;

using PlaySoundFn = unsigned(__thiscall *)(void *, CCharString *, bool);
using SetVolumeFn = void(__thiscall *)(CTCBase *, unsigned, float);

unsigned __fastcall PlayShieldSound(void *shield, int, CCharString *name, bool looped) {
  const auto play = reinterpret_cast<PlaySoundFn>(playSound);
  const unsigned none = *reinterpret_cast<unsigned *>(noSound);
  if (ShieldSoundRule::Silent(SettingsMgr->bShieldMute, SettingsMgr->iShieldVolume))
    return none;

  CThing *thing = *reinterpret_cast<CThing **>(static_cast<char *>(shield) + 4);
  unsigned sound = none;
  if (!SettingsMgr->sShieldSound.empty())
    sound = Sounds::PlayOn(thing, SettingsMgr->sShieldSound, looped);
  // the game's own when none is chosen or the chosen one can't be played
  if (sound == none)
    sound = play(shield, name, looped);

  const int volume = ShieldSoundRule::Volume(SettingsMgr->iShieldVolume);
  if (sound != none && volume != ShieldSoundRule::fullVolume) {
    if (CTCBase *player = thing->GetTC(static_cast<ETCInterfaceType>(soundPlayer)))
      reinterpret_cast<SetVolumeFn>(setVolume)(player, sound, volume / 100.0f);
  }
  return sound;
}

} // namespace

bool Install() {
  static bool checked = false, installed = false;
  if (checked)
    return installed;
  checked = true;
  installed = Memory::MemEquals(castCall, {0xE8, 0x2F, 0xF5, 0xFF, 0xFF}) &&
              Memory::MemEquals(cutsceneCall, {0xE8, 0x9F, 0xF8, 0xFF, 0xFF}) &&
              Memory::MemEquals(unpauseCall, {0xE8, 0xA8, 0xF1, 0xFF, 0xFF});
  if (!installed) {
    LogWarning("Shield code does not match this Fable.exe, its sound stays as it is");
    return false;
  }
  for (const uintptr_t call : {castCall, cutsceneCall, unpauseCall})
    Memory::VP::InjectHook(call, PlayShieldSound);
  return true;
}

} // namespace ShieldSound
