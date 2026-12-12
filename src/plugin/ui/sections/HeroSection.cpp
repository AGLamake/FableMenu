#include "Sections.h"
#include "../FunctionRegistry.h"
#include "../../menu/MenuCommon.h"

void RegisterHeroSection() {
  const unsigned flags = FnInGame | FnHotkey | FnPinnable;
  RegisterFunctions({
      FnToggle("inf_hp", flags, [] { return GetMenu().m_bGodMode; },
               [](bool on) {
                 GetMenu().m_bGodMode = on;
                 RememberToggle(RT_INFINITE_HEALTH, on);
               }),
      FnToggle("inf_will", flags, [] { return GetMenu().m_bInfiniteWill; },
               [](bool on) {
                 GetMenu().m_bInfiniteWill = on;
                 RememberToggle(RT_INFINITE_WILL, on);
               }),
      FnToggle("god", flags, [] { return NGlobalConsole::HeroGodMode; },
               [](bool on) {
                 NGlobalConsole::HeroGodMode = on;
                 RememberToggle(RT_HERO_GOD_MODE, on);
               }),
      FnToggle("jump", flags, [] { return NGlobalConsole::EnableHeroJump; },
               [](bool on) {
                 NGlobalConsole::EnableHeroJump = on;
                 RememberToggle(RT_HERO_JUMP, on);
               }),
      FnToggle("sprint", flags, [] { return NGlobalConsole::EnableHeroSprint; },
               [](bool on) {
                 NGlobalConsole::EnableHeroSprint = on;
                 RememberToggle(RT_HERO_SPRINT, on);
               }),
  });
}
