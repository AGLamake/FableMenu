#pragma once
#include <string>

// The files of the scripts folder for the editor of the menu. dir is UTF-8 with
// a trailing backslash, names are relative to it, without ".lua". Nothing
// outside the folder is reached

namespace ScriptFiles {

// a bigger file is not for the editor
const size_t maxSize = 256 * 1024;

// line ends come as "\n", crlf says how the file had them
bool Read(const std::string &dir, const std::string &name, std::string &text, bool &crlf);
// the old file stays whole if the new one can't be written
bool Write(const std::string &dir, const std::string &name, const std::string &text, bool crlf);
bool Delete(const std::string &dir, const std::string &name);
// never over another script
bool Rename(const std::string &dir, const std::string &from, const std::string &to);

// what a player may call a new script: letters, digits, "-" and "_"
bool ValidName(const std::string &name);
// "script1" or the next one that is free
std::string FreeName(const std::string &dir);
// the comment of the first line, empty without one
std::string Title(const std::string &text);
// the spaces a line typed after this one starts with
std::string Indent(const std::string &line);
// the line of "name.lua:3: what", 0 if the message is not about the script
int ErrorLine(const std::string &message, const std::string &name, std::string &what);

} // namespace ScriptFiles
