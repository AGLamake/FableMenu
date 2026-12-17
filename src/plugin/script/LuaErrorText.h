#pragma once
#include <cstring>
#include <string>

// The common errors of Lua said in the words of the menu. What does not match
// is left as it is. Texts take %1, %2 and %3 for the parts of the message
namespace LuaErrorText {

struct Texts {
  // 'end' expected (to close 'if' at line 3): the word, what it closes, the line
  std::string close;
  // unexpected symbol near <eof>
  std::string unfinished;
  std::string unexpected;
  std::string noName;
  std::string openString;
  std::string syntax;
  std::string expected;
  std::string callNil;
  std::string arithmeticNil;
  std::string indexNil;
  std::string concatNil;
  // <eof> where it is left in a message
  std::string endOfFile;
};

namespace detail {

inline std::string Fill(const std::string &text, const std::string &a, const std::string &b = "",
                        const std::string &c = "") {
  std::string result;
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] == '%' && i + 1 < text.size() && text[i + 1] >= '1' && text[i + 1] <= '3') {
      result += text[i + 1] == '1' ? a : text[i + 1] == '2' ? b : c;
      i++;
    } else {
      result += text[i];
    }
  }
  // a name that is not known takes its colon with it
  const size_t colon = result.find_last_not_of(" ");
  if (a.empty() && colon != std::string::npos && result[colon] == ':')
    result.erase(colon);
  return result;
}

inline bool Word(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// the end of the line that starts at from
inline size_t LineEnd(const std::string &text, size_t from) {
  const size_t end = text.find('\n', from);
  return end == std::string::npos ? text.size() : end;
}

// replaces [from, to) of the message
inline std::string Put(const std::string &message, size_t from, size_t to, const std::string &with) {
  return message.substr(0, from) + with + message.substr(to);
}

// "attempt to ... a nil value" and what is named after it: (global 'x')
inline bool Nil(const std::string &message, const char *head, std::string &name, size_t &from, size_t &to) {
  from = message.find(head);
  if (from == std::string::npos)
    return false;
  to = from + strlen(head);
  name.clear();
  // " (kind 'name')"
  if (message.compare(to, 2, " (") != 0)
    return true;
  size_t at = to + 2;
  const size_t kind = at;
  while (at < message.size() && Word(message[at]))
    at++;
  if (at == kind || message.compare(at, 2, " '") != 0)
    return true;
  const size_t start = at + 2;
  size_t end = start;
  while (end < message.size() && Word(message[end]))
    end++;
  if (end == start || message.compare(end, 2, "')") != 0)
    return true;
  name = message.substr(start, end - start);
  to = end + 2;
  return true;
}

} // namespace detail

inline std::string Explain(const std::string &message, const Texts &texts) {
  using namespace detail;
  std::string result = message;
  size_t from = 0, to = 0, at = 0;
  std::string name;

  // 'A' expected (to close 'B' at line N) near ...
  const std::string closing = "' expected (to close '";
  if ((at = message.find(closing)) != std::string::npos && at > 0) {
    const size_t open = message.rfind('\'', at - 1);
    const size_t endB = message.find("' at line ", at + closing.size());
    if (open != std::string::npos && endB != std::string::npos) {
      size_t number = endB + 10, last = number;
      while (last < message.size() && isdigit(static_cast<unsigned char>(message[last])))
        last++;
      if (last > number && message.compare(last, 7, ") near ") == 0 && last + 7 < message.size())
        return Put(message, open, LineEnd(message, last), Fill(texts.close, message.substr(open + 1, at - open - 1),
                                                                message.substr(at + closing.size(), endB - at - closing.size()),
                                                                message.substr(number, last - number)));
    }
  }
  const auto after = [&](const char *head, std::string &rest, size_t &start, size_t &end) {
    start = message.find(head);
    if (start == std::string::npos)
      return false;
    const size_t from = start + strlen(head);
    end = LineEnd(message, from);
    rest = message.substr(from, end - from);
    return !rest.empty();
  };
  std::string rest;
  if ((from = message.find("unexpected symbol near <eof>")) != std::string::npos)
    return Put(message, from, from + 28, Fill(texts.unfinished, ""));
  if (after("unexpected symbol near ", rest, from, to))
    return Put(message, from, to, Fill(texts.unexpected, rest));
  if (after("<name> expected near ", rest, from, to))
    return Put(message, from, to, Fill(texts.noName, rest));
  if ((from = message.find("unfinished string near")) != std::string::npos)
    return Put(message, from, LineEnd(message, from), Fill(texts.openString, ""));
  if (after("syntax error near ", rest, from, to))
    return Put(message, from, to, Fill(texts.syntax, rest));

  // 'X' expected near Y
  const std::string expected = "' expected near ";
  if ((at = message.find(expected)) != std::string::npos) {
    const size_t open = message.find('\'');
    const size_t end = LineEnd(message, at);
    if (open != std::string::npos && open < at && at + expected.size() < end)
      return Put(message, open, end, Fill(texts.expected, message.substr(open + 1, at - open - 1),
                                          message.substr(at + expected.size(), end - at - expected.size())));
  }

  if (Nil(message, "attempt to call a nil value", name, from, to) && !name.empty())
    return Put(message, from, to, Fill(texts.callNil, name));
  if (Nil(message, "attempt to perform arithmetic on a nil value", name, from, to))
    return Put(message, from, to, Fill(texts.arithmeticNil, name));
  if (Nil(message, "attempt to index a nil value", name, from, to))
    return Put(message, from, to, Fill(texts.indexNil, name));
  if (Nil(message, "attempt to concatenate a nil value", name, from, to))
    return Put(message, from, to, Fill(texts.concatNil, name));

  while ((from = result.find("<eof>")) != std::string::npos)
    result = Put(result, from, from + 5, texts.endOfFile);
  return result;
}

} // namespace LuaErrorText
