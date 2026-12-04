#include "../../src/plugin/GameTime.h"
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstring>
int main() {
  int minute = -1;
  assert(ParseGameTime("00:00", minute) && minute == 0);
  assert(ParseGameTime("6:00", minute) && minute == 360);
  assert(ParseGameTime("12:34", minute) && minute == 754);
  assert(ParseGameTime("23:59", minute) && minute == 1439);
  for (const char* s : {"24:00", "12:60", "-1:00", "2:5", "1:234", "12:00x", "", " 6:00"}) {
    minute = 17; assert(!ParseGameTime(s, minute)); assert(minute == 17);
  }
  char out[6];
  FormatGameTime(0.0f, out); assert(std::strcmp(out, "00:00") == 0);
  FormatGameTime(0.25f, out); assert(std::strcmp(out, "06:00") == 0);
  FormatGameTime(0.5f, out); assert(std::strcmp(out, "12:00") == 0);
  FormatGameTime(0.75f, out); assert(std::strcmp(out, "18:00") == 0);
  FormatGameTime(1.0f, out); assert(std::strcmp(out, "00:00") == 0);
  for (int i = 0; i < 1440; ++i) {
    FormatGameTime(GameTimeFromMinutes(i), out);
    int parsed = -1; assert(ParseGameTime(out, parsed) && parsed == i);
  }
}
