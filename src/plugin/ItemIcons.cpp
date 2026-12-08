#include "ItemIcons.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <d3d9.h>
#include <unordered_map>
#include <vector>

namespace ItemIcons {
namespace {

// CEngineGraphic, 14 bytes in the game
struct EngineGraphic {
  unsigned long bankIndex;
  float animStep;
  float renderSizeX;
  bool additiveAlpha;
  unsigned char type;
  char pad[2];
};

// CGraphicFrameData
struct FrameData {
  unsigned long references;
  void *data;
  void **texture; // CCountedPointer<CTexture>: CTexture starts with its IDirect3DTexture9*
  void *counter;
  unsigned short x, y, width, height;
};

struct GraphicFrame {
  FrameData *data;
};

// CTCInventoryItem::GetEngineGraphic(long), static __fastcall with the result first
using GetEngineGraphicFn = EngineGraphic *(__fastcall *)(EngineGraphic *, int);
// CGraphicInfo::GetFrame(CGraphicFrame&, frame, mipmap, flags)
using GetFrameFn = bool(__fastcall *)(void *, void *, GraphicFrame *, unsigned long,
                                      unsigned long, unsigned long);
// CGraphicFrame::operator=, used to let a frame go
using AssignFrameFn = GraphicFrame *(__fastcall *)(GraphicFrame *, void *, const GraphicFrame *);

const auto getEngineGraphic = reinterpret_cast<GetEngineGraphicFn>(0x5D96A0);
const auto getFrame = reinterpret_cast<GetFrameFn>(0x9FF8D0);
const auto assignFrame = reinterpret_cast<AssignFrameFn>(0x41C0E0);

// CPlayerGui singleton, its graphic bank is at +0x14
constexpr uintptr_t playerGui = 0x13B8790;
// CGraphicDataBank: vector of CGraphicInfo, 0x2c bytes each
constexpr size_t graphicListBegin = 0x1E0;
constexpr size_t graphicListEnd = 0x1E4;
constexpr size_t graphicInfoSize = 0x2C;
constexpr size_t graphicInfoFrames = 0x28;
// the game's 2D draw asks for frames the same way
constexpr unsigned long frameFlags = 0x11;

std::vector<GraphicFrame> held;
std::unordered_map<int, unsigned long> bankIndexes;
int state = 0; // 0 unknown, 1 ready, -1 off

bool Ready() {
  if (state)
    return state > 0;
  const bool ok =
      Memory::MemEquals(0x5D96A0, {0x56, 0x8b, 0xf1, 0x8b, 0xca, 0xe8}) &&
      Memory::MemEquals(0x9FF8D0, {0x8b, 0x51, 0x28, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x14, 0xc1, 0xe6}) &&
      Memory::MemEquals(0x41C0E0, {0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x37, 0x85, 0xf6}) &&
      // Draw2DScaledGraphic reading the graphic list of a bank
      Memory::MemEquals(0x9DD291, {0x8b, 0x96, 0xe0, 0x01, 0, 0, 0x8b, 0x8e, 0xe4, 0x01, 0, 0});
  if (!ok)
    LogWarning("Item icons: graphic code does not match this Fable.exe");
  state = ok ? 1 : -1;
  return ok;
}

void Release(GraphicFrame &frame) {
  if (!frame.data)
    return;
  const GraphicFrame empty = {};
  assignFrame(&frame, nullptr, &empty);
}

unsigned long BankIndex(int objectDef) {
  auto it = bankIndexes.find(objectDef);
  if (it != bankIndexes.end())
    return it->second;
  EngineGraphic graphic = {};
  getEngineGraphic(&graphic, objectDef);
  bankIndexes[objectDef] = graphic.bankIndex;
  return graphic.bankIndex;
}

bool Lookup(int objectDef, Icon &icon) {
  const unsigned long index = BankIndex(objectDef);
  if (!index)
    return false;

  char *gui = *reinterpret_cast<char **>(playerGui);
  char *bank = gui ? *reinterpret_cast<char **>(gui + 0x14) : nullptr;
  if (!bank)
    return false;
  char *begin = *reinterpret_cast<char **>(bank + graphicListBegin);
  char *end = *reinterpret_cast<char **>(bank + graphicListEnd);
  if (!begin || end <= begin || index >= size_t(end - begin) / graphicInfoSize)
    return false;
  char *info = begin + index * graphicInfoSize;
  if (!*reinterpret_cast<void **>(info + graphicInfoFrames))
    return false;

  GraphicFrame frame = {};
  const bool got = getFrame(info, nullptr, &frame, 0, 0, frameFlags);
  // kept until ImGui has drawn, so the texture is not unloaded meanwhile
  if (frame.data)
    held.push_back(frame);
  if (!got || !frame.data || !frame.data->texture || !*frame.data->texture)
    return false;

  auto *texture = static_cast<IDirect3DTexture9 *>(*frame.data->texture);
  D3DSURFACE_DESC desc = {};
  if (FAILED(texture->GetLevelDesc(0, &desc)))
    return false;
  icon.texture = texture;
  SectionUV(frame.data->x, frame.data->y, frame.data->width, frame.data->height,
            desc.Width, desc.Height, icon);
  return true;
}

} // namespace

bool Get(int objectDef, Icon &icon) {
  if (objectDef <= 0 || !Ready())
    return false;
  __try {
    return Lookup(objectDef, icon);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    state = -1;
    LogWarning("Item icons turned off after a fault");
    return false;
  }
}

void EndFrame() {
  if (held.empty())
    return;
  __try {
    for (auto &frame : held)
      Release(frame);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    state = -1;
  }
  held.clear();
}

} // namespace ItemIcons
