#pragma once
#include "MenuCommon.h"
#include "../ContainerList.h"

// What the card of a container works with, for the scripts too
namespace ContainerActions {

// null for an object that holds nothing
ContainerList *List(CThing *object);
bool IsChest(CThing *object);
// internal and shown name of an item definition
std::string DefinitionName(int def);
std::string ItemName(int def);
// one the card offers
bool CanHold(const std::string &definition);
// from the next world update
void Add(CThing *object, int def);
void Remove(CThing *object, int index, int def);

} // namespace ContainerActions
