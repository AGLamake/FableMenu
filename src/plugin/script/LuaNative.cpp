#include "LuaNative.h"
#include "LuaGuard.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

static_assert(sizeof(void *) == 4, "the calls are written for x86");

namespace LuaNative {

namespace {

const int maxArguments = 12;
const size_t maxString = 4096;

enum class Type { Void, I8, U8, I16, U16, I32, U32, Float, Double, Bool, Ptr, String };
const char *const typeNames[] = {"void",  "i8",     "u8",   "i16", "u16",   "i32",
                                 "u32",   "float",  "double", "bool", "ptr", "string"};
const int typeSizes[] = {0, 1, 1, 2, 2, 4, 4, 4, 8, 1, 4, 0};

enum class Convention { Cdecl, Stdcall, Thiscall };

ToPointer pointerOf = nullptr;
Messages messages;

int Error(lua_State *L, const std::string &format, const char *name) {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), name);
  return luaL_error(L, "%s", text);
}

int MemoryError(lua_State *L, uintptr_t address) {
  char text[512];
  snprintf(text, sizeof(text), messages.badMemory.c_str(), static_cast<unsigned>(address));
  return luaL_error(L, "%s", text);
}

Type CheckType(lua_State *L, int index, bool allowVoid) {
  const char *name = luaL_checkstring(L, index);
  for (int i = allowVoid ? 0 : 1; i < static_cast<int>(sizeof(typeNames) / sizeof(typeNames[0])); i++) {
    if (strcmp(name, typeNames[i]) == 0)
      return static_cast<Type>(i);
  }
  Error(L, messages.badType, name);
  return Type::Void;
}

uintptr_t CheckAddress(lua_State *L, int index) {
  const lua_Integer value = luaL_checkinteger(L, index);
  luaL_argcheck(L, value >= INT32_MIN && value <= static_cast<lua_Integer>(UINT32_MAX), index, "not an address");
  return static_cast<uintptr_t>(static_cast<uint32_t>(value));
}

struct Copy {
  void *to;
  const void *from;
  size_t size;
};

bool Move(void *to, const void *from, size_t size) {
  Copy copy{to, from, size};
  return LuaGuard::Run(
      [](void *data) {
        const Copy *c = static_cast<Copy *>(data);
        memcpy(c->to, c->from, c->size);
      },
      &copy);
}

// a text up to its zero, byte by byte so that the end of a page is fine
struct TextRead {
  const char *from;
  char *to;
  size_t length;
};

bool ReadText(const char *from, char (&to)[maxString], size_t &length) {
  TextRead read{from, to, 0};
  const bool ok = LuaGuard::Run(
      [](void *data) {
        TextRead *r = static_cast<TextRead *>(data);
        while (r->length < maxString && r->from[r->length]) {
          r->to[r->length] = r->from[r->length];
          r->length++;
        }
      },
      &read);
  length = read.length;
  return ok;
}

// the value of a result or of a read, the bytes are at data
void PushValue(lua_State *L, Type type, const void *data) {
  uint64_t raw = 0;
  memcpy(&raw, data, typeSizes[static_cast<int>(type)]);
  switch (type) {
  case Type::I8:
    lua_pushinteger(L, static_cast<int8_t>(raw));
    break;
  case Type::U8:
    lua_pushinteger(L, static_cast<uint8_t>(raw));
    break;
  case Type::I16:
    lua_pushinteger(L, static_cast<int16_t>(raw));
    break;
  case Type::U16:
    lua_pushinteger(L, static_cast<uint16_t>(raw));
    break;
  case Type::I32:
    lua_pushinteger(L, static_cast<int32_t>(raw));
    break;
  case Type::U32:
  case Type::Ptr:
    lua_pushinteger(L, static_cast<uint32_t>(raw));
    break;
  case Type::Bool:
    lua_pushboolean(L, static_cast<uint8_t>(raw) != 0);
    break;
  case Type::Float: {
    float value;
    memcpy(&value, data, sizeof(value));
    lua_pushnumber(L, value);
    break;
  }
  case Type::Double: {
    double value;
    memcpy(&value, data, sizeof(value));
    lua_pushnumber(L, value);
    break;
  }
  default:
    lua_pushnil(L);
    break;
  }
}

// an integer that fits in four bytes, signed or not
uint32_t CheckWord(lua_State *L, int index) {
  const lua_Integer value = luaL_checkinteger(L, index);
  luaL_argcheck(L, value >= INT32_MIN && value <= static_cast<lua_Integer>(UINT32_MAX), index,
                "does not fit in 4 bytes");
  return static_cast<uint32_t>(value);
}

int Read(lua_State *L) {
  const uintptr_t address = CheckAddress(L, 1);
  const Type type = CheckType(L, 2, false);
  if (type == Type::String) {
    char text[maxString];
    size_t length = 0;
    if (!ReadText(reinterpret_cast<const char *>(address), text, length))
      return MemoryError(L, address);
    lua_pushlstring(L, text, length);
    return 1;
  }
  uint64_t raw = 0;
  if (!Move(&raw, reinterpret_cast<const void *>(address), typeSizes[static_cast<int>(type)]))
    return MemoryError(L, address);
  PushValue(L, type, &raw);
  return 1;
}

