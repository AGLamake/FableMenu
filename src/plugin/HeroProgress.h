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

// The same changes at once, from the world update only. False if this Fable.exe
// differs or the hero is not there, nothing is changed then.
bool ApplyAge(CThing *hero, CGameScriptInterface *script, float age);
bool ApplyMorality(CThing *hero, CGameScriptInterface *script, int morality);
bool ApplyTeenager(CThing *hero, CGameScriptInterface *script, bool teenager);
bool ApplyRenown(CThing *hero, CGameScriptInterface *script, int points);

void Update(CThing *hero, CGameScriptInterface *script, bool loading);

} // namespace HeroProgress
