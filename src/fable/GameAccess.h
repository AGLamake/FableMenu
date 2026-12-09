#pragma once
#include "MainGameComponent.h"

// The game's top objects are missing outside a loaded game (main menu, loading),
// and the hero while the character is being rebuilt. Every function may return null.
namespace Game {
inline CWorld *World() {
  CMainGameComponent *game = CMainGameComponent::Get();
  return game ? game->GetWorld() : nullptr;
}

inline CPlayerManager *Players() {
  CMainGameComponent *game = CMainGameComponent::Get();
  return game ? game->GetPlayerManager() : nullptr;
}

inline CPlayer *MainPlayer() {
  CPlayerManager *players = Players();
  return players ? players->GetMainPlayer() : nullptr;
}

inline CThing *Hero() {
  CPlayer *player = MainPlayer();
  return player ? player->GetCharacterThing() : nullptr;
}
} // namespace Game
