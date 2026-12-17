#include "Themes.h"
#include "../Settings.h"
#include "../../gui/log.h"
#include "../../utils/ModPaths.h"
#include <Windows.h>
#include <wincodec.h>
#include <algorithm>
#include <map>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace Themes {
namespace {

// enough for any theme, a mistake or a huge file is not read
constexpr DWORD maxIni = 64 * 1024;
constexpr DWORD maxFont = 4 * 1024 * 1024;
constexpr UINT maxSide = 2048;
constexpr int maxIcons = 100;
constexpr DWORD maxPicture = 8 * 1024 * 1024;

ThemeSpec::Theme current;
std::map<std::string, std::vector<unsigned char>> fonts;
std::map<std::string, Picture> icons;
Picture logo, header;
bool previewing = false;
ThemeDraft::Draft preview;

std::wstring Wide(const std::string &text) {
  const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  std::wstring wide(size > 0 ? size - 1 : 0, L'\0');
  if (size > 1)
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], size);
  return wide;
}

std::string Narrow(const wchar_t *text) {
  const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
  std::string narrow(size > 0 ? size - 1 : 0, '\0');
  if (size > 1)
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &narrow[0], size, nullptr, nullptr);
  return narrow;
}

std::wstring Root() { return Wide(GetModDirUTF8()) + L"themes\\"; }

bool Read(const std::wstring &path, DWORD limit, std::vector<unsigned char> &data) {
  const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                  OPEN_EXISTING, 0, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  const DWORD size = GetFileSize(file, nullptr);
  DWORD read = 0;
  bool done = size != INVALID_FILE_SIZE && size <= limit;
  if (done) {
    data.resize(size);
    done = !size || (ReadFile(file, data.data(), size, &read, nullptr) && read == size);
  }
  CloseHandle(file);
  return done;
}

// A managed texture: it survives the game resetting the device
Picture Upload(IDirect3DDevice9 *device, IWICImagingFactory *factory, const std::wstring &path) {
  Picture picture;
  IWICBitmapDecoder *decoder = nullptr;
  IWICBitmapFrameDecode *frame = nullptr;
  IWICFormatConverter *converter = nullptr;
  UINT width = 0, height = 0;
  if (SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                   WICDecodeMetadataCacheOnDemand, &decoder)) &&
      SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) && width && height &&
      width <= maxSide && height <= maxSide && SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
      SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                      WICBitmapPaletteTypeCustom))) {
    IDirect3DTexture9 *texture = nullptr;
    D3DLOCKED_RECT locked;
    if (SUCCEEDED(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)) &&
        SUCCEEDED(texture->LockRect(0, &locked, nullptr, 0))) {
      const bool copied = SUCCEEDED(converter->CopyPixels(nullptr, locked.Pitch, locked.Pitch * height,
                                                          static_cast<BYTE *>(locked.pBits)));
      texture->UnlockRect(0);
      if (copied) {
        picture.texture = texture;
        picture.width = static_cast<float>(width);
        picture.height = static_cast<float>(height);
        texture = nullptr;
      }
    }
    if (texture)
      texture->Release();
  }
  if (converter)
    converter->Release();
  if (frame)
    frame->Release();
  if (decoder)
    decoder->Release();
  return picture;
}

void Drop(Picture &picture) {
  if (picture.texture)
    picture.texture->Release();
  picture = Picture();
}

void Forget() {
  Drop(logo);
  Drop(header);
  for (auto &icon : icons)
    Drop(icon.second);
  icons.clear();
  fonts.clear();
  current = ThemeSpec::Theme();
}

