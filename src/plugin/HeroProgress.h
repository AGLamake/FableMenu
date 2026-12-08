#pragma once

class CThing;
class CGameScriptInterface;

namespace HeroProgress {

bool Available();
bool AgeRange(float &min, float &max);
int MoralityMax();
bool Busy();

bool RequestAge(float age);
bool RequestTeenager(bool teenager);
bool RequestMorality(int morality);
bool RequestRenown(int points);
bool RequestRenownLevel(int level);

void Update(CThing *hero, CGameScriptInterface *script, bool loading);

} // namespace HeroProgress
