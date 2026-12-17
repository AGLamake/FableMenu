#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "../../CodePatches.h"
#include "../../HeroSnapshot.h"
#include "../../ItemLimits.h"
#include "../../OverlayRule.h"
#include "../../menu/WorldParts.h"
#include "../../../fable/EngineWeather.h"

// Time, weather, the rules of the world and saving

namespace {

const unsigned flags = FnInGame | FnPinnable;

// places in the game's clock: the time of day from 0 to 1 and how fast it goes
const int dayTime = 8, timeStep = 16;

float *Clock(int place) {
  CWorld *world = Game::World();
  const int time = world ? *(int *)((int)world + 28) : 0;
  return time ? (float *)(time + place) : nullptr;
}

std::function<bool()> Patch(CodePatches::Id id) {
  return [id] { return CodePatches::Available(id); };
}

// a flag of the game, kept between games when it has a slot
MenuFunction Switched(const char *id, unsigned flags, bool *value, int remembered) {
  return FnToggle(id, flags, [value] { return *value; },
                  [value, remembered](bool on) {
                    *value = on;
                    if (remembered >= 0)
                      RememberToggle(remembered, on);
                  });
}

MenuFunction TimeButton(const char *id, int minutes) {
  return FnButton(id, flags, [minutes] {
    if (float *now = Clock(dayTime))
      *now = GameTimeFromMinutes(minutes);
  });
}

MenuFunction Weather(const char *id, int kind) {
  return When([] { return WeatherControlAvailable(); },
              FnChoice(id, flags,
                       [] {
                         return std::vector<std::string>{
                             GetLang().ReadString("World", "weather_auto", "Automatic"),
                             GetLang().ReadString("World", "weather_off", "Off"),
                             GetLang().ReadString("World", "weather_on", "On")};
                       },
                       [kind] { return WeatherChosen(kind); }, [kind](int mode) { ChooseWeather(kind, mode); }));
}

// one of the values over the game
MenuFunction Flag(const char *id, OverlayRule::Item item) {
  return FnToggle(id, FnPinnable | FnHotkey,
                  [item] { return (SettingsMgr->iOverlayItems & (1 << item)) != 0; },
                  [item](bool on) {
                    SettingsMgr->iOverlayItems =
                        on ? SettingsMgr->iOverlayItems | (1 << item) : SettingsMgr->iOverlayItems & ~(1 << item);
                    SettingsMgr->SaveOverlay();
                  });
}

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

// the time now, the usual hours and the slider under it
void DayClock(const std::string &) {
  float *now = Clock(dayTime);
  if (!now)
    return;
  char text[6];
  FormatGameTime(*now, text);

  std::vector<const MenuFunction *> hours;
  float buttons = 0.0f;
  for (const char *id : {"tmor", "tnoon", "teve", "tmid"})
    if (const MenuFunction *fn = FindFunction(id)) {
      hours.push_back(fn);
      buttons += ButtonWidth(NewMenuText("Functions", id).c_str(), ButtonLook::Small) + ImGui::GetStyle().ItemSpacing.x;
    }
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float top = ImGui::GetCursorPosY();
  ImGui::PushFont(ClockFont());
  ImGui::TextUnformatted(text);
  const float tall = ImGui::GetItemRectSize().y;
  ImGui::PopFont();
  // the buttons stand on the line of the digits, at the right
  ImGui::SameLine();
  ImGui::SetCursorPos({(std::max)(ImGui::GetCursorPosX(), left + width - buttons + ImGui::GetStyle().ItemSpacing.x),
                       top + tall - ImGui::GetTextLineHeight() - 12.0f});
  DrawButtons(hours, RowLook::Small);
  if (const MenuFunction *fn = FindFunction("time"))
    DrawRow(*fn, RowLook::Day);
  DrawFunction("tman");
}

// why saving is off, or how the last save went
void SaveState(const std::string &) {
  const GameFlow::SaveBlock block = GameFlow::SaveBlocked();
  if (block != GameFlow::SaveBlock::None)
    Note(SaveBlockText(block));
  else if (GameFlow::LastSaveResult() == 1)
    Note(GetLang().ReadString("World", "save_done", "Saved."));
  else if (GameFlow::LastSaveResult() == 0)
    Note(GetLang().ReadString("World", "save_failed", "Not saved.") + " " +
         SaveBlockText(GameFlow::LastSaveBlock()));
}

void BedState(const std::string &) {
  if (GameFlow::OpenedBeds() < 0)
    return;
  Note(GetLang().ReadString("World", "beds_opened", "Opened now / beds:") + " " +
       std::to_string(GameFlow::OpenedBeds()) + " / " + std::to_string(GameFlow::TotalBeds()));
}

// what the return point holds and how the last use of it went
void SnapshotState(const std::string &) {
  const HeroSnapshot::Info point = HeroSnapshot::Point();
  if (point.taken) {
    char time[6];
    FormatGameTime(point.time, time);
    Note(NewMenuText("NewMenu", "snap_point") + " " + time + ", " + NewMenuText("NewMenu", "snap_health") + " " +
         std::to_string(point.health) + ", " + NewMenuText("NewMenu", "snap_gold") + " " +
         std::to_string(point.gold));
  }
  const char *key = nullptr;
  switch (HeroSnapshot::LastResult()) {
  case HeroSnapshot::Result::Moving: key = "snap_moving"; break;
  case HeroSnapshot::Result::Restored: key = "snap_restored"; break;
  case HeroSnapshot::Result::Unavailable: key = "snap_unavailable"; break;
  case HeroSnapshot::Result::Cutscene: key = "snap_cutscene"; break;
  case HeroSnapshot::Result::NotMoved: key = "snap_not_moved"; break;
  default: break;
  }
  if (key)
    Note(NewMenuText("NewMenu", key));
}

bool CanSave() { return !GameFlow::Busy() && GameFlow::SaveBlocked() == GameFlow::SaveBlock::None; }

} // namespace

