#pragma once
#include <cmath>
#include <cstdio>

inline bool ParseGameTime(const char *text, int &minutes) {
  if (!text || text[0] < '0' || text[0] > '9') return false;
  int hour = text[0] - '0';
  int pos = 1;
  if (text[pos] >= '0' && text[pos] <= '9') {
    hour = hour * 10 + text[pos] - '0';
    ++pos;
  }
  if (text[pos++] != ':' || !text[pos] || !text[pos + 1] || text[pos + 2])
    return false;
  if (text[pos] < '0' || text[pos] > '9' || text[pos + 1] < '0' || text[pos + 1] > '9')
    return false;
  int minute = (text[pos] - '0') * 10 + text[pos + 1] - '0';
  if (hour >= 24 || minute >= 60) return false;
  minutes = hour * 60 + minute;
  return true;
}

inline float GameTimeFromMinutes(int minutes) {
  return static_cast<float>(minutes) / 1440.0f;
}

inline void FormatGameTime(float value, char (&out)[6]) {
  if (!std::isfinite(value)) value = 0.0f;
  value = std::fmod(value, 1.0f);
  if (value < 0.0f) value += 1.0f;
  int minutes = static_cast<int>(value * 1440.0f + 0.0001f) % 1440;
  std::snprintf(out, sizeof(out), "%02d:%02d", minutes / 60, minutes % 60);
}
