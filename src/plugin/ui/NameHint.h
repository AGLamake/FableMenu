#pragma once
#include "../../gui/imgui/imgui.h"
#include <string>

// The original name of a thing, a spell or a creature, shown over its translated name once the
// cursor has stayed on it for a while
namespace NameHint {

// seconds
constexpr double delay = 2.5;

// the line of the hint: the key of the original name, a definition or a text of the game
inline std::string Quoted(const std::string &key) { return "Original key: \"" + key + "\""; }

// right after the item that shows the translated name; nothing for an empty or the same name
inline void Show(const std::string &original, const std::string &shown) {
  static unsigned long long item = 0;
  static double since = 0;
  static int frame = -2;
  if (original.empty() || original == shown || !ImGui::IsItemHovered())
    return;
  const ImVec2 corner = ImGui::GetItemRectMin();
  const unsigned long long key =
      (static_cast<unsigned long long>(static_cast<int>(corner.x)) << 32) ^ static_cast<unsigned int>(static_cast<int>(corner.y));
  const int now = ImGui::GetFrameCount();
  // a new item, or the cursor has been away since the last frame
  if (key != item || now - frame > 1)
    since = ImGui::GetTime();
  item = key;
  frame = now;
  if (ImGui::GetTime() - since >= delay)
    ImGui::SetTooltip("%s", original.c_str());
}

} // namespace NameHint
