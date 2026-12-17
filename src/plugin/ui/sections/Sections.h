#pragma once

// Each section of the new menu registers its functions once, before it is drawn
void RegisterHomeSection();
void RegisterHeroSection();
// parts of the hero section, called by it
void RegisterHeroAbilities();
void RegisterHeroLooks();
void RegisterSettingsSection();
void RegisterItemsSection();
void RegisterScriptsSection();
void RegisterWorldSection();
void RegisterTravelSection();
void RegisterCameraSection();
void RegisterQuestSection();
void RegisterMakeSection();
void RegisterSoundSection();
void RegisterNearSection();
void RegisterNamesSection();
void RegisterVillageSection();

// Settings save themselves. Changed marks them, Save writes the marked ones
void SettingsChanged();
void SaveChangedSettings();

// The keys page waits for a key: the menu and the hotkeys stay quiet then
bool CapturingKey();
void CancelKeyCapture();
// the sound listened to in the shield's list, when the menu is closed
void StopSoundPreview();
void ExpireKeyCapture(int frame);
