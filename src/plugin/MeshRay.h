#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

// A segment against the triangles of a mesh, with the holes of its textures.
// Knows nothing of the game, see VisibleShape
namespace MeshRay {

// where a texture is seen, one byte a texel. An empty one is solid all over
struct Mask {
  int width = 0, height = 0;
  std::vector<unsigned char> solid;
};

enum class Texels { Dxt1, Dxt3, Dxt5, Argb8 };

// less than this of 255 is not seen
constexpr int seenAlpha = 90;
// a texture with less than this part of it seen is glass or a glow, not leaves
constexpr float leastSeen = 0.02f;

inline int RowBytes(Texels texels, int width) {
  return texels == Texels::Argb8 ? width * 4 : (width + 3) / 4 * (texels == Texels::Dxt1 ? 8 : 16);
}

inline int Rows(Texels texels, int height) { return texels == Texels::Argb8 ? height : (height + 3) / 4; }

// alpha of the 16 texels of a DXT block
inline void BlockAlpha(Texels texels, const unsigned char *block, int (&alpha)[16]) {
  if (texels == Texels::Dxt1) {
    const int first = block[0] | block[1] << 8, second = block[2] | block[3] << 8;
    for (int i = 0; i < 16; ++i)
      alpha[i] = first <= second && (block[4 + i / 4] >> i % 4 * 2 & 3) == 3 ? 0 : 255;
  } else if (texels == Texels::Dxt3) {
    for (int i = 0; i < 16; ++i)
      alpha[i] = (block[i / 2] >> i % 2 * 4 & 15) * 17;
  } else {
    int levels[8] = {block[0], block[1]};
    const bool eight = levels[0] > levels[1];
    const int steps = eight ? 7 : 5;
    for (int i = 1; i < steps; ++i)
      levels[i + 1] = ((steps - i) * levels[0] + i * levels[1]) / steps;
    if (!eight) {
      levels[6] = 0;
      levels[7] = 255;
    }
    unsigned long long bits = 0;
    for (int i = 0; i < 6; ++i)
      bits |= (unsigned long long)block[2 + i] << i * 8;
    for (int i = 0; i < 16; ++i)
      alpha[i] = levels[bits >> i * 3 & 7];
  }
}

// data has Rows() rows, pitch bytes each
inline Mask MakeMask(Texels texels, int width, int height, const unsigned char *data, int pitch) {
  Mask mask;
  if (width <= 0 || height <= 0 || pitch < RowBytes(texels, width))
    return mask;
  std::vector<unsigned char> seen(width * height);
  if (texels == Texels::Argb8) {
    for (int y = 0; y < height; ++y)
      for (int x = 0; x < width; ++x)
        seen[y * width + x] = data[y * pitch + x * 4 + 3] >= seenAlpha;
  } else {
    const int blockBytes = texels == Texels::Dxt1 ? 8 : 16;
    for (int y = 0; y < height; y += 4)
      for (int x = 0; x < width; x += 4) {
        int alpha[16];
        BlockAlpha(texels, data + y / 4 * pitch + x / 4 * blockBytes, alpha);
        for (int i = 0; i < 16; ++i)
          if (x + i % 4 < width && y + i / 4 < height)
            seen[(y + i / 4) * width + x + i % 4] = alpha[i] >= seenAlpha;
      }
  }
  const auto count = std::count(seen.begin(), seen.end(), (unsigned char)1);
  if (count < leastSeen * seen.size() || count == (int)seen.size())
    return mask;
  mask.width = width;
  mask.height = height;
  // a texel wider, so the gaps between single leaves do not lose the tree
  mask.solid.assign(seen.size(), 0);
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x)
      if (seen[y * width + x])
        for (int dy = -1; dy <= 1; ++dy)
          for (int dx = -1; dx <= 1; ++dx)
            mask.solid[(y + dy + height) % height * width + (x + dx + width) % width] = 1;
  return mask;
}

// the texture repeats
inline bool Solid(const Mask &mask, float u, float v) {
  if (mask.solid.empty() || !std::isfinite(u) || !std::isfinite(v))
    return true;
  const int x = (std::min)((int)((u - std::floor(u)) * mask.width), mask.width - 1);
  const int y = (std::min)((int)((v - std::floor(v)) * mask.height), mask.height - 1);
  return mask.solid[y * mask.width + x] != 0;
}

struct Vertex {
  float at[3], uv[2];
};

struct Block {
  unsigned int first, triangles;
  bool strip;
  // of Mesh::masks, -1 for a solid one
  int mask;
};

struct Part {
  std::vector<Vertex> vertices;
  std::vector<unsigned short> indices;
  std::vector<Block> blocks;
  float low[3], high[3];
};

struct Mesh {
  std::vector<Part> parts;
  std::vector<Mask> masks;
};

inline unsigned int IndexCount(const Block &block) {
  return !block.triangles ? 0 : block.strip ? block.triangles + 2 : block.triangles * 3;
}

