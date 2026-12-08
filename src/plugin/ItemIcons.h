#pragma once

// Inventory icons of items, taken from the game's own graphic bank. Only for
// the menu drawing: a texture stays valid until EndFrame, which runs after
// ImGui has rendered.
namespace ItemIcons {

struct Icon {
  void *texture = nullptr; // IDirect3DTexture9*
  float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
};

// Icon of an object definition (global index), false if it has none
bool Get(int objectDef, Icon &icon);

void EndFrame();

// UVs of a section of a texture page; a zero size means the whole texture
inline void SectionUV(unsigned x, unsigned y, unsigned width, unsigned height,
                      unsigned textureWidth, unsigned textureHeight,
                      Icon &icon) {
  if (!width || !height || !textureWidth || !textureHeight) {
    icon.u0 = icon.v0 = 0;
    icon.u1 = icon.v1 = 1;
    return;
  }
  icon.u0 = float(x) / textureWidth;
  icon.v0 = float(y) / textureHeight;
  icon.u1 = float(x + width) / textureWidth;
  icon.v1 = float(y + height) / textureHeight;
}

} // namespace ItemIcons