void LoadPictures(IDirect3DDevice9 *device, const std::wstring &folder) {
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IWICImagingFactory *factory = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(&factory)))) {
    const auto picture = [&](const std::string &file) {
      Picture loaded;
      if (!file.empty()) {
        loaded = Upload(device, factory, folder + Wide(file));
        if (!loaded)
          LogWarning("Theme picture %s can't be loaded", file.c_str());
      }
      return loaded;
    };
    logo = picture(current.logo);
    header = picture(current.header);
    // the logo of the menu where the theme has none of its own
    const std::wstring common = Root() + L"logo.png";
    if (!logo && GetFileAttributesW(common.c_str()) != INVALID_FILE_ATTRIBUTES)
      logo = Upload(device, factory, common);

    if (previewing) {
      for (const auto &own : preview.icons) {
        const Picture icon = Upload(device, factory, Wide(own.second));
        if (icon)
          icons[own.first] = icon;
      }
    }
    WIN32_FIND_DATAW found;
    // the standard theme has no folder
    const HANDLE search =
        folder.empty() ? INVALID_HANDLE_VALUE : FindFirstFileW((folder + L"icons\\*.png").c_str(), &found);
    if (search != INVALID_HANDLE_VALUE) {
      do {
        std::string name = Narrow(found.cFileName);
        const Picture icon = Upload(device, factory, folder + L"icons\\" + found.cFileName);
        if (icon)
          icons[ThemeSpec::Lower(name.substr(0, name.size() - 4))] = icon;
      } while (static_cast<int>(icons.size()) < maxIcons && FindNextFileW(search, &found));
      FindClose(search);
    }
    factory->Release();
  }
  if (SUCCEEDED(com))
    CoUninitialize();
}

void LoadFontFile(const std::wstring &folder, std::string &file) {
  if (file.empty() || fonts.count(file))
    return;
  std::vector<unsigned char> data;
  if (Read(folder + Wide(file), maxFont, data) && ThemeSpec::LooksLikeFont(data.data(), data.size()))
    fonts[file] = std::move(data);
  else
    LogWarning("Theme font %s is missing or is not a TrueType font", file.c_str());
}

} // namespace

const std::vector<Entry> &List() {
  static std::vector<Entry> list;
  static DWORD read = 0;
  if (read && GetTickCount() - read < 3000)
    return list;
  read = GetTickCount() | 1;
  list.clear();
  WIN32_FIND_DATAW found;
  const HANDLE search = FindFirstFileW((Root() + L"*").c_str(), &found);
  if (search == INVALID_HANDLE_VALUE)
    return list;
  do {
    const std::wstring folder = found.cFileName;
    if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || folder == L"." || folder == L"..")
      continue;
    std::vector<unsigned char> ini;
    if (!Read(Root() + folder + L"\\theme.ini", maxIni, ini))
      continue;
    Entry entry;
    entry.folder = Narrow(folder.c_str());
    entry.name = ThemeSpec::Parse({ini.begin(), ini.end()}, SettingsMgr->language).name;
    if (entry.name.empty())
      entry.name = entry.folder;
    list.push_back(entry);
  } while (FindNextFileW(search, &found));
  FindClose(search);
  std::sort(list.begin(), list.end(), [](const Entry &a, const Entry &b) { return a.name < b.name; });
  return list;
}

// The theme of the settings and its fonts, its folder. Empty for the standard one
static std::wstring ReadTheme() {
  const std::string &name = SettingsMgr->sTheme;
  // only a folder right inside themes
  if (name.empty() || !ThemeSpec::SafeName(name) || name.find_first_of("\\/") != std::string::npos)
    return {};
  const std::wstring folder = Root() + Wide(name) + L"\\";
  std::vector<unsigned char> ini;
  if (!Read(folder + L"theme.ini", maxIni, ini)) {
    LogWarning("Theme %s has no theme.ini, the standard one is used", name.c_str());
    return {};
  }
  current = ThemeSpec::Parse({ini.begin(), ini.end()});
  for (const std::string &error : current.errors)
    LogWarning("Theme %s: can't read %s", name.c_str(), error.c_str());
  LoadFontFile(folder, current.textFont);
  LoadFontFile(folder, current.buttonFont);
  LoadFontFile(folder, current.titleFont);
  LogInfo("Theme %s", name.c_str());
  return folder;
}

void Load(IDirect3DDevice9 *device) {
  Forget();
  std::wstring folder;
  if (previewing) {
    current = preview.values;
    LoadFontFile(folder, current.textFont);
    LoadFontFile(folder, current.buttonFont);
    LoadFontFile(folder, current.titleFont);
  } else
    folder = ReadTheme();
  if (device)
    LoadPictures(device, folder);
}

const ThemeSpec::Theme &Current() { return current; }

const std::vector<unsigned char> *Font(const std::string &file) {
  const auto found = fonts.find(file);
  return found == fonts.end() ? nullptr : &found->second;
}

void DropFonts() { fonts.clear(); }

