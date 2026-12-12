#include "LuaGuard.h"
#include <Windows.h>

namespace LuaGuard {

namespace {

// the code of a C++ exception raised by MSVC
const DWORD cppException = 0xE06D7363;

int Filter(DWORD code) {
  // a used up stack can't be recovered from here
  return code == cppException || code == EXCEPTION_STACK_OVERFLOW ? EXCEPTION_CONTINUE_SEARCH
                                                                  : EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

bool Run(void (*call)(void *), void *data) {
  __try {
    call(data);
    return true;
  } __except (Filter(GetExceptionCode())) {
    return false;
  }
}

} // namespace LuaGuard
