#include "LuaHook.h"
#include "LuaGuard.h"
#include "../../minhook/include/MinHook.h"
#include <Windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

static_assert(sizeof(void *) == 4, "the stubs are written for x86");

namespace LuaHook {

namespace {

const int maxHooks = 32;
const int maxArguments = 12;
// a double takes two words
const int maxWords = maxArguments * 2;
// handlers inside handlers
const int maxDepth = 8;
const size_t maxString = 4096;

enum class Type { Void, I8, U8, I16, U16, I32, U32, Float, Double, Bool, Ptr, String };
const char *const typeNames[] = {"void",  "i8",    "u8",     "i16",  "u16", "i32",
                                 "u32",   "float", "double", "bool", "ptr", "string"};
const int typeCount = sizeof(typeNames) / sizeof(typeNames[0]);

enum class Convention { Cdecl, Stdcall, Thiscall };

struct Signature {
  Convention convention;
  Type result;
  Type arguments[maxArguments];
  int count;
  // words of all arguments, the object of thiscall included
  int words;
};

struct Slot {
  // the address the stub of this slot is bound to, 0 if to none
  uintptr_t address;
  void *original;
  // 0 while the hook is off
  int id;
  int function;
  Signature signature;
  // its handler is running, calls from it go to the original
  bool active;
  // calls that are inside the stub now
  std::atomic<int> inside;
  // it was called from another thread, such a hook is not removed for good
  std::atomic<bool> foreign;
};

// what the stub takes back, the offsets are used by its code
struct Result {
  uint32_t integer;
  uint32_t pop;
  double real;
  uint32_t floating;
};

// a call a handler is busy with
struct Context {
  const Slot *slot;
  Signature signature;
  void *original;
  int function;
  // ecx first for thiscall, then the stack
  uint32_t words[maxWords];
  uint32_t ecx;
  uint32_t edx;
  lua_State *thread;
  bool called;
  uint32_t integer;
  double real;
};

Slot slots[maxHooks];
lua_State *state = nullptr;
// one for every level of nesting, anchored in the registry
lua_State *threads[maxDepth];
std::atomic<DWORD> gameThread{0};
Context *current = nullptr;
int depth = 0;
int lastId = 0;
ToPointer pointerOf = nullptr;
Messages messages;

struct Frame {
  void *address;
  const uint32_t *arguments;
  int count;
  uint32_t ecx;
  uint32_t edx;
  bool floating;
  uint32_t integer;
  double real;
};

// The stack pointer is restored after the call, so a wrong convention or number
// of arguments does not move it.
void Invoke(void *data) {
  Frame *frame = static_cast<Frame *>(data);
  void *address = frame->address;
  const uint32_t *arguments = frame->arguments;
  const int count = frame->count;
  const uint32_t first = frame->ecx;
  const uint32_t second = frame->edx;
  const bool floating = frame->floating;
  uint32_t integer = 0;
  double real = 0;
  uint32_t saved;
  __asm {
    mov saved, esp
    mov ecx, count
    mov edx, arguments
  push_next:
    test ecx, ecx
    jz pushed
    dec ecx
    push dword ptr [edx + ecx * 4]
    jmp push_next
  pushed:
    mov eax, address
    mov ecx, first
    mov edx, second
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

bool Floating(Type type) { return type == Type::Float || type == Type::Double; }

Frame MakeFrame(const Signature &signature, void *original, const uint32_t *words, uint32_t ecx, uint32_t edx) {
  const int skip = signature.convention == Convention::Thiscall ? 1 : 0;
  Frame frame = {original, words + skip, signature.words - skip, skip ? words[0] : ecx, edx,
                 Floating(signature.result), 0, 0};
  return frame;
}

bool ReadText(const char *from, char (&to)[maxString], size_t &length) {
  struct Read {
    const char *from;
    char *to;
    size_t length;
  } read = {from, to, 0};
  const bool ok = LuaGuard::Run(
      [](void *data) {
        Read *r = static_cast<Read *>(data);
        while (r->length < maxString && r->from[r->length]) {
          r->to[r->length] = r->from[r->length];
          r->length++;
        }
      },
      &read);
  length = read.length;
  return ok;
}

// pushes the value of type kept in words, or in real for a floating result
void PushValue(lua_State *L, Type type, const uint32_t *words) {
  const uint32_t word = words[0];
  switch (type) {
  case Type::I8:
    lua_pushinteger(L, static_cast<int8_t>(word));
    break;
  case Type::U8:
    lua_pushinteger(L, static_cast<uint8_t>(word));
    break;
  case Type::I16:
    lua_pushinteger(L, static_cast<int16_t>(word));
    break;
  case Type::U16:
    lua_pushinteger(L, static_cast<uint16_t>(word));
    break;
  case Type::I32:
    lua_pushinteger(L, static_cast<int32_t>(word));
    break;
  case Type::U32:
  case Type::Ptr:
    lua_pushinteger(L, word);
    break;
  case Type::Bool:
    lua_pushboolean(L, static_cast<uint8_t>(word) != 0);
    break;
  case Type::Float: {
    float value;
    memcpy(&value, words, sizeof(value));
    lua_pushnumber(L, value);
    break;
  }
  case Type::Double: {
    double value;
    memcpy(&value, words, sizeof(value));
    lua_pushnumber(L, value);
    break;
  }
  case Type::String: {
    char text[maxString];
    size_t length = 0;
    if (word && ReadText(reinterpret_cast<const char *>(static_cast<uintptr_t>(word)), text, length))
      lua_pushlstring(L, text, length);
    else
      lua_pushnil(L);
    break;
  }
  default:
    lua_pushnil(L);
    break;
  }
}

// the result as the handler or call_original sees it
void PushResult(lua_State *L, const Context &context) {
  if (Floating(context.signature.result))
    lua_pushnumber(L, context.signature.result == Type::Float ? static_cast<float>(context.real) : context.real);
  else
    PushValue(L, context.signature.result, &context.integer);
}

// false if the value at index does not fit the type, raises nothing but for a
// userdata that is no pointer
bool ToWords(lua_State *L, int index, Type type, uint32_t *words) {
  const int kind = lua_type(L, index);
  if (Floating(type)) {
    if (kind != LUA_TNUMBER)
      return false;
    if (type == Type::Float) {
      const float value = static_cast<float>(lua_tonumber(L, index));
      memcpy(words, &value, sizeof(value));
    } else {
      const double value = lua_tonumber(L, index);
      memcpy(words, &value, sizeof(value));
    }
    return true;
  }
  if (kind == LUA_TNIL) {
    words[0] = 0;
    return true;
  }
  if (kind == LUA_TBOOLEAN) {
    words[0] = lua_toboolean(L, index);
    return true;
  }
  if (kind == LUA_TUSERDATA && pointerOf) {
    words[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointerOf(L, index)));
    return true;
  }
  int whole = 0;
  const lua_Integer value = lua_tointegerx(L, index, &whole);
  if (kind != LUA_TNUMBER || !whole || value < INT32_MIN || value > static_cast<lua_Integer>(UINT32_MAX))
    return false;
  words[0] = static_cast<uint32_t>(value);
  return true;
}

int CallOriginal(lua_State *L) {
  Context *context = current;
  if (!context || context->thread != L)
    return luaL_error(L, "%s", messages.outside.c_str());
  const Signature &signature = context->signature;
  uint32_t words[maxWords];
  memcpy(words, context->words, sizeof(words));
  const int given = lua_gettop(L);
  if (given) {
    if (given != signature.count) {
      char text[512];
      snprintf(text, sizeof(text), messages.badCount.c_str(), signature.count);
      return luaL_error(L, "%s", text);
    }
    int word = 0;
    for (int i = 0; i < signature.count; i++) {
      const Type type = signature.arguments[i];
      // a text of the script is passed as it is, it lives during the call
      if (type == Type::String && lua_type(L, i + 1) == LUA_TSTRING)
        words[word] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lua_tostring(L, i + 1)));
      else
        luaL_argcheck(L, ToWords(L, i + 1, type, words + word), i + 1, "wrong type");
      word += type == Type::Double ? 2 : 1;
    }
  }
  Frame frame = MakeFrame(signature, context->original, words, context->ecx, context->edx);
  // a crashed one is not called again
  context->called = true;
  if (!LuaGuard::Run(Invoke, &frame))
    return luaL_error(L, "%s", messages.crashed.c_str());
  context->integer = frame.integer;
  context->real = frame.real;
  if (signature.result == Type::Void)
    return 0;
  PushResult(L, *context);
  return 1;
}

// under lua_pcall: the handler with the arguments
int RunHandler(lua_State *L) {
  const Context &context = *static_cast<const Context *>(lua_touserdata(L, 1));
  const Signature &signature = context.signature;
  luaL_checkstack(L, signature.count + 4, nullptr);
  lua_rawgeti(L, LUA_REGISTRYINDEX, context.function);
  int word = 0;
  for (int i = 0; i < signature.count; i++) {
    PushValue(L, signature.arguments[i], context.words + word);
    word += signature.arguments[i] == Type::Double ? 2 : 1;
  }
  lua_call(L, signature.count, 1);
  return 1;
}

// under lua_pcall: what the handler returned, false if it does not fit
int ReadResult(lua_State *L) {
  Context &context = *static_cast<Context *>(lua_touserdata(L, 1));
  const Type type = context.signature.result;
  uint32_t words[2] = {};
  const bool fits = ToWords(L, 2, type, words);
  if (fits && type == Type::Float) {
    float value;
    memcpy(&value, words, sizeof(value));
    context.real = value;
  } else if (fits && type == Type::Double) {
    memcpy(&context.real, words, sizeof(context.real));
  } else if (fits) {
    context.integer = words[0];
  }
  lua_pushboolean(L, fits);
  return 1;
}

// true if the call got its result from the handler or from call_original
bool Handle(Context &context) {
  lua_State *thread = context.thread;
  lua_settop(thread, 0);
  if (!lua_checkstack(thread, 8))
    return context.called;
  lua_pushcfunction(thread, RunHandler);
  lua_pushlightuserdata(thread, &context);
  if (!LuaSandbox::CallInside(thread, 1, 1))
    return context.called;
  const Type type = context.signature.result;
  // a handler that says nothing keeps what call_original got, or gives 0
  if (type == Type::Void || lua_isnil(thread, -1))
    return true;
  lua_pushcfunction(thread, ReadResult);
  lua_pushlightuserdata(thread, &context);
  lua_pushvalue(thread, -3);
  if (!LuaSandbox::CallInside(thread, 2, 1))
    return context.called;
  if (lua_toboolean(thread, -1))
    return true;
  LuaSandbox::Print(thread, LuaSandbox::LineKind::Error, messages.badResult);
  return context.called;
}

void __cdecl Dispatch(int index, uint32_t ecx, uint32_t edx, const uint32_t *stack, Result *result) {
  Slot &slot = slots[index];
  slot.inside++;
  Context context = {};
  context.slot = &slot;
  context.signature = slot.signature;
  context.original = slot.original;
  context.ecx = ecx;
  context.edx = edx;
  const Signature &signature = context.signature;
  const int skip = signature.convention == Convention::Thiscall ? 1 : 0;
  if (skip)
    context.words[0] = ecx;
  for (int i = skip; i < signature.words; i++)
    context.words[i] = stack[i - skip];

  bool done = false;
  const bool mine = GetCurrentThreadId() == gameThread;
  if (!mine) {
    slot.foreign = true;
  } else if (state && slot.id && !slot.active && depth < maxDepth) {
    context.function = slot.function;
    context.thread = threads[depth];
    Context *const outer = current;
    current = &context;
    slot.active = true;
    depth++;
    done = Handle(context);
    lua_settop(context.thread, 0);
    depth--;
    slot.active = false;
    current = outer;
  }
  // the hook is off, or the handler failed before the original was called
  if (!done) {
    Frame frame = MakeFrame(signature, context.original, context.words, ecx, edx);
    Invoke(&frame);
    context.integer = frame.integer;
    context.real = frame.real;
  }
  result->integer = context.integer;
  result->pop = signature.convention == Convention::Cdecl ? 0 : (signature.words - skip) * 4;
  result->real = context.real;
  result->floating = Floating(signature.result);
  slot.inside--;
}

// every slot has its own entry, the rest is shared. The caller's stack is
// popped as the signature says, so the return is a jump
template <int N> __declspec(naked) void Stub() {
  static int index = N;
  __asm {
    push ebp
    mov ebp, esp
    sub esp, 24
    lea eax, [ebp - 24]
    push eax
    lea eax, [ebp + 8]
    push eax
    push edx
    push ecx
    push index
    call Dispatch
    add esp, 20
    cmp dword ptr [ebp - 8], 0
    je plain
    fld qword ptr [ebp - 16]
  plain:
    mov ecx, dword ptr [ebp - 20]
    mov eax, dword ptr [ebp - 24]
    mov esp, ebp
    pop ebp
    pop edx
    add esp, ecx
    jmp edx
  }
}

#define STUBS(n) &Stub<n>, &Stub<n + 1>, &Stub<n + 2>, &Stub<n + 3>
void (*const stubs[maxHooks])() = {STUBS(0),  STUBS(4),  STUBS(8),  STUBS(12),
                                   STUBS(16), STUBS(20), STUBS(24), STUBS(28)};
#undef STUBS

void Unbind(Slot &slot) {
  MH_RemoveHook(reinterpret_cast<void *>(slot.address));
  slot.address = 0;
  slot.original = nullptr;
  slot.foreign = false;
}

// Hooks that are off and that nothing is inside of are removed, so the address
// is free for the menu again
void Tidy() {
  for (Slot &slot : slots) {
    if (slot.address && !slot.id && !slot.inside && !slot.foreign)
      Unbind(slot);
  }
}

void Off(Slot &slot) {
  MH_DisableHook(reinterpret_cast<void *>(slot.address));
  slot.id = 0;
  luaL_unref(state, LUA_REGISTRYINDEX, slot.function);
  slot.function = LUA_NOREF;
}

std::string Format(const std::string &format, int value) {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), value);
  return text;
}

