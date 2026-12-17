#pragma once
#include "ThingTransform.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

// Values of a thing as one line of text, for the clipboard:
//   pos=1.5,2,3;fwd=0,1,0;up=0,0,1;hp=100;maxhp=200
// Any part may be missing. A bare "x y z" is a position, so coordinates written
// by hand can be pasted too. Text that is not entirely valid gives nothing.
namespace ThingText {

struct Values {
  bool hasPosition = false;
  bool hasOrientation = false;
  bool hasHealth = false;
  bool hasMaxHealth = false;
  CVector position = {};
  RHSet orientation = {};
  float health = 0;
  float maxHealth = 0;

  bool Empty() const { return !hasPosition && !hasOrientation && !hasHealth && !hasMaxHealth; }
};

const float healthLimit = 1000000.0f;
const size_t maxLength = 400;

inline std::string Format(const Values &values) {
  std::string text;
  char part[160];
  auto add = [&](const char *format, auto... args) {
    snprintf(part, sizeof(part), format, args...);
    if (!text.empty())
      text += ';';
    text += part;
  };
  if (values.hasPosition)
    add("pos=%g,%g,%g", values.position.X, values.position.Y, values.position.Z);
  if (values.hasOrientation) {
    const CVector &f = values.orientation.Forward;
    const CVector &u = values.orientation.Up;
    add("fwd=%g,%g,%g", f.X, f.Y, f.Z);
    add("up=%g,%g,%g", u.X, u.Y, u.Z);
  }
  if (values.hasHealth)
    add("hp=%g", values.health);
  if (values.hasMaxHealth)
    add("maxhp=%g", values.maxHealth);
  return text;
}

namespace detail {

inline bool Number(const char *&p, float &out) {
  while (*p == ' ' || *p == '\t')
    ++p;
  if (!(*p == '-' || *p == '+' || *p == '.' || (*p >= '0' && *p <= '9')))
    return false;
  char *end;
  const double value = strtod(p, &end);
  if (end == p || !std::isfinite(value) || std::fabs(value) > 1e9)
    return false;
  p = end;
  out = (float)value;
  return true;
}

// three numbers, apart by commas or spaces, then the end of the text
inline bool Triple(const char *p, CVector &out) {
  float v[3];
  for (int i = 0; i < 3; i++) {
    if (!Number(p, v[i]))
      return false;
    while (*p == ' ' || *p == '\t')
      ++p;
    if (*p == ',' || *p == ';')
      ++p;
  }
  while (*p == ' ' || *p == '\t')
    ++p;
  if (*p)
    return false;
  out = {v[0], v[1], v[2]};
  return true;
}

inline bool Single(const char *p, float &out) {
  if (!Number(p, out))
    return false;
  while (*p == ' ' || *p == '\t')
    ++p;
  return !*p;
}

// a direction, kept only if it is about a unit vector
inline bool Direction(const char *p, CVector &out) {
  CVector v;
  if (!Triple(p, v) || !ThingTransform::Valid(v))
    return false;
  const float length = std::sqrt(v.X * v.X + v.Y * v.Y + v.Z * v.Z);
  if (!(length > 0.5f && length < 2.0f))
    return false;
  out = {v.X / length, v.Y / length, v.Z / length};
  return true;
}

} // namespace detail

inline bool Parse(const std::string &text, Values &out) {
  out = Values();
  if (text.empty() || text.size() > maxLength)
    return false;
  for (char c : text)
    if ((unsigned char)c < 0x20 && c != '\t' && c != '\r' && c != '\n')
      return false;
  // the lines of a multi-line paste are one text
  std::string flat = text;
  for (char &c : flat)
    if (c == '\r' || c == '\n')
      c = ' ';

  Values values;
  if (flat.find('=') == std::string::npos) {
    if (!detail::Triple(flat.c_str(), values.position) || !ThingTransform::Valid(values.position))
      return false;
    values.hasPosition = true;
    out = values;
    return true;
  }

  bool hasForward = false, hasUp = false;
  size_t start = 0;
  while (start <= flat.size()) {
    size_t end = flat.find(';', start);
    // a part is "name=value"; ';' only separates parts
    if (end == std::string::npos)
      end = flat.size();
    std::string part = flat.substr(start, end - start);
    start = end + 1;
    const size_t eq = part.find('=');
    if (eq == std::string::npos) {
      if (part.find_first_not_of(" \t") == std::string::npos)
        continue;
      return false;
    }
    size_t a = part.find_first_not_of(" \t");
    size_t b = part.find_last_not_of(" \t", eq - 1);
    if (a == std::string::npos || b == std::string::npos || b < a)
      return false;
    const std::string name = part.substr(a, b - a + 1);
    const char *value = part.c_str() + eq + 1;
    if (name == "pos") {
      if (values.hasPosition || !detail::Triple(value, values.position) || !ThingTransform::Valid(values.position))
        return false;
      values.hasPosition = true;
    } else if (name == "fwd") {
      if (hasForward || !detail::Direction(value, values.orientation.Forward))
        return false;
      hasForward = true;
    } else if (name == "up") {
      if (hasUp || !detail::Direction(value, values.orientation.Up))
        return false;
      hasUp = true;
    } else if (name == "hp" || name == "maxhp") {
      float &target = name == "hp" ? values.health : values.maxHealth;
      bool &has = name == "hp" ? values.hasHealth : values.hasMaxHealth;
      if (has || !detail::Single(value, target) || !(target >= 1.0f && target <= healthLimit))
        return false;
      has = true;
    } else {
      return false;
    }
  }
  // forward without up would leave a thing with half an orientation
  if (hasForward != hasUp)
    return false;
  values.hasOrientation = hasForward;
  if (values.Empty())
    return false;
  out = values;
  return true;
}

} // namespace ThingText
