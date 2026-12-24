#pragma once
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

// Names of what a creature is doing, made from the class names of the game
namespace GoalText {

// "CCreatureAction_NavToPos@@" -> "NavToPos"; a nested class
// "CModeSitBench@NCreatureMode@@" gives its own name
inline std::string CoreName(const std::string &rtti) {
  std::string name = rtti.substr(0, rtti.find('@'));
  static const char *prefixes[] = {"CCreatureAction_", "CAIStateGroup_", "CAIStateGroup", "CVillageTask_",
                                   "CVillageTask",     "CMode",          "CCreatureAction"};
  for (const char *prefix : prefixes) {
    const std::string cut = prefix;
    if (name.size() > cut.size() && name.compare(0, cut.size(), cut) == 0) {
      name.erase(0, cut.size());
      break;
    }
  }
  return name;
}

// "NavToPos" -> "Nav to pos"; short capitals such as AI stay as they are
inline std::string Words(const std::string &core) {
  std::string words;
  for (size_t i = 0; i < core.size(); ++i) {
    const unsigned char c = (unsigned char)core[i];
    if (c == '_') {
      if (!words.empty() && words.back() != ' ')
        words += ' ';
      continue;
    }
    if (i > 0 && !words.empty() && words.back() != ' ' && std::isupper(c)) {
      const unsigned char before = (unsigned char)core[i - 1];
      const bool next = i + 1 < core.size() && std::islower((unsigned char)core[i + 1]);
      if (std::islower(before) || std::isdigit(before) || (std::isupper(before) && next))
        words += ' ';
    }
    words += (char)c;
  }
  // a word of one run of capitals stays; the rest goes lower case
  std::string result;
  size_t start = 0;
  while (start <= words.size()) {
    size_t end = words.find(' ', start);
    if (end == std::string::npos)
      end = words.size();
    std::string word = words.substr(start, end - start);
    bool capitals = word.size() > 1;
    for (unsigned char c : word)
      capitals = capitals && std::isupper(c);
    if (!capitals)
      for (char &c : word)
        c = (char)std::tolower((unsigned char)c);
    if (!result.empty())
      result += ' ';
    result += word;
    start = end + 1;
  }
  if (!result.empty() && std::islower((unsigned char)result[0]))
    result[0] = (char)std::toupper((unsigned char)result[0]);
  return result;
}

// A point read out of the game memory that can be a place to go to: a real
// number, inside the world and not too far from the creature
inline bool PlausiblePoint(const float *point, const float *from, float reach) {
  float distance2 = 0;
  for (int i = 0; i < 3; ++i) {
    if (!std::isfinite(point[i]) || std::fabs(point[i]) > 100000.0f)
      return false;
    const float d = point[i] - from[i];
    distance2 += d * d;
  }
  return distance2 <= reach * reach;
}

// a point that is just the origin is the game's "nowhere"
inline bool IsNowhere(const float *point) {
  return std::fabs(point[0]) < 0.001f && std::fabs(point[1]) < 0.001f && std::fabs(point[2]) < 0.001f;
}

inline float Distance(const float *a, const float *b) {
  const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
  return std::sqrt(x * x + y * y + z * z);
}

// Whether a creature is on the move. While its navigation takes it somewhere
// even a slow step counts, as animals make
inline bool IsWalking(float speed, bool heading) { return speed > (heading ? 0.1f : 0.4f); }

// Whether the target is still to be reached. The game leaves it in place after
// the arrival, so without the navigation at work a close one is an old one
inline bool IsAhead(float distance, bool heading) { return distance > (heading ? 0.3f : 1.5f); }

struct Spot {
  float x, y;
};

inline float SpotDistance(Spot a, Spot b) {
  const float x = a.x - b.x, y = a.y - b.y;
  return std::sqrt(x * x + y * y);
}

// how far a point is from a piece of a line
inline float SegmentDistance(Spot p, Spot a, Spot b) {
  const float x = b.x - a.x, y = b.y - a.y, length2 = x * x + y * y;
  float t = length2 > 0 ? ((p.x - a.x) * x + (p.y - a.y) * y) / length2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  return SpotDistance(p, {a.x + x * t, a.y + y * t});
}

// The part of a route still ahead. The ring is the game's list of waypoints as
// walked from any of its nodes, with the node of the list itself somewhere in
// it: that one comes right after the point at the destination. Empty when the
// ring is not a route to there
inline std::vector<Spot> WayAhead(const std::vector<Spot> &ring, Spot from, Spot to) {
  const size_t count = ring.size();
  if (count < 2)
    return {};
  size_t end = 0;
  for (size_t i = 1; i < count; ++i)
    if (SpotDistance(ring[i], to) < SpotDistance(ring[end], to))
      end = i;
  if (!(SpotDistance(ring[end], to) <= 3.0f))
    return {};
  // the same point may stand at the end twice
  for (size_t i = 0; i < count && SpotDistance(ring[(end + 1) % count], ring[end]) < 0.5f; ++i)
    end = (end + 1) % count;

  std::vector<Spot> way;
  for (size_t i = 2; i <= count; ++i)
    way.push_back(ring[(end + i) % count]);
  // the pieces already walked go
  size_t first = 0;
  float nearest = SpotDistance(from, way[0]);
  for (size_t i = 0; i + 1 < way.size(); ++i) {
    const float distance = SegmentDistance(from, way[i], way[i + 1]);
    if (distance <= nearest) {
      nearest = distance;
      first = i + 1;
    }
  }
  std::vector<Spot> ahead = {from};
  for (size_t i = first; i < way.size(); ++i)
    if (SpotDistance(ahead.back(), way[i]) > 0.3f)
      ahead.push_back(way[i]);
  return ahead;
}

} // namespace GoalText
