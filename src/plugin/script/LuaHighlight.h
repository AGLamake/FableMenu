#pragma once
#include <cstring>
#include <string>
#include <vector>

// Where the comments, the strings and the keywords of a Lua text are, for the
// colors of the editor. Plain text between them is not listed
namespace LuaHighlight {

enum class Kind { Comment, String, Keyword };

struct Span {
  size_t start, end;
  Kind kind;
};

namespace detail {

inline bool Word(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_'; }

inline bool Keyword(const std::string &word) {
  static const char *const words[] = {"and",  "break", "do",     "else", "elseif", "end",   "false", "for",
                                      "function", "if", "in",    "local", "nil",   "not",   "or",    "repeat",
                                      "return", "then", "true",  "until", "while"};
  for (const char *keyword : words)
    if (word == keyword)
      return true;
  return false;
}

// "[[", "[=[" and so on at the start: the closing bracket, empty if there is none
inline std::string LongClose(const std::string &text, size_t at) {
  if (at >= text.size() || text[at] != '[')
    return "";
  size_t i = at + 1;
  while (i < text.size() && text[i] == '=')
    i++;
  if (i >= text.size() || text[i] != '[')
    return "";
  return "]" + std::string(i - at - 1, '=') + "]";
}

} // namespace detail

inline std::vector<Span> Find(const std::string &text) {
  using namespace detail;
  std::vector<Span> spans;
  const size_t size = text.size();
  size_t i = 0;
  while (i < size) {
    const char c = text[i];
    if (c == '-' && i + 1 < size && text[i + 1] == '-') {
      const size_t start = i;
      const std::string close = LongClose(text, i + 2);
      size_t end;
      if (!close.empty()) {
        end = text.find(close, i + 2);
        end = end == std::string::npos ? size : end + close.size();
      } else {
        end = text.find('\n', i);
        if (end == std::string::npos)
          end = size;
      }
      spans.push_back({start, end, Kind::Comment});
      i = end;
    } else if (c == '"' || c == '\'') {
      // the string ends with its quote or with the line
      const size_t start = i++;
      while (i < size && text[i] != c && text[i] != '\n') {
        if (text[i] == '\\' && i + 1 < size && text[i + 1] != '\n')
          i++;
        i++;
      }
      if (i < size && text[i] == c)
        i++;
      spans.push_back({start, i, Kind::String});
    } else if (c == '[' && !LongClose(text, i).empty()) {
      const std::string close = LongClose(text, i);
      size_t end = text.find(close, i + 1);
      end = end == std::string::npos ? size : end + close.size();
      spans.push_back({i, end, Kind::String});
      i = end;
    } else if (Word(c)) {
      const size_t start = i;
      while (i < size && Word(text[i]))
        i++;
      if (!isdigit(static_cast<unsigned char>(c)) && Keyword(text.substr(start, i - start)))
        spans.push_back({start, i, Kind::Keyword});
    } else {
      i++;
    }
  }
  return spans;
}

} // namespace LuaHighlight