int Error(lua_State *L, const std::string &format, const char *value) {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), value);
  return luaL_error(L, "%s", text);
}

bool FindType(const std::string &name, Type &type) {
  for (int i = 0; i < typeCount; i++) {
    if (name == typeNames[i]) {
      type = static_cast<Type>(i);
      return true;
    }
  }
  return false;
}

// "i32,ptr->void", "->float" or "" for a function without arguments and result
bool Parse(const std::string &text, Signature &signature) {
  std::string clean;
  for (char letter : text) {
    if (letter != ' ')
      clean += letter;
  }
  const size_t arrow = clean.find("->");
  const std::string list = clean.substr(0, arrow);
  signature.result = Type::Void;
  // a text of the handler would not outlive it
  if (arrow != std::string::npos &&
      (!FindType(clean.substr(arrow + 2), signature.result) || signature.result == Type::String))
    return false;
  signature.count = 0;
  signature.words = 0;
  for (size_t from = 0; !list.empty() && from <= list.size();) {
    size_t to = list.find(',', from);
    if (to == std::string::npos)
      to = list.size();
    Type type;
    if (signature.count == maxArguments || !FindType(list.substr(from, to - from), type) || type == Type::Void)
      return false;
    signature.arguments[signature.count++] = type;
    signature.words += type == Type::Double ? 2 : 1;
    from = to + 1;
  }
  return true;
}

