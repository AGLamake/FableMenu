#include "menu/MenuCommon.h"

static bool SetClipboardText(const char *text) {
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

std::string GetClipboardText() {
  std::string result;

  if (!OpenClipboard(nullptr)) {
    return result;
  }

  if (IsClipboardFormatAvailable(CF_TEXT)) {
    HANDLE hData = GetClipboardData(CF_TEXT);
    if (hData != nullptr) {
      char *pszText = static_cast<char *>(GlobalLock(hData));
      if (pszText != nullptr) {
        result = pszText;
        GlobalUnlock(hData);
      }
    }
  }

  CloseClipboard();

  return result;
}
