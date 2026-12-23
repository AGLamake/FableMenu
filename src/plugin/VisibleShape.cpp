#include "VisibleShape.h"
#include "MeshRay.h"
#include "../core.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <d3d9.h>
#include <chrono>
#include <map>

namespace VisibleShape {
namespace {

// C3DMeshInfo::IsLoaded, not called, as all of these: the offsets below are
// taken from their code
constexpr unsigned int meshIsLoaded = 0xA23E40;
constexpr unsigned int setObjectTransform = 0xB9CFE0;
constexpr unsigned int renderPrimitive = 0xB9E5B0;
constexpr unsigned int setMaterial = 0xBA9360;
constexpr unsigned int updateAttached = 0xB399A0;

// tables of the engine's primitives
constexpr unsigned int staticMesh = 0x12A425C;
constexpr unsigned int morphedStaticMesh = 0x12A51B4;
constexpr unsigned int attachedMesh = 0x12A1A04;
constexpr unsigned int animatedMesh = 0x12A79B4;
constexpr unsigned int morphedAnimatedMesh = 0x12A7C04;

constexpr int mostMeshes = 32;
constexpr int mostParts = 256;
constexpr int mostBlocks = 1024;
constexpr int mostLods = 4;
constexpr int mostListed = 256;
// texels of the side of a texture kept for its holes
constexpr unsigned int maskSide = 128;
constexpr size_t cacheLimit = 32 * 1024 * 1024;

bool CodeMatches() {
  static int state = 0;
  if (!state) {
    const bool ok = Memory::MemEquals(meshIsLoaded, {0x8B, 0x41, 0x0C, 0x85, 0xC0}) &&
                    Memory::MemEquals(setObjectTransform, {0x56, 0x8B, 0x74, 0x24, 0x08, 0x57, 0x8D, 0x79, 0x70}) &&
                    Memory::MemEquals(renderPrimitive, {0x83, 0xEC, 0x1C, 0x57, 0x8B, 0xFA}) &&
                    Memory::MemEquals(setMaterial, {0x51, 0x57, 0x8B, 0x79, 0x10}) &&
                    Memory::MemEquals(updateAttached, {0x83, 0xEC, 0x60, 0x53, 0x8B, 0xD9});
    if (!ok)
      LogWarning("Visible shape: the code does not match this Fable.exe");
    state = ok ? 1 : -1;
  }
  return state > 0;
}

template <typename T> T At(const void *object, unsigned int offset) {
  return *reinterpret_cast<const T *>(static_cast<const char *>(object) + offset);
}

using Pointer = const char *;

// The game's data is first copied to these without any C++ objects around, a
// fault in it is caught there

struct MeshRef {
  Pointer info, mesh;
  float matrix[12];
};

struct Drawn {
  MeshRef meshes[mostMeshes];
  int count;
  // something is drawn that can't be read
  bool partial;
};

struct PartRef {
  IDirect3DVertexBuffer9 *vertices;
  IDirect3DIndexBuffer9 *indices;
  unsigned int stride, vertexCount, indexCount;
  int firstBlock, blocks;
};

struct BlockRef {
  unsigned int triangles, first;
  bool strip;
  // 0 for a solid one
  unsigned int texture;
};

struct Layout {
  PartRef parts[mostParts];
  BlockRef blocks[mostBlocks];
  int partCount, blockCount;
  bool partial;
};

// the most detailed mesh in memory, none is loaded for this
Pointer LoadedMesh(Pointer info) {
  const Pointer data = At<Pointer>(info, 0xC);
  if (!data)
    return nullptr;
  for (int lod = 0; lod < mostLods && At<int>(info, 0x50 + 4 * lod); ++lod) {
    const Pointer level = At<Pointer>(data, 8 + 4 * lod);
    const Pointer mesh = level ? At<Pointer>(level, 0x1C) : nullptr;
    // one unloaded down to its numbers has no parts
    if (mesh && At<int>(mesh, 0x90) > 0 && At<Pointer>(mesh, 0x94))
      return mesh;
  }
  return nullptr;
}

void AddPrimitive(Pointer primitive, Drawn &out) {
  if (!(At<unsigned char>(primitive, 0x34) & 1))
    return;
  unsigned int table = At<unsigned int>(primitive, 0);
  for (int depth = 0; table == attachedMesh && depth < 4; ++depth) {
    primitive = At<Pointer>(primitive, 0x90);
    if (!primitive)
      return;
    table = At<unsigned int>(primitive, 0);
  }
  if (table == animatedMesh || table == morphedAnimatedMesh) {
    out.partial = true;
    return;
  }
  // effects and lights have no shape
  if (table != staticMesh && table != morphedStaticMesh)
    return;
  const Pointer info = At<Pointer>(primitive, 0x50);
  const Pointer mesh = info ? LoadedMesh(info) : nullptr;
  if (!mesh || out.count == mostMeshes) {
    out.partial = true;
    return;
  }
  MeshRef &ref = out.meshes[out.count++];
  ref.info = info;
  ref.mesh = mesh;
  memcpy(ref.matrix, primitive + 0x70, sizeof(ref.matrix));
}

bool FindDrawn(CThing *thing, Drawn &out) {
  out.count = 0;
  out.partial = false;
  __try {
    const void *appearance = thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW);
    if (!appearance)
      return true;
    const Pointer head = At<Pointer>(appearance, 0x38);
    if (!head)
      return true;
    int left = mostListed;
    for (Pointer node = At<Pointer>(head, 0); node && node != head && left; node = At<Pointer>(node, 0), --left)
      if (const Pointer primitive = At<Pointer>(node, 0x10))
        AddPrimitive(primitive, out);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

unsigned int HoledTexture(Pointer mesh, unsigned int material) {
  const Pointer materials = At<Pointer>(mesh, 0x8C);
  if (!materials || material >= At<unsigned int>(mesh, 0x88))
    return 0;
  const Pointer entry = materials + material * 0x30;
  // transparent or cut out by alpha
  return At<unsigned char>(entry, 0x29) || At<unsigned char>(entry, 0x2A) ? At<unsigned int>(entry, 0x10) : 0;
}

bool AddPart(Pointer mesh, Pointer primitive, Layout &out) {
  if (!At<int>(primitive, 0x58) || !At<int>(primitive, 0x60))
    return true;
  const Pointer vertices = At<Pointer>(primitive, 0x30), indices = At<Pointer>(primitive, 0x34);
  const int blocks = At<int>(primitive, 0x40);
  const Pointer block = At<Pointer>(primitive, 0x44);
  // blocks moved by bones are not where their vertices say
  if (At<int>(primitive, 0x48) > 0 || !vertices || !indices || blocks < 0 || (blocks && !block) ||
      out.partCount == mostParts || blocks > mostBlocks - out.blockCount)
    return false;
  PartRef &part = out.parts[out.partCount];
  part.vertices = At<IDirect3DVertexBuffer9 *>(vertices, 4);
  part.indices = At<IDirect3DIndexBuffer9 *>(indices, 4);
  part.stride = At<unsigned char>(vertices, 0x10);
  // plants are kept many times over to draw a bunch at once, and their only
  // block is the last copy
  const unsigned int copies = (std::max)(At<unsigned int>(primitive, 8), 1u);
  part.vertexCount = At<unsigned int>(primitive, 0x58);
  part.indexCount = At<unsigned int>(primitive, 0x60);
  if (copies > 256 || part.vertexCount > 0x10000 || part.indexCount > 0x100000)
    return false;
  part.vertexCount *= copies;
  part.indexCount *= copies;
  if (!part.vertices || !part.indices || (part.stride != 32 && part.stride != 36 && part.stride != 48))
    return false;
  part.firstBlock = out.blockCount;
  for (int i = 0; i < blocks; ++i) {
    const Pointer from = block + i * 0x20;
    // the game does not draw the degenerate ones
    if (At<unsigned char>(from, 9))
      continue;
    BlockRef &to = out.blocks[out.blockCount++];
    to.triangles = At<unsigned int>(from, 0);
    to.first = At<unsigned int>(from, 4);
    to.strip = At<unsigned char>(from, 8) != 0;
    to.texture = HoledTexture(mesh, At<unsigned int>(from, 0x1C));
  }
  part.blocks = out.blockCount - part.firstBlock;
  ++out.partCount;
  return true;
}

bool FindParts(Pointer mesh, Layout &out) {
  out.partCount = out.blockCount = 0;
  out.partial = false;
  __try {
    const int count = At<int>(mesh, 0x90);
    const Pointer primitives = At<Pointer>(mesh, 0x94);
    if (!primitives)
      return false;
    for (int i = 0; i < count; ++i) {
      if (AddPart(mesh, primitives + i * 0xA0, out))
        continue;
      out.partial = true;
      if (out.partCount == mostParts)
        break;
    }
    return out.partCount > 0;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

// what the pool is of can be read back without waiting for the card
bool Readable(D3DPOOL pool) { return pool == D3DPOOL_MANAGED || pool == D3DPOOL_SYSTEMMEM; }

bool BufferSizes(const PartRef &part, unsigned int &vertices, unsigned int &indices) {
  __try {
    D3DVERTEXBUFFER_DESC vertexDesc = {};
    D3DINDEXBUFFER_DESC indexDesc = {};
    if (FAILED(part.vertices->GetDesc(&vertexDesc)) || FAILED(part.indices->GetDesc(&indexDesc)) ||
        !Readable(vertexDesc.Pool) || !Readable(indexDesc.Pool) || indexDesc.Format != D3DFMT_INDEX16)
      return false;
    vertices = vertexDesc.Size;
    indices = indexDesc.Size;
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

template <typename Buffer> bool CopyBuffer(Buffer *buffer, void *to, unsigned int size) {
  __try {
    void *data = nullptr;
    if (FAILED(buffer->Lock(0, size, &data, D3DLOCK_READONLY)))
      return false;
    __try {
      memcpy(to, data, size);
    } __finally {
      buffer->Unlock();
    }
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

// nullptr while the texture is not in memory
IDirect3DTexture9 *LoadedTexture(Pointer info, unsigned int id) {
  __try {
    const Pointer bank = At<Pointer>(info, 4);
    const Pointer textures = bank ? At<Pointer>(bank, 0x3D4) : nullptr;
    const Pointer entries = textures ? At<Pointer>(textures, 0x1E0) : nullptr;
    if (!entries || id >= (At<unsigned int>(textures, 0x1E4) - reinterpret_cast<unsigned int>(entries)) / 0x2C)
      return nullptr;
    Pointer at = At<Pointer>(entries + id * 0x2C, 0x28);
    for (unsigned int offset : {0x8u, 0x1Cu, 0x8u, 0x0u}) {
      if (!at)
        return nullptr;
      at = At<Pointer>(at, offset);
    }
    return reinterpret_cast<IDirect3DTexture9 *>(const_cast<char *>(at));
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

struct Texture {
  MeshRay::Texels texels;
  unsigned int level;
  int width, height;
};

// the biggest level that is small enough
bool Describe(IDirect3DTexture9 *texture, Texture &out) {
  __try {
    D3DSURFACE_DESC desc = {};
    const unsigned int levels = texture->GetLevelCount();
    for (out.level = 0;; ++out.level) {
      if (FAILED(texture->GetLevelDesc(out.level, &desc)))
        return false;
      if ((desc.Width <= maskSide && desc.Height <= maskSide) || out.level + 1 >= levels)
        break;
    }
    if (!Readable(desc.Pool) || desc.Width > 2048 || desc.Height > 2048)
      return false;
    out.width = desc.Width;
    out.height = desc.Height;
    switch ((unsigned int)desc.Format) {
    case D3DFMT_DXT1:
      out.texels = MeshRay::Texels::Dxt1;
      return true;
    case D3DFMT_DXT3:
      out.texels = MeshRay::Texels::Dxt3;
      return true;
    case D3DFMT_DXT5:
      out.texels = MeshRay::Texels::Dxt5;
      return true;
    case D3DFMT_A8R8G8B8:
      out.texels = MeshRay::Texels::Argb8;
      return true;
    }
    return false;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool CopyTexels(IDirect3DTexture9 *texture, const Texture &from, unsigned char *to) {
  const int row = MeshRay::RowBytes(from.texels, from.width), rows = MeshRay::Rows(from.texels, from.height);
  __try {
    D3DLOCKED_RECT locked = {};
    if (FAILED(texture->LockRect(from.level, &locked, nullptr, D3DLOCK_READONLY)))
      return false;
    __try {
      for (int y = 0; y < rows; ++y)
        memcpy(to + y * row, static_cast<const char *>(locked.pBits) + y * locked.Pitch, row);
    } __finally {
      texture->UnlockRect(from.level);
    }
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

MeshRay::Mask ReadMask(IDirect3DTexture9 *texture) {
  Texture desc;
  if (!Describe(texture, desc))
    return {};
  const int row = MeshRay::RowBytes(desc.texels, desc.width);
  std::vector<unsigned char> texels(row * MeshRay::Rows(desc.texels, desc.height));
  if (!CopyTexels(texture, desc, texels.data()))
    return {};
  return MeshRay::MakeMask(desc.texels, desc.width, desc.height, texels.data(), row);
}

bool ReadPart(const PartRef &ref, MeshRay::Part &part) {
  unsigned int vertexBytes = 0, indexBytes = 0;
  if (!BufferSizes(ref, vertexBytes, indexBytes) || ref.vertexCount > vertexBytes / ref.stride ||
      ref.indexCount > indexBytes / 2 || !ref.vertexCount || !ref.indexCount)
    return false;
  std::vector<unsigned char> raw(ref.vertexCount * ref.stride);
  part.indices.resize(ref.indexCount);
  if (!CopyBuffer(ref.vertices, raw.data(), (unsigned int)raw.size()) ||
      !CopyBuffer(ref.indices, part.indices.data(), ref.indexCount * 2))
    return false;
  part.vertices.resize(ref.vertexCount);
  for (unsigned int i = 0; i < ref.vertexCount; ++i) {
    const unsigned char *from = raw.data() + i * ref.stride;
    memcpy(part.vertices[i].at, from, sizeof(part.vertices[i].at));
    memcpy(part.vertices[i].uv, from + 24, sizeof(part.vertices[i].uv));
  }
  return true;
}

struct Cached {
  MeshRay::Mesh mesh;
  // of the masks not read yet, else 0
  std::vector<unsigned int> textures;
  bool partial = false;
  size_t bytes = 0;
};

// the game may put another mesh at the same place, so its buffers count too
using Key = std::vector<unsigned int>;

std::map<Key, Cached> cache;
size_t cacheBytes = 0;

Key KeyOf(const MeshRef &ref, const Layout &layout) {
  Key key = {reinterpret_cast<unsigned int>(ref.info), reinterpret_cast<unsigned int>(ref.mesh)};
  for (int i = 0; i < layout.partCount; ++i) {
    const PartRef &part = layout.parts[i];
    for (unsigned int value : {reinterpret_cast<unsigned int>(part.vertices),
                               reinterpret_cast<unsigned int>(part.indices), part.vertexCount, part.indexCount})
      key.push_back(value);
  }
  return key;
}

Cached ReadMesh(const Layout &layout) {
  const auto started = std::chrono::steady_clock::now();
  Cached result;
  result.partial = layout.partial;
  size_t triangles = 0;
  for (int i = 0; i < layout.partCount; ++i) {
    const PartRef &ref = layout.parts[i];
    MeshRay::Part part = {};
    for (int b = 0; b < ref.blocks; ++b) {
      const BlockRef &from = layout.blocks[ref.firstBlock + b];
      int mask = -1;
      if (from.texture) {
        const auto known = std::find(result.textures.begin(), result.textures.end(), from.texture);
        mask = (int)(known - result.textures.begin());
        if (known == result.textures.end())
          result.textures.push_back(from.texture);
      }
      part.blocks.push_back({from.first, from.triangles, from.strip, mask});
    }
    // nothing of it is drawn
    if (part.blocks.empty())
      continue;
    if (!ReadPart(ref, part) || !MeshRay::Finish(part)) {
      result.partial = true;
      continue;
    }
    for (const MeshRay::Block &block : part.blocks)
      triangles += block.triangles;
    result.bytes += part.vertices.size() * sizeof(MeshRay::Vertex) + part.indices.size() * 2;
    result.mesh.parts.push_back(std::move(part));
  }
  result.mesh.masks.resize(result.textures.size());
  LogDebug("Visible shape: read %d of %d parts, %d triangles, %d textures with holes, %.2f ms",
           (int)result.mesh.parts.size(), layout.partCount, (int)triangles, (int)result.textures.size(),
           std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
  return result;
}

const Cached *Read(const MeshRef &ref) {
  static Layout layout;
  if (!FindParts(ref.mesh, layout))
    return nullptr;
  const Key key = KeyOf(ref, layout);
  auto found = cache.find(key);
  if (found == cache.end()) {
    Cached made = ReadMesh(layout);
    if (cacheBytes + made.bytes > cacheLimit) {
      cache.clear();
      cacheBytes = 0;
    }
    cacheBytes += made.bytes;
    found = cache.emplace(key, std::move(made)).first;
  }
  Cached &cached = found->second;
  for (size_t i = 0; i < cached.textures.size(); ++i) {
    if (!cached.textures[i])
      continue;
    // solid until the game loads the texture
    if (IDirect3DTexture9 *texture = LoadedTexture(ref.info, cached.textures[i])) {
      cached.mesh.masks[i] = ReadMask(texture);
      cached.textures[i] = 0;
    }
  }
  return &cached;
}

} // namespace

Result Test(CThing *thing, const float (&from)[3], const float (&to)[3], float (&point)[3]) {
  static Drawn drawn;
  if (!CodeMatches() || !FindDrawn(thing, drawn) || !drawn.count)
    return Result::Unknown;
  bool partial = drawn.partial, hit = false;
  float reach = 1.0f;
  for (int i = 0; i < drawn.count; ++i) {
    const Cached *cached = Read(drawn.meshes[i]);
    MeshRay::Segment line;
    if (!cached || !MeshRay::ToMesh(drawn.meshes[i].matrix, from, to, line)) {
      partial = true;
      continue;
    }
    partial |= cached->partial;
    hit |= MeshRay::Hit(cached->mesh, line, reach);
  }
  if (!hit)
    return partial ? Result::Unknown : Result::Miss;
  for (int i = 0; i < 3; ++i)
    point[i] = from[i] + (to[i] - from[i]) * reach;
  return Result::Hit;
}

} // namespace VisibleShape
