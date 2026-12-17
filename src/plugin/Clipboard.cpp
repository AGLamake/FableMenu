#include "menu/MenuCommon.h"

bool SetClipboardText(const char *text) {
  if (!text)
    return false;
  const size_t len = strlen(text) + 1;
  HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
  if (!hMem)
    return false;
  void *data = GlobalLock(hMem);
  if (!data) {
    GlobalFree(hMem);
    return false;
  }
  memcpy(data, text, len);
  GlobalUnlock(hMem);
  if (!OpenClipboard(NULL)) {
    GlobalFree(hMem);
    return false;
  }
  EmptyClipboard();
  // the clipboard owns the memory only if this succeeds
  const bool set = SetClipboardData(CF_TEXT, hMem) != NULL;
  if (!set)
    GlobalFree(hMem);
  CloseClipboard();
  return set;
}

void CopyToClipboard(char *name, char *description) {
  if (!SetClipboardText(name))
    return;
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(
      GetLang()
          .ReadString("Lists", "list_notification", "Copied %s to clipboard!")
          .c_str(),
      description);
}

void CopyToClipboard(char *name) { CopyToClipboard(name, name); }

bool GetClipboardText(std::string &text) {
  text.clear();
  if (!OpenClipboard(NULL))
    return false;
  bool got = false;
  HANDLE data = GetClipboardData(CF_TEXT);
  if (data) {
    const char *chars = (const char *)GlobalLock(data);
    if (chars) {
      // not trusting the terminator of what another program put there
      const size_t size = GlobalSize(data);
      const size_t length = strnlen(chars, size);
      if (length < size) {
        text.assign(chars, length);
        got = true;
      }
      GlobalUnlock(data);
    }
  }
  CloseClipboard();
  return got;
}
