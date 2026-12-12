#include "Sections.h"
#include "../FunctionRegistry.h"
#include "../../menu/MenuCommon.h"

void RegisterSettingsSection() {
  RegisterFunctions({
      FnNumber("mscale", 0, 1.0f, eSettingsManager::MAX_MENU_SCALE, 0.1f, [] { return SettingsMgr->fMenuScale; },
               [](float scale) {
                 SettingsMgr->fMenuScale = scale;
                 SettingsMgr->SaveMenuScale();
                 GUIImplementationDX9::RequestFontReload();
               }),
      FnToggle("remember", FnPinnable, [] { return SettingsMgr->bRememberToggles; },
               [](bool on) {
                 SettingsMgr->bRememberToggles = on;
                 SettingsMgr->SaveRememberToggles();
                 if (on)
                   RememberCurrentToggles();
               }),
      FnToggle("dev", FnPinnable, [] { return SettingsMgr->bDeveloperMode; },
               [](bool on) {
                 SettingsMgr->bDeveloperMode = on;
                 SettingsMgr->SaveDeveloperMode();
               }),
  });
}
