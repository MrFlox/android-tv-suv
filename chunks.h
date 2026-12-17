#pragma once
#include "world.h"
#ifdef _WIN32
#include "desktop.h"
#else
#include <GLES2/gl2.h>
#endif

struct StaticMesh {
  struct LitVertex {
    Vertex v;
    V normal;
  };
  GLuint buffer = 0;
  int count = 0;
  void upload(const Mesh &m, bool blades = false) {
    std::vector<LitVertex> data;
    data.reserve(m.size());
    for (size_t i = 0; i < m.size(); i += 3) {
      // In grass mode normal.x stores blade height only at the tip.
      if (blades) {
        data.push_back({m[i], {0, 1, 0}});
        data.push_back({m[i + 1], {0, 1, 0}});
        data.push_back({m[i + 2], {m[i + 2].p.y - m[i].p.y, 1, 0}});
        continue;
      }
      V u = m[i + 1].p + m[i].p * (-1), v = m[i + 2].p + m[i].p * (-1);
      V n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
      float length = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
      if (length > 0)
        n = n * ((n.y < 0 ? -1.f : 1.f) / length);
      for (int k = 0; k < 3; k++)
        data.push_back({m[i + k], n});
    }
    if (!buffer)
      glGenBuffers(1, &buffer);
    count = data.size();
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(LitVertex), data.data(),
                 GL_STATIC_DRAW);
  }
  void draw() const {
    if (!count)
      return;
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LitVertex), nullptr);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LitVertex),
                          (void *)sizeof(V));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(LitVertex),
                          (void *)sizeof(Vertex));
    glDrawArrays(GL_TRIANGLES, 0, count);
  }
};

// Ring of VBOs. The outer strip is at least 64 m away when it is replaced.
// Populate it nearest first, with one upload per frame during travel.
struct ChunkCache {
  static constexpr int radius = 4, side = 2 * radius + 1;
  struct Slot {
    Terrain::Cell cell{};
    StaticMesh mesh, grass;
    bool nearGrass = false;
    void load(int x, int z) {
      Mesh blades;
      mesh.upload(chunkMesh(x, z, &blades));
      grass.upload(blades, true);
      cell = {x, z};
    }
  };
  std::array<Slot, side * side> slots{};
  unsigned uploads = 0;
  int visible = 0;
  static int wrap(int x) { return (x % side + side) % side; }
  Slot &slot(int x, int z) { return slots[wrap(x) * side + wrap(z)]; }
  void draw(const Game &g) {
    auto [cx, cz] = Terrain::cell(g.pos);
    float sn = sinf(g.yaw), cs = cosf(g.yaw);
    float best = 1e9f;
    Terrain::Cell next{};
    visible = 0;
    for (int x = cx - radius; x <= cx + radius; x++)
      for (int z = cz - radius; z <= cz + radius; z++) {
        float dx = (x + .5f) * Terrain::size - g.pos.x,
              dz = (z + .5f) * Terrain::size - g.pos.z;
        float dd = dx * dx + dz * dz;
        Slot &s = slot(x, z);
        s.nearGrass = false;
        if (!s.mesh.buffer || s.cell != Terrain::Cell{x, z}) {
          if (dd > 70 * 70) {
            if (dd < best) {
              best = dd;
              next = {x, z};
            }
            continue;
          }
          // Synchronous only for initial load or a discontinuous respawn.
          s.load(x, z);
          ++uploads;
        }
        if (dd > 69 * 69)
          continue;
        float depth = dx * sn + dz * cs;
        float lateral = fabsf(dx * cs - dz * sn);
        if (fabsf(g.pitch) < .64f &&
            (depth < -22 || lateral > 1.08f * depth + 32))
          continue;
        s.mesh.draw();
        s.nearGrass = dd < 34 * 34;
        ++visible;
      }
    if (best < 1e9f) {
      auto &s = slot(next.first, next.second);
      s.load(next.first, next.second);
      ++uploads;
    }
  }
  void drawGrass() const {
    for (auto &s : slots)
      if (s.nearGrass)
        s.grass.draw();
  }
};