void RegisterWorldSection() {
  const unsigned cheats = FnInGame | FnHotkey | FnPinnable;
  RegisterFunctions({
      FnBlock("~clock", FnInGame, DayClock),
      FnSlider("time", flags, 0.0f, 24.0f, 0.25f,
               [] {
                 const float *now = Clock(dayTime);
                 return now ? *now * 24.0f : 0.0f;
               },
               [](float hours) {
                 if (float *now = Clock(dayTime))
                   *now = hours / 24.0f;
               }),
      TimeButton("tmid", 0),
      TimeButton("tmor", 360),
      TimeButton("tnoon", 720),
      TimeButton("teve", 1080),
      FnText("tman", flags,
             [] {
               char text[6] = "";
               if (const float *now = Clock(dayTime))
                 FormatGameTime(*now, text);
               return std::string(text);
             },
             [](const std::string &text) {
               int minutes;
               float *now = Clock(dayTime);
               if (!ParseGameTime(text.c_str(), minutes)) {
                 Notifications->SetNotificationTime(2500);
                 Notifications->PushNotification(
                     "%s", GetLang()
                               .ReadString("World", "world_invalid_time", "Enter a time from 00:00 to 23:59.")
                               .c_str());
               } else if (now) {
                 *now = GameTimeFromMinutes(minutes);
               }
             }),
      When(Patch(CodePatches::FreezeTime),
           Option("freeze", flags | FnHotkey, &FableMenu::ms_bChangeTime)),
      FnNumber("tspeed", flags, 0.001f, 1.0f, 0.01f,
               [] {
                 const float *step = Clock(timeStep);
                 return step ? *step : 0.0f;
               },
               [](float value) {
                 if (float *step = Clock(timeStep))
                   *step = value;
               }),

      Weather("rain", 0),
      Weather("snow", 1),
      Weather("mist", 2),

      Switched("enemygod", cheats, &NGlobalConsole::EnemyGodMode, RT_ENEMY_GOD_MODE),
      When([] { return Game::MainPlayer() && Game::MainPlayer()->KillMode(); },
           FnToggle("killmode", cheats,
                    [] {
                      CPlayer *player = Game::MainPlayer();
                      bool *kill = player ? player->KillMode() : nullptr;
                      return kill && *kill;
                    },
                    [](bool on) {
                      CPlayer *player = Game::MainPlayer();
                      if (bool *kill = player ? player->KillMode() : nullptr)
                        *kill = on;
                    })),
      When(Patch(CodePatches::NoBodyguardsLimit),
           FnToggle("bodyguards", FnPinnable, [] { return GetMenu().m_bNoBodyGuardsLimit; },
                    [](bool on) {
                      GetMenu().m_bNoBodyGuardsLimit = on;
                      RememberToggle(RT_NO_BODYGUARDS_LIMIT, on);
                    })),

      When(Patch(CodePatches::LandFishing),
           FnToggle("landfish", flags, [] { return fishingAnywhere; },
                    [](bool on) {
                      fishingAnywhere = on;
                      SetLandFishing(on);
                      RememberToggle(RT_LAND_FISHING, on);
                    })),
      When(Patch(CodePatches::TakeStockItems), FnToggle("takeshop", flags, TakeShopGoods, SetTakeShopGoods)),
      // the hooks are put in by the first world update
      When([] { return ItemLimits::Install(); },
           FnToggle("itemlimit", flags, [] { return ItemLimits::Raised(); },
                    [](bool on) {
                      ItemLimits::Set(on);
                      RememberToggle(RT_NO_ITEM_LIMIT, ItemLimits::Raised());
                    })),
      When(Patch(CodePatches::NoCreatureDecay),
           FnToggle("decay", FnPinnable, [] { return creatureDecay; },
                    [](bool on) {
                      creatureDecay = on;
                      SetCreatureDecay(on);
                      RememberToggle(RT_CREATURE_DECAY, on);
                    })),
      Flag("ovpos", OverlayRule::Position),
      Flag("ovhp", OverlayRule::Health),
      Flag("ovwill", OverlayRule::Will),
      Flag("ovtime", OverlayRule::Time),
      Flag("ovregion", OverlayRule::Region),
      Flag("ovvillage", OverlayRule::Village),
      FnChoice("ovcorner", 0,
               [] {
                 std::vector<std::string> names;
                 for (const char *key : {"corner_tl", "corner_tr", "corner_bl", "corner_br"})
                   names.push_back(NewMenuText("NewMenu", key));
                 return names;
               },
               [] { return SettingsMgr->iOverlayCorner; },
               [](int corner) {
                 SettingsMgr->iOverlayCorner = corner;
                 SettingsMgr->SaveOverlay();
               }),
      FnToggle("skipcut", flags, [] { return GameFlow::SkipCutscenes(); },
               [](bool on) {
                 GameFlow::SetSkipCutscenes(on);
                 RememberToggle(RT_SKIP_CUTSCENES, on);
               }),

      When([] { return GetHud() != nullptr; },
           FnToggle("hud", FnPinnable, [] { return GetHud() && GetHud()->m_bDisplay; },
                    [](bool on) {
                      if (CHUD *hud = GetHud()) {
                        hud->m_bDisplay = on;
                        RememberToggle(RT_DISPLAY_HUD, on);
                      }
                    })),
      When([] { return Game::World() && Game::World()->GetMinimap(); },
           FnToggle("minimap", flags,
                    [] {
                      bool *minimap = Game::World() ? Game::World()->GetMinimap() : nullptr;
                      return minimap && *minimap;
                    },
                    [](bool on) {
                      if (bool *minimap = Game::World() ? Game::World()->GetMinimap() : nullptr) {
                        *minimap = on;
                        RememberToggle(RT_MINIMAP, on);
                      }
                    })),
      When(Patch(CodePatches::HideAutoSave),
           FnToggle("hideauto", FnPinnable, [] { return FGlobals::GDoNotCallStartAutoSaveProgress; },
                    [](bool on) {
                      FGlobals::GDoNotCallStartAutoSaveProgress = on;
                      SetHideAutoSave(on);
                      RememberToggle(RT_HIDE_AUTOSAVE, on);
                    })),
      Switched("parton", FnPinnable, &NGlobalConsole::EnableParticles, RT_PARTICLES),

      Switched("updai", FnPinnable, &NGlobalConsole::EnableUpdateAI, -1),
      Switched("updobj", FnPinnable, &NGlobalConsole::EnableUpdateObjects, -1),
      FnNumber("trade", FnPinnable, 0.0f, 100.0f, 0.1f, [] { return *CTCAIScratchPad::TradingPriceMult; },
               [](float value) { *CTCAIScratchPad::TradingPriceMult = value; }),
      FnNumber("fade", FnPinnable, 0.0f, 10000.0f, 10.0f,
               [] { return (float)NGlobalConsole::PrimitiveFadeDistance; },
               [](float value) {
                 NGlobalConsole::PrimitiveFadeDistance = (int)value;
                 NGlobalConsole::ForcePrimitiveFadeDistance = NGlobalConsole::PrimitiveFadeDistance > 0;
               }),
      // zero or less leaves the speed to the game
      FnNumber("spdmul", FnPinnable, -1.0f, 10.0f, 0.1f,
               [] { return NGlobalConsole::ConsoleOverrideMultiplier; },
               [](float value) { NGlobalConsole::ConsoleOverrideMultiplier = value; }),

      When(CanSave, FnButton("save", flags, [] { GameFlow::Request(GameFlow::Action::Save); })),
      When(CanSave, FnButton("checkpoint", flags, [] { GameFlow::Request(GameFlow::Action::CheckPoint); })),
      FnBlock("~savestate", FnInGame, SaveState),
      When([] { return !GameFlow::Busy(); },
           FnButton("beds", flags | FnConfirm, [] { GameFlow::Request(GameFlow::Action::OpenBeds); })),
      FnBlock("~bedstate", FnInGame, BedState),
      When([] { return !HeroSnapshot::Busy(); },
           FnButton("snapshot", flags | FnHotkey, [] { HeroSnapshot::RequestTake(); })),
      When([] { return !HeroSnapshot::Busy() && HeroSnapshot::Point().taken; },
           FnButton("rollback", flags | FnHotkey, [] { HeroSnapshot::RequestRestore(); })),
      FnBlock("~snapstate", FnInGame, SnapshotState),
  });
}
