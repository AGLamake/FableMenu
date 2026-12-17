#include "ScriptFiles.h"
#include "LuaScripts.h"
#include <Windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ScriptFiles {

namespace {

const int longestName = 40;

std::wstring Path(const std::string &dir, const std::string &name, const char *ending = ".lua") {
  const std::string text = dir + name + ending;
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  std::wstring wide(length > 0 ? length - 1 : 0, L'\0');
  if (length > 1)
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], length);
  return wide;
}

bool Safe(const std::string &name) { return !name.empty() && LuaScripts::CleanName(name) == name; }

} // namespace

bool Read(const std::string &dir, const std::string &name, std::string &text, bool &crlf) {
  FILE *file = nullptr;
  if (!Safe(name) || _wfopen_s(&file, Path(dir, name).c_str(), L"rb") != 0)
    return false;
  std::string raw;
  char part[4096];
  for (size_t read; raw.size() <= maxSize && (read = fread(part, 1, sizeof(part), file)) > 0;)
    raw.append(part, read);
  fclose(file);
  // a zero byte would cut the text in the editor and the rest would be lost
  if (raw.size() > maxSize || raw.find('\0') != std::string::npos)
    return false;
  if (raw.compare(0, 3, "\xEF\xBB\xBF") == 0)
    raw.erase(0, 3);
  crlf = raw.find("\r\n") != std::string::npos;
  text.clear();
  for (size_t i = 0; i < raw.size(); i++)
    if (raw[i] != '\r' || i + 1 >= raw.size() || raw[i + 1] != '\n')
      text += raw[i];
  return true;
}

bool Write(const std::string &dir, const std::string &name, const std::string &text, bool crlf) {
  if (!Safe(name))
    return false;
  std::string raw;
  for (const char c : text) {
    if (c == '\n' && crlf)
      raw += '\r';
    raw += c;
  }
  CreateDirectoryW(Path(dir, "", "").c_str(), nullptr);
  const std::wstring target = Path(dir, name), temporary = Path(dir, name, ".lua.tmp");
  FILE *file = nullptr;
  if (_wfopen_s(&file, temporary.c_str(), L"wb") != 0)
    return false;
  const bool written = fwrite(raw.data(), 1, raw.size(), file) == raw.size();
  const bool closed = fclose(file) == 0;
  if (written && closed && MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
    return true;
  DeleteFileW(temporary.c_str());
  return false;
}

bool Delete(const std::string &dir, const std::string &name) {
  return Safe(name) && DeleteFileW(Path(dir, name).c_str()) != 0;
}

bool Rename(const std::string &dir, const std::string &from, const std::string &to) {
  return Safe(from) && Safe(to) && MoveFileExW(Path(dir, from).c_str(), Path(dir, to).c_str(), 0) != 0;
}

bool ValidName(const std::string &name) {
  int letters = 0;
  for (const char c : name) {
    const unsigned char byte = (unsigned char)c;
    // bytes of other languages pass, they come from the keyboard as UTF-8
    if (byte < 0x80 && !isalnum(byte) && c != '-' && c != '_')
      return false;
    if ((byte & 0xC0) != 0x80)
      letters++;
  }
  return letters > 0 && letters <= longestName;
}

std::string FreeName(const std::string &dir) {
  for (int i = 1;; i++) {
    const std::string name = "script" + std::to_string(i);
    if (GetFileAttributesW(Path(dir, name).c_str()) == INVALID_FILE_ATTRIBUTES)
      return name;
  }
}

std::string Title(const std::string &text) {
  size_t start = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
  if (text.compare(start, 2, "--") != 0)
    return "";
  start += 2;
  while (start < text.size() && text[start] == ' ')
    start++;
  size_t end = text.find_first_of("\r\n", start);
  if (end == std::string::npos)
    end = text.size();
  return text.substr(start, end - start);
}

std::string Indent(const std::string &line) {
  const size_t start = line.find_first_not_of(" \t");
  const std::string indent = line.substr(0, start == std::string::npos ? line.size() : start);
  if (start == std::string::npos)
    return indent;
  const std::string code = line.substr(start, line.find_last_not_of(" \t") - start + 1);
  const auto endsWith = [&code](const char *word) {
    const size_t length = strlen(word);
    if (code.size() < length || code.compare(code.size() - length, length, word) != 0)
      return false;
    if (code.size() == length)
      return true;
    const unsigned char before = (unsigned char)code[code.size() - length - 1];
    return !isalnum(before) && before != '_';
  };
  const bool opens = endsWith("do") || endsWith("then") || endsWith("else") || endsWith("repeat") ||
                     (code.back() == ')' && code.find("function") != std::string::npos &&
                      code.find(" end") == std::string::npos) ||
                     code.back() == '{';
  return opens ? indent + "  " : indent;
}

int ErrorLine(const std::string &message, const std::string &name, std::string &what) {
  const std::string start = name + ".lua:";
  if (message.compare(0, start.size(), start) != 0)
    return 0;
  const int line = atoi(message.c_str() + start.size());
  const size_t colon = message.find(": ", start.size());
  if (line <= 0 || colon == std::string::npos)
    return 0;
  what = message.substr(colon + 2);
  return line;
}

} // namespace ScriptFiles
