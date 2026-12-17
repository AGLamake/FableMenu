#pragma once
#include <string>

// Text of the new menu. Its keys are made from function ids and layout titles,
// so the English is a table (English.cpp) and not defaults in the code.

struct EnglishString {
  const char *section;
  const char *key;
  const char *text;
};
extern const EnglishString englishStrings[];
extern const int englishStringCount;

// The string of lang.ini in the chosen language, empty if there is no such key.
// The text stays where it is after a change of the language too
const std::string &NewMenuText(const char *section, const std::string &key);

// The string of [Functions] in English whatever language is chosen, empty if
// there is none
std::string EnglishFunctionText(const std::string &key);
