#include "LuaScripts.h"
#include <Windows.h>
#include <algorithm>
#include <cstdio>

namespace LuaScripts {

namespace {

// enough for any real folder, and the listing can't run away
const size_t maxScripts = 500;
const int maxDepth = 4;

struct Library {
  LuaTasks::Scheduler *scheduler;
  std::string dir;
  Messages messages;
};

std::wstring Wide(const std::string &text) {
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  std::wstring wide(length > 0 ? length - 1 : 0, L'\0');
  if (length > 1)
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], length);
  return wide;
}

std::string Utf8(const wchar_t *text) {
  const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
  std::string utf8(length > 0 ? length - 1 : 0, '\0');
  if (length > 1)
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &utf8[0], length, nullptr, nullptr);
  return utf8;
}

std::wstring Path(const std::string &dir, const std::string &name) { return Wide(dir + name + ".lua"); }

std::string Format(const std::string &format, const std::string &name) {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), name.c_str());
  return text;
}

void Scan(const std::string &dir, const std::string &folder, int depth, std::vector<std::string> &names) {
  WIN32_FIND_DATAW found;
  const HANDLE search = FindFirstFileW(Wide(dir + folder + "*").c_str(), &found);
  if (search == INVALID_HANDLE_VALUE)
    return;
  do {
    const std::string name = Utf8(found.cFileName);
    if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (name != "." && name != ".." && depth < maxDepth)
        Scan(dir, folder + name + "/", depth + 1, names);
    } else if (name.size() > 4 && _stricmp(name.c_str() + name.size() - 4, ".lua") == 0) {
      names.push_back(folder + name.substr(0, name.size() - 4));
    }
  } while (names.size() < maxScripts && FindNextFileW(search, &found));
  FindClose(search);
}

Library &Get(lua_State *L) { return **static_cast<Library **>(lua_touserdata(L, lua_upvalueindex(1))); }

// the clean name of argument 1, an error if it has none
std::string CheckName(lua_State *L) {
  const std::string name = CleanName(luaL_checkstring(L, 1));
  if (name.empty())
    luaL_error(L, "%s", Format(Get(L).messages.badName, lua_tostring(L, 1)).c_str());
  return name;
}

int Run(lua_State *L) {
  Library &library = Get(L);
  const std::string name = CheckName(L);
  const int nargs = lua_gettop(L) - 1;
  if (!Load(L, library.dir, name, library.messages))
    return lua_error(L);
  lua_insert(L, 2);
  const int id = library.scheduler->Start(L, nargs, name);
  if (!id)
    return luaL_error(L, "%s", library.messages.tooMany.c_str());
  lua_pushinteger(L, id);
  return 1;
}

int Require(lua_State *L) {
  Library &library = Get(L);
  const std::string name = CheckName(L);
  lua_settop(L, 1);
  if (lua_getfield(L, lua_upvalueindex(2), name.c_str()) != LUA_TNIL)
    return 1;
  lua_pop(L, 1);
  if (!Load(L, library.dir, name, library.messages))
    return lua_error(L);
  lua_pushstring(L, name.c_str());
  // a module can't wait: it runs inside this call
  lua_call(L, 1, 1);
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    lua_pushboolean(L, 1);
  }
  lua_pushvalue(L, -1);
  lua_setfield(L, lua_upvalueindex(2), name.c_str());
  return 1;
}

int Collect(lua_State *L) {
  delete *static_cast<Library **>(lua_touserdata(L, 1));
  return 0;
}

} // namespace

std::string CleanName(const std::string &name) {
  std::string clean = name;
  std::replace(clean.begin(), clean.end(), '\\', '/');
  if (clean.size() > 4 && _stricmp(clean.c_str() + clean.size() - 4, ".lua") == 0)
    clean.resize(clean.size() - 4);
  if (clean.empty() || clean.front() == '/' || clean.back() == '/' || clean.find("..") != std::string::npos ||
      clean.find_first_of(":*?\"<>|") != std::string::npos)
    return "";
  return clean;
}

bool Exists(const std::string &dir, const std::string &name) {
  const DWORD attributes = GetFileAttributesW(Path(dir, name).c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool Load(lua_State *L, const std::string &dir, const std::string &name, const Messages &messages) {
  FILE *file = nullptr;
  if (_wfopen_s(&file, Path(dir, name).c_str(), L"rb") != 0) {
    lua_pushstring(L, Format(messages.noScript, name).c_str());
    return false;
  }
  std::string code;
  char part[4096];
  for (size_t read; (read = fread(part, 1, sizeof(part), file)) > 0;)
    code.append(part, read);
  fclose(file);
  // Notepad may put a byte order mark first
  if (code.compare(0, 3, "\xEF\xBB\xBF") == 0)
    code.erase(0, 3);
  return luaL_loadbufferx(L, code.c_str(), code.size(), ("@" + name + ".lua").c_str(), "t") == LUA_OK;
}

std::vector<std::string> List(const std::string &dir) {
  std::vector<std::string> names;
  Scan(dir, "", 0, names);
  std::sort(names.begin(), names.end());
  return names;
}

void Install(lua_State *L, LuaTasks::Scheduler &scheduler, const std::string &dir, const Messages &messages) {
  // freed with the state
  *static_cast<Library **>(lua_newuserdatauv(L, sizeof(Library *), 0)) =
      new Library{&scheduler, dir, messages};
  lua_createtable(L, 0, 1);
  lua_pushcfunction(L, Collect);
  lua_setfield(L, -2, "__gc");
  lua_setmetatable(L, -2);

  lua_pushvalue(L, -1);
  lua_pushcclosure(L, Run, 1);
  lua_setglobal(L, "run");
  lua_newtable(L);
  lua_pushcclosure(L, Require, 2);
  lua_setglobal(L, "require");
}

} // namespace LuaScripts