int Write(lua_State *L) {
  const uintptr_t address = CheckAddress(L, 1);
  const Type type = CheckType(L, 2, false);
  uint64_t raw = 0;
  size_t size = typeSizes[static_cast<int>(type)];
  const void *from = &raw;
  switch (type) {
  case Type::String:
    from = luaL_checklstring(L, 3, &size);
    size++;
    break;
  case Type::Float: {
    const float value = static_cast<float>(luaL_checknumber(L, 3));
    memcpy(&raw, &value, sizeof(value));
    break;
  }
  case Type::Double: {
    const double value = luaL_checknumber(L, 3);
    memcpy(&raw, &value, sizeof(value));
    break;
  }
  case Type::Bool:
    luaL_checktype(L, 3, LUA_TBOOLEAN);
    raw = lua_toboolean(L, 3);
    break;
  default:
    raw = CheckWord(L, 3);
    break;
  }
  if (!Move(reinterpret_cast<void *>(address), from, size))
    return MemoryError(L, address);
  return 0;
}

struct Frame {
  uintptr_t address;
  Convention convention;
  uint32_t arguments[maxArguments];
  int count;
  bool floating;
  uint32_t integer;
  double real;
};

// The stack pointer is restored after the call, so a wrong convention or number
// of arguments does not move it.
void Invoke(void *data) {
  Frame *frame = static_cast<Frame *>(data);
  const uintptr_t address = frame->address;
  const uint32_t *arguments = frame->arguments;
  int first = 0;
  uint32_t self = 0;
  if (frame->convention == Convention::Thiscall) {
    self = arguments[0];
    first = 1;
  }
  const int count = frame->count;
  const bool floating = frame->floating;
  uint32_t integer = 0;
  double real = 0;
  uint32_t saved;
  __asm {
    mov saved, esp
    mov ecx, count
    mov edx, arguments
  push_next:
    cmp ecx, first
    jle pushed
    dec ecx
    push dword ptr [edx + ecx * 4]
    jmp push_next
  pushed:
    mov ecx, self
    mov eax, address
    call eax
    mov esp, saved
    mov integer, eax
    cmp floating, 0
    je done
    fstp real
  done:
  }
  frame->integer = integer;
  frame->real = real;
}

int Call(lua_State *L) {
  Frame frame = {};
  frame.address = CheckAddress(L, 1);
  const char *convention = luaL_checkstring(L, 2);
  if (strcmp(convention, "cdecl") == 0)
    frame.convention = Convention::Cdecl;
  else if (strcmp(convention, "stdcall") == 0)
    frame.convention = Convention::Stdcall;
  else if (strcmp(convention, "thiscall") == 0)
    frame.convention = Convention::Thiscall;
  else
    return Error(L, messages.badConvention, convention);
  const Type result = CheckType(L, 3, true);
  frame.floating = result == Type::Float || result == Type::Double;

  frame.count = lua_gettop(L) - 3;
  if (frame.count > maxArguments)
    return luaL_error(L, "%s", messages.tooMany.c_str());
  if (frame.convention == Convention::Thiscall && frame.count < 1)
    return luaL_error(L, "%s", messages.noThis.c_str());
  for (int i = 0; i < frame.count; i++) {
    const int index = i + 4;
    uint32_t &word = frame.arguments[i];
    switch (lua_type(L, index)) {
    case LUA_TNIL:
      break;
    case LUA_TBOOLEAN:
      word = lua_toboolean(L, index);
      break;
    case LUA_TUSERDATA:
      luaL_argcheck(L, pointerOf != nullptr, index, "number expected");
      word = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointerOf(L, index)));
      break;
    default:
      // a float goes as a float, a whole number as an integer
      if (lua_isinteger(L, index)) {
        word = CheckWord(L, index);
      } else {
        const float value = static_cast<float>(luaL_checknumber(L, index));
        memcpy(&word, &value, sizeof(value));
      }
      break;
    }
  }

  if (!LuaGuard::Run(Invoke, &frame))
    return luaL_error(L, "%s", messages.crashed.c_str());

  if (result == Type::Void)
    return 0;
  if (result == Type::String) {
    char text[maxString];
    size_t length = 0;
    const char *from = reinterpret_cast<const char *>(static_cast<uintptr_t>(frame.integer));
    if (!from) {
      lua_pushnil(L);
      return 1;
    }
    if (!ReadText(from, text, length))
      return MemoryError(L, frame.integer);
    lua_pushlstring(L, text, length);
    return 1;
  }
  if (result == Type::Float)
    lua_pushnumber(L, static_cast<float>(frame.real));
  else if (result == Type::Double)
    lua_pushnumber(L, frame.real);
  else
    PushValue(L, result, &frame.integer);
  return 1;
}

const luaL_Reg functions[] = {{"read", Read}, {"write", Write}, {"call", Call}, {nullptr, nullptr}};

} // namespace

void Configure(ToPointer toPointer, const Messages &texts) {
  pointerOf = toPointer;
  messages = texts;
}

const luaL_Reg *Functions() { return functions; }

} // namespace LuaNative