// Finds the box of the part; false when something in it is out of range
inline bool Finish(Part &part) {
  for (const Block &block : part.blocks) {
    if (block.triangles > part.indices.size() || block.first > part.indices.size() ||
        IndexCount(block) > part.indices.size() - block.first)
      return false;
    for (unsigned int i = 0; i < IndexCount(block); ++i)
      if (part.indices[block.first + i] >= part.vertices.size())
        return false;
  }
  if (part.vertices.empty())
    return false;
  for (int c = 0; c < 3; ++c)
    part.low[c] = part.high[c] = part.vertices[0].at[c];
  for (const Vertex &vertex : part.vertices)
    for (int c = 0; c < 3; ++c) {
      if (!(std::fabs(vertex.at[c]) < 1e5f))
        return false;
      part.low[c] = (std::min)(part.low[c], vertex.at[c]);
      part.high[c] = (std::max)(part.high[c], vertex.at[c]);
    }
  return true;
}

// a segment in the space of the mesh, way goes to its end
struct Segment {
  float from[3], way[3];
};

// matrix has four rows of three, the last is the offset. False if it is flat
inline bool ToMesh(const float (&m)[12], const float (&from)[3], const float (&to)[3], Segment &out) {
  // the rows of the inverse are cross products over the determinant
  double inverse[3][3];
  for (int r = 0; r < 3; ++r) {
    const float *a = m + (r + 1) % 3 * 3, *b = m + (r + 2) % 3 * 3;
    for (int c = 0; c < 3; ++c)
      inverse[r][c] = (double)a[(c + 1) % 3] * b[(c + 2) % 3] - (double)a[(c + 2) % 3] * b[(c + 1) % 3];
  }
  const double det = m[0] * inverse[0][0] + m[1] * inverse[0][1] + m[2] * inverse[0][2];
  if (!(std::fabs(det) > 1e-12) || !std::isfinite(det))
    return false;
  for (int r = 0; r < 3; ++r) {
    double at = 0, way = 0;
    for (int c = 0; c < 3; ++c) {
      at += ((double)from[c] - m[9 + c]) * inverse[r][c];
      way += ((double)to[c] - from[c]) * inverse[r][c];
    }
    out.from[r] = (float)(at / det);
    out.way[r] = (float)(way / det);
  }
  return true;
}

inline bool CrossesBox(const Segment &line, const float (&low)[3], const float (&high)[3], float reach) {
  float enter = 0.0f, leave = reach;
  for (int c = 0; c < 3; ++c) {
    // a flat part still has some thickness
    const float a = low[c] - 1e-3f - line.from[c], b = high[c] + 1e-3f - line.from[c];
    if (std::fabs(line.way[c]) < 1e-9f) {
      if (a > 0.0f || b < 0.0f)
        return false;
      continue;
    }
    const float x = a / line.way[c], y = b / line.way[c];
    enter = (std::max)(enter, (std::min)(x, y));
    leave = (std::min)(leave, (std::max)(x, y));
  }
  return enter <= leave;
}

// from either side; at is the part of the segment before the triangle
inline bool CrossesTriangle(const Segment &line, const Vertex &a, const Vertex &b, const Vertex &c, float &at,
                            float &u, float &v) {
  float ab[3], ac[3], off[3];
  for (int i = 0; i < 3; ++i) {
    ab[i] = b.at[i] - a.at[i];
    ac[i] = c.at[i] - a.at[i];
    off[i] = line.from[i] - a.at[i];
  }
  const float *d = line.way;
  const float p[3] = {d[1] * ac[2] - d[2] * ac[1], d[2] * ac[0] - d[0] * ac[2], d[0] * ac[1] - d[1] * ac[0]};
  const float det = ab[0] * p[0] + ab[1] * p[1] + ab[2] * p[2];
  if (std::fabs(det) < 1e-12f)
    return false;
  // a little over the edge, so there are no cracks between triangles
  const float edge = 1e-4f;
  u = (off[0] * p[0] + off[1] * p[1] + off[2] * p[2]) / det;
  if (!(u >= -edge && u <= 1.0f + edge))
    return false;
  const float q[3] = {off[1] * ab[2] - off[2] * ab[1], off[2] * ab[0] - off[0] * ab[2],
                      off[0] * ab[1] - off[1] * ab[0]};
  v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
  if (!(v >= -edge && u + v <= 1.0f + edge))
    return false;
  at = (ac[0] * q[0] + ac[1] * q[1] + ac[2] * q[2]) / det;
  return at >= 0.0f;
}

// The nearest triangle before reach (1 is the end of the segment), which is
// then moved there. Every part has passed Finish
inline bool Hit(const Mesh &mesh, const Segment &line, float &reach) {
  bool hit = false;
  for (const Part &part : mesh.parts) {
    if (!CrossesBox(line, part.low, part.high, reach))
      continue;
    for (const Block &block : part.blocks) {
      const Mask *mask = block.mask >= 0 && block.mask < (int)mesh.masks.size() ? &mesh.masks[block.mask] : nullptr;
      const unsigned short *index = part.indices.data() + block.first;
      for (unsigned int i = 0; i < block.triangles; ++i, index += block.strip ? 1 : 3) {
        const Vertex &a = part.vertices[index[0]], &b = part.vertices[index[1]], &c = part.vertices[index[2]];
        float at, u, v;
        if (!CrossesTriangle(line, a, b, c, at, u, v) || at >= reach)
          continue;
        if (mask && !Solid(*mask, a.uv[0] + (b.uv[0] - a.uv[0]) * u + (c.uv[0] - a.uv[0]) * v,
                           a.uv[1] + (b.uv[1] - a.uv[1]) * u + (c.uv[1] - a.uv[1]) * v))
          continue;
        reach = at;
        hit = true;
      }
    }
  }
  return hit;
}

} // namespace MeshRay
