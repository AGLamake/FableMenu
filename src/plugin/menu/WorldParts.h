// The world tab's parts the new menu uses too
#pragma once
#include "../GameFlow.h"

// 0 automatic, 1 off, 2 on
int WeatherChosen(int kind);
void ChooseWeather(int kind, int mode);

// why the game can not be saved now, "" if it can
const char *SaveBlockText(GameFlow::SaveBlock block);

// the internal name of a spawn point, from the next world update
void TeleportToSite(const std::string &name);

bool TakeShopGoods();
// also on the items of the region, from the next update
void SetTakeShopGoods(bool take);
