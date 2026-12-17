#pragma once

class CThing;

// What a character thinks of the hero and whether they fight. Changes are
// meant to run on the world update
namespace HeroOpinion {

// false for one without an opinion, the hero included
bool Has(CThing *creature);
// -1..1, one of EOpinion
float Value(CThing *creature, int opinion);
void SetValue(CThing *creature, int opinion, float value);
// the attitude the menu has fixed, 0 while the game decides
int Fixed(CThing *creature);
void Fix(CThing *creature, int attitude);
// as if the two had never met
void Forget(CThing *creature);

bool CanFight(CThing *creature);
bool IsEnemy(CThing *creature);
void SetEnemy(CThing *creature, bool enemy);

} // namespace HeroOpinion
