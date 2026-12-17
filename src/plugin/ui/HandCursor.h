#pragma once
#include "../../gui/imgui/imgui_internal.h"

// Call after everything is drawn: a hand over whatever takes a click. Text
// fields and window edges have already picked their own cursor
inline void HandCursor() {
  ImGuiContext &g = *ImGui::GetCurrentContext();
  if (g.MouseCursor != ImGuiMouseCursor_Arrow || !g.HoveredId || g.HoveredIdDisabled || !g.HoveredWindow)
    return;
  for (int axis = ImGuiAxis_X; axis <= ImGuiAxis_Y; ++axis)
    if (g.HoveredId == ImGui::GetWindowScrollbarID(g.HoveredWindow, (ImGuiAxis)axis))
      return;
  g.MouseCursor = ImGuiMouseCursor_Hand;
}
