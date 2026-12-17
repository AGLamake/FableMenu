#include "HeroProgress.h"

#include "../fable/ScriptInterface.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <cstdint>
#include <mutex>

namespace HeroProgress {
namespace {

enum class Action { None, Age, Teenager, Morality, Renown, RenownLevel };

struct Request {
  Action action = Action::None;
  float value = 0.0f;
  int amount = 0;
};

std::mutex stateMutex;
Request pending;

bool CodeMatches() {
  // script calls SetHeroAge, SetHeroAsTeenager, GiveHeroMorality and
  // GiveHeroRenownPoints, CTCHeroStats::ForceRenownLevelTo and GetMoralityMax,
  // and the hero constants read in CTCHeroStats::SetAge
  static const bool matches =
      Memory::MemEquals(0x8994E0, {0x51, 0x8b, 0x49, 0x14, 0xe8}) &&
      Memory::MemEquals(0x8995D0, {0x51, 0x8b, 0x49, 0x14, 0x57, 0xe8}) &&
      Memory::MemEquals(0x899EF0, {0x51, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x14, 0xe8}) &&
      Memory::MemEquals(0x8990C0, {0x51, 0x8b, 0x49, 0x14, 0xe8}) &&
      Memory::MemEquals(0x57CB00, {0x8b, 0x44, 0x24, 0x04, 0x89, 0x41, 0x70}) &&
      Memory::MemEquals(0x57A683, {0x8b, 0x80, 0xdc, 0x00, 0x00, 0x00, 0x8b, 0x80, 0xd0, 0x00, 0x00, 0x00}) &&
      Memory::MemEquals(0x57B06E, {0x8b, 0x80, 0xdc, 0x00, 0x00, 0x00, 0x8b, 0x40, 0x68}) &&
      Memory::MemEquals(0x4C7990, {0xa1, 0x1c, 0x8a, 0x3b, 0x01, 0x8b, 0x40, 0x20});
  static bool logged = false;
  if (!matches && !logged) {
    LogWarning("Hero stat functions do not match this Fable.exe, raw values are shown");
    logged = true;
  }
  return matches;
}

// Hero limits from the game definitions, the same place CTCHeroStats reads them
const unsigned char *HeroConstants() {
  auto *game = *reinterpret_cast<unsigned char **>(0x13B8A1C);
  if (!game)
    return nullptr;
  auto *defs = *reinterpret_cast<unsigned char **>(game + 0x20);
  return defs ? *reinterpret_cast<unsigned char **>(defs + 0xdc) : nullptr;
}

bool IsLive(CThing *thing) {
  return thing && !(reinterpret_cast<unsigned char *>(thing)[0x91] & 1);
}

bool Queue(const Request &request) {
  if (!CodeMatches())
    return false;
  std::lock_guard<std::mutex> lock(stateMutex);
  if (pending.action != Action::None)
    return false;
  pending = request;
  return true;
}

bool Apply(CThing *hero, CGameScriptInterface *script, const Request &request) {
  if (!script || !IsLive(hero) || !CodeMatches())
    return false;
  auto *stats = (CTCHeroStats *)hero->GetTC(TCI_HERO_STATS);
  if (!stats)
    return false;

  switch (request.action) {
  case Action::Age:
    script->SetHeroAge(request.value);
    LogInfo("Hero age set to %.1f (now %.1f)", request.value, stats->m_fAge);
    break;
  case Action::Teenager:
    script->SetHeroAsTeenager(request.amount != 0);
    LogInfo("Hero teenager: %d", request.amount);
    break;
  case Action::Morality: {
    // GiveHeroMorality takes a share of the maximum, like quest rewards do
    const int max = stats->GetMoralityMax();
    const int change = request.amount - stats->m_nMorality;
    if (max > 0 && change)
      script->GiveHeroMorality(static_cast<float>(change) / static_cast<float>(max));
    LogInfo("Hero morality %d -> %d", request.amount - change, stats->m_nMorality);
    break;
  }
  case Action::Renown:
    script->GiveHeroRenownPoints(request.amount);
    LogInfo("Hero renown %+d, level %d", request.amount, stats->m_nRenownLevel);
    break;
  case Action::RenownLevel:
    stats->ForceRenownLevelTo(request.amount);
    LogInfo("Hero renown level set to %d", stats->m_nRenownLevel);
    break;
  default:
    break;
  }
  return true;
}

} // namespace

bool Available() {
  return CodeMatches() && HeroConstants();
}

bool AgeRange(float &min, float &max) {
  const auto *constants = Available() ? HeroConstants() : nullptr;
  if (!constants)
    return false;
  min = *reinterpret_cast<const float *>(constants + 0x68);
  max = *reinterpret_cast<const float *>(constants + 0x6c);
  return min < max;
}

int MoralityMax() {
  const auto *constants = Available() ? HeroConstants() : nullptr;
  return constants ? *reinterpret_cast<const int *>(constants + 0xd0) : 0;
}

bool Busy() {
  std::lock_guard<std::mutex> lock(stateMutex);
  return pending.action != Action::None;
}

bool RequestAge(float age) {
  return Queue({Action::Age, age});
}

bool RequestTeenager(bool teenager) {
  return Queue({Action::Teenager, 0.0f, teenager ? 1 : 0});
}

bool RequestMorality(int morality) {
  return Queue({Action::Morality, 0.0f, morality});
}

bool RequestRenown(int points) {
  return points && Queue({Action::Renown, 0.0f, points});
}

bool RequestRenownLevel(int level) {
  return Queue({Action::RenownLevel, 0.0f, level});
}

void Update(CThing *hero, CGameScriptInterface *script, bool loading) {
  Request request;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    request = pending;
    pending = {};
  }
  if (request.action == Action::None || loading)
    return;
  Apply(hero, script, request);
}

bool ApplyAge(CThing *hero, CGameScriptInterface *script, float age) {
  return Apply(hero, script, {Action::Age, age});
}

bool ApplyMorality(CThing *hero, CGameScriptInterface *script, int morality) {
  return Apply(hero, script, {Action::Morality, 0.0f, morality});
}

bool ApplyTeenager(CThing *hero, CGameScriptInterface *script, bool teenager) {
  return Apply(hero, script, {Action::Teenager, 0.0f, teenager ? 1 : 0});
}

bool ApplyRenown(CThing *hero, CGameScriptInterface *script, int points) {
  return Apply(hero, script, {Action::Renown, 0.0f, points});
}

} // namespace HeroProgress