int Hook(lua_State *L) {
  const lua_Integer value = luaL_checkinteger(L, 1);
  luaL_argcheck(L, value > 0 && value <= static_cast<lua_Integer>(UINT32_MAX), 1, "not an address");
  const uintptr_t address = static_cast<uintptr_t>(value);
  const char *convention = luaL_checkstring(L, 2);
  const char *text = luaL_checkstring(L, 3);
  luaL_checktype(L, 4, LUA_TFUNCTION);
  Signature signature = {};
  if (strcmp(convention, "cdecl") == 0)
    signature.convention = Convention::Cdecl;
  else if (strcmp(convention, "stdcall") == 0)
    signature.convention = Convention::Stdcall;
  else if (strcmp(convention, "thiscall") == 0)
    signature.convention = Convention::Thiscall;
  else
    return Error(L, messages.badConvention, convention);
  if (!Parse(text, signature))
    return Error(L, messages.badSignature, text);
  // the object comes in ecx
  if (signature.convention == Convention::Thiscall &&
      (!signature.count || Floating(signature.arguments[0])))
    return luaL_error(L, "%s", messages.noThis.c_str());

  Tidy();
  Slot *found = nullptr;
  for (Slot &slot : slots) {
    if (slot.address != address)
      continue;
    if (slot.id)
      return luaL_error(L, "%s", Format(messages.taken, static_cast<int>(address)).c_str());
    found = &slot;
  }
  for (int i = 0; !found && i < maxHooks; i++) {
    if (!slots[i].address)
      found = &slots[i];
  }
  // one that was left bound because of another thread
  for (int i = 0; !found && i < maxHooks; i++) {
    if (!slots[i].id && !slots[i].inside) {
      Unbind(slots[i]);
      found = &slots[i];
    }
  }
  if (!found)
    return luaL_error(L, "%s", Format(messages.tooMany, maxHooks).c_str());

  Slot &slot = *found;
  void *target = reinterpret_cast<void *>(address);
  if (!slot.address) {
    const MH_STATUS status = MH_CreateHook(target, reinterpret_cast<void *>(stubs[found - slots]), &slot.original);
    if (status == MH_ERROR_ALREADY_CREATED)
      return luaL_error(L, "%s", Format(messages.taken, static_cast<int>(address)).c_str());
    if (status != MH_OK)
      return luaL_error(L, "%s", Format(messages.failed, static_cast<int>(address)).c_str());
    slot.address = address;
  }
  lua_pushvalue(L, 4);
  slot.function = luaL_ref(L, LUA_REGISTRYINDEX);
  slot.signature = signature;
  slot.id = ++lastId;
  if (MH_EnableHook(target) != MH_OK) {
    Off(slot);
    Tidy();
    return luaL_error(L, "%s", Format(messages.failed, static_cast<int>(address)).c_str());
  }
  lua_pushinteger(L, slot.id);
  return 1;
}

int Unhook(lua_State *L) {
  const lua_Integer id = luaL_checkinteger(L, 1);
  bool found = false;
  for (Slot &slot : slots) {
    if (id && slot.id == id) {
      Off(slot);
      found = true;
    }
  }
  Tidy();
  lua_pushboolean(L, found);
  return 1;
}

const luaL_Reg functions[] = {{"hook", Hook}, {"unhook", Unhook}, {nullptr, nullptr}};

} // namespace

void Open(lua_State *L, ToPointer toPointer, const Messages &texts) {
  state = L;
  pointerOf = toPointer;
  messages = texts;
  gameThread = GetCurrentThreadId();
  for (lua_State *&thread : threads) {
    thread = lua_newthread(L);
    luaL_ref(L, LUA_REGISTRYINDEX);
  }
  lua_pushcfunction(L, CallOriginal);
  lua_setglobal(L, "call_original");
}

void Close() {
  if (!state)
    return;
  for (Slot &slot : slots) {
    if (slot.id)
      Off(slot);
  }
  Tidy();
  state = nullptr;
}

bool Active() { return depth > 0 && GetCurrentThreadId() == gameThread; }

const luaL_Reg *Functions() { return functions; }

} // namespace LuaHook
