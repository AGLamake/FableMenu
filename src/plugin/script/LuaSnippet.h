#pragma once
#include "../ui/MenuFunction.h"
#include "api/ApiModel.h"
#include <functional>
#include <string>

// The line of a script that does what a function of the menu does now
namespace LuaSnippet {

// the id of an entry of a list the API names its choices by, "" if unknown
using ItemId = std::function<std::string(const std::string &list, int i)>;

// "" for a function the scripts have no command for
std::string Command(const Api::Model &model, const MenuFunction &fn, const ItemId &itemId);

} // namespace LuaSnippet