Picture Logo() { return logo; }

Picture Header() { return header; }

Picture Icon(const char *name) {
  if (icons.empty())
    return Picture();
  const auto found = icons.find(name);
  return found == icons.end() ? Picture() : found->second;
}

void Preview(const ThemeDraft::Draft *draft) {
  previewing = draft != nullptr;
  if (!draft)
    return;
  preview = *draft;
  // the loaded files stay as they are until the reload
  current = preview.values;
}

bool Previewing() { return previewing; }

static bool ReadText(const std::wstring &path, std::string &text) {
  std::vector<unsigned char> data;
  if (!Read(path, maxIni, data))
    return false;
  text.assign(data.begin(), data.end());
  return true;
}

static bool IsFile(const std::wstring &path) {
  const DWORD attributes = GetFileAttributesW(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// names in a folder, files or folders
static std::vector<std::wstring> Names(const std::wstring &pattern, bool folders) {
  std::vector<std::wstring> names;
  WIN32_FIND_DATAW found;
  const HANDLE search = FindFirstFileW(pattern.c_str(), &found);
  if (search == INVALID_HANDLE_VALUE)
    return names;
  do {
    const std::wstring name = found.cFileName;
    if (((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == folders && name != L"." && name != L"..")
      names.push_back(name);
  } while (names.size() < 2000 && FindNextFileW(search, &found));
  FindClose(search);
  return names;
}

ThemeDraft::Draft Open(const std::string &folder) {
  ThemeDraft::Draft draft;
  std::string ini;
  if (folder.empty() || !ThemeSpec::SafeName(folder) || folder.find_first_of("\\/") != std::string::npos)
    return draft;
  const std::wstring at = Root() + Wide(folder) + L"\\";
  if (!ReadText(at + L"theme.ini", ini))
    return draft;
  draft.values = ThemeSpec::Parse(ini);
  draft.values.errors.clear();
  draft.name = draft.values.name.empty() ? folder : draft.values.name;
  draft.localNames = ThemeDraft::LocalNames(ini);
  const std::string prefix = Narrow(at.c_str());
  for (std::string *file : {&draft.values.textFont, &draft.values.buttonFont, &draft.values.titleFont,
                            &draft.values.logo, &draft.values.header})
    if (!file->empty())
      *file = IsFile(at + Wide(*file)) ? prefix + *file : std::string();
  for (const std::wstring &found : Names(at + L"icons\\*.png", false)) {
    const std::string name = Narrow(found.c_str());
    if (static_cast<int>(draft.icons.size()) < maxIcons)
      draft.icons[ThemeSpec::Lower(name.substr(0, name.size() - 4))] = prefix + "icons\\" + name;
  }
  return draft;
}

bool Exists(const std::string &folder) {
  return GetFileAttributesW((Root() + Wide(folder)).c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool Usable(const std::string &path, Asset asset) {
  std::vector<unsigned char> data;
  const std::string extension = ThemeDraft::Extension(path);
  if (asset == Asset::Font)
    return extension == ".ttf" && Read(Wide(path), maxFont, data) &&
           ThemeSpec::LooksLikeFont(data.data(), data.size());
  if (asset == Asset::Icon ? extension != ".png"
                           : extension != ".png" && extension != ".jpg" && extension != ".jpeg" && extension != ".bmp")
    return false;
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IWICImagingFactory *factory = nullptr;
  IWICBitmapDecoder *decoder = nullptr;
  IWICBitmapFrameDecode *frame = nullptr;
  UINT width = 0, height = 0;
  const bool usable =
      Read(Wide(path), maxPicture, data) &&
      SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
      SUCCEEDED(factory->CreateDecoderFromFilename(Wide(path).c_str(), nullptr, GENERIC_READ,
                                                   WICDecodeMetadataCacheOnDemand, &decoder)) &&
      SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) && width && height &&
      width <= maxSide && height <= maxSide;
  if (frame)
    frame->Release();
  if (decoder)
    decoder->Release();
  if (factory)
    factory->Release();
  if (SUCCEEDED(com))
    CoUninitialize();
  return usable;
}

// written beside and moved over, so that a file is never left half done
static bool Write(const std::wstring &path, const void *data, size_t size) {
  const std::wstring temp = path + L".tmp";
  const HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  DWORD written = 0;
  bool done = WriteFile(file, data, static_cast<DWORD>(size), &written, nullptr) && written == size;
  CloseHandle(file);
  done = done && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
  if (!done)
    DeleteFileW(temp.c_str());
  return done;
}

const char *Save(const ThemeDraft::Draft &draft, const std::string &folder) {
  // everything is read before anything is written: a source may be a file of
  // the folder itself
  std::vector<std::pair<std::wstring, std::vector<unsigned char>>> files;
  const auto take = [&files](const std::string &source, const std::string &name, Asset asset) {
    if (source.empty())
      return true;
    std::vector<unsigned char> data;
    if (!Usable(source, asset) || !Read(Wide(source), maxPicture, data))
      return false;
    files.push_back({Wide(name), std::move(data)});
    return true;
  };
  const ThemeSpec::Theme &values = draft.values;
  const std::pair<const char *, const std::string *> fontFiles[] = {
      {"text", &values.textFont}, {"button", &values.buttonFont}, {"title", &values.titleFont}};
  for (const auto &font : fontFiles) {
    if (!take(*font.second, ThemeDraft::FileName(font.first, *font.second), Asset::Font))
      return "te_bad_file";
    // the license of a font goes with it
    const std::string from = font.second->substr(0, font.second->find_last_of("\\/") + 1);
    for (const std::wstring &license : Names(Wide(from) + L"OFL*.txt", false)) {
      std::vector<unsigned char> data;
      if (!from.empty() && Read(Wide(from) + license, maxIni, data))
        files.push_back({license, std::move(data)});
    }
  }
  if (!take(values.logo, ThemeDraft::FileName("logo", values.logo), Asset::Picture) ||
      !take(values.header, ThemeDraft::FileName("header", values.header), Asset::Picture))
    return "te_bad_file";
  for (const auto &icon : draft.icons)
    if (!take(icon.second, "icons\\" + icon.first + ".png", Asset::Icon))
      return "te_bad_file";

  const std::wstring at = Root() + Wide(folder);
  CreateDirectoryW(Root().c_str(), nullptr);
  CreateDirectoryW(at.c_str(), nullptr);
  if (!draft.icons.empty())
    CreateDirectoryW((at + L"\\icons").c_str(), nullptr);
  for (const auto &file : files)
    if (!Write(at + L"\\" + file.first, file.second.data(), file.second.size()))
      return "te_not_saved";
  // the icons that were taken out
  for (const std::wstring &found : Names(at + L"\\icons\\*.png", false)) {
    const std::string name = Narrow(found.c_str());
    if (!draft.icons.count(ThemeSpec::Lower(name.substr(0, name.size() - 4))))
      DeleteFileW((at + L"\\icons\\" + found).c_str());
  }
  // last, the folder is not a theme without it
  const std::string ini = ThemeDraft::Serialize(draft);
  return Write(at + L"\\theme.ini", ini.data(), ini.size()) ? nullptr : "te_not_saved";
}

std::vector<std::string> Files(Asset asset, const std::string &icon) {
  std::vector<std::wstring> folders = {Root()};
  for (const std::wstring &folder : Names(Root() + L"*", true))
    folders.push_back(Root() + folder + L"\\");

  std::vector<std::string> files;
  const auto take = [&files](const std::wstring &folder, const wchar_t *pattern) {
    for (const std::wstring &name : Names(folder + pattern, false))
      files.push_back(Narrow((folder + name).c_str()));
  };
  for (const std::wstring &folder : folders) {
    if (asset == Asset::Font)
      take(folder, L"*.ttf");
    else if (asset == Asset::Picture) {
      take(folder, L"*.png");
      take(folder, L"*.jpg");
    } else
      take(folder + L"icons\\", (Wide(icon) + L".png").c_str());
  }
  wchar_t windows[MAX_PATH];
  if (asset == Asset::Font && GetWindowsDirectoryW(windows, MAX_PATH))
    take(std::wstring(windows) + L"\\Fonts\\", L"*.ttf");
  return files;
}

std::string ShortName(const std::string &path) {
  const std::string root = Narrow(Root().c_str());
  if (path.compare(0, root.size(), root) == 0)
    return path.substr(root.size());
  const size_t slash = path.find_last_of("\\/");
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

} // namespace Themes
