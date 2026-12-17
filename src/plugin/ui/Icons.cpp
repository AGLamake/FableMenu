#include "IconPath.h"
#include "Themes.h"
#include "Widgets.h"
#include <map>

void DrawIcon(ImDrawList *list, const char *name, ImVec2 at, float size, ImU32 color) {
  if (const Themes::Picture own = Themes::Icon(name)) {
    list->AddImage((ImTextureID)own.texture, at, {at.x + size, at.y + size}, {0, 0}, {1, 1}, color);
    return;
  }
  // read once, at the size of the paths
  static std::map<std::string, std::vector<std::vector<Vec2>>> icons;
  auto found = icons.find(name);
  if (found == icons.end()) {
    const char *path = IconData(name);
    found = icons.emplace(name, path ? ParsePath(path, 24.0f) : std::vector<std::vector<Vec2>>()).first;
  }
  const float scale = size / 24.0f;
  static std::vector<ImVec2> points;
  for (const std::vector<Vec2> &line : found->second) {
    const bool closed = line.size() > 2 && std::fabs(line.front().x - line.back().x) < 0.01f &&
                        std::fabs(line.front().y - line.back().y) < 0.01f;
    points.clear();
    for (size_t i = 0; i + closed < line.size(); i++)
      points.push_back({at.x + line[i].x * scale, at.y + line[i].y * scale});
    list->AddPolyline(points.data(), (int)points.size(), color, closed ? ImDrawFlags_Closed : 0,
                      (std::max)(1.8f * scale, 1.0f));
  }
}
