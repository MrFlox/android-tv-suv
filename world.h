#pragma once
#include "game.h"
struct V {
  float x, y, z;
  V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
  V operator*(float k) const { return {x * k, y * k, z * k}; }
};
V rgb(int c) {
  return V{float(c >> 16), float((c >> 8) & 255), float(c & 255)} * (1 / 255.f);
}
struct Vertex {
  V p, c;
};
struct Mesh : std::vector<Vertex> {
  void tri(V a, V b, V c, V col) {
    push_back({a, col});
    push_back({b, col});
    push_back({c, col});
  }
  void quad(V a, V b, V c, V d, V col) {
    tri(a, b, c, col);
    tri(a, c, d, col);
  }
  void pillar(V p, float r, float top, float h, V color, int n = 5) {
    auto ring = [&](int i, float radius, float height) {
      float a = i * 6.283185f / n + .4f;
      return p + V{radius * cosf(a), height, radius * sinf(a)};
    };
    for (int i = 0; i < n; i++) {
      V a = ring(i, r, 0), b = ring(i + 1, r, 0), c = ring(i + 1, top, h),
        d = ring(i, top, h);
      V col = color * (.79f + .25f * cosf((i + .5f) * 6.283185f / n + 1.1f));
      tri(a, b, c, col);
      if (top > 0) {
        tri(a, c, d, col);
        tri(d, c, p + V{0, h, 0}, color * 1.14f);
      }
    }
  }
  void beam(V p, float w, float h, float depth, V c) {
    V x{w, 0, 0}, y{0, h, 0}, z{0, 0, depth};
    p = p + x * (-.5f) + z * (-.5f);
    quad(p, p + x, p + x + y, p + y, c);
    quad(p + z, p + x + z, p + x + y + z, p + y + z, c * .72f);
    quad(p, p + z, p + z + y, p + y, c * .6f);
    quad(p + x, p + x + z, p + x + z + y, p + x + y, c * .85f);
    quad(p + y, p + x + y, p + x + z + y, p + z + y, c * 1.22f);
  }
};
V land(float x, float z) { return {x, ground(x, z), z}; }
V land(Point p) { return land(p.x, p.z); }
Mesh chunkMesh(int cx, int cz, Mesh *grass = nullptr) {
  constexpr int N = Terrain::size;
  int ox = cx * N, oz = cz * N;
  Mesh m;
  m.reserve(4200);
  unsigned state = Terrain::seed(cx, cz) ^ 0x7163af11u;
  auto randf = [&]() {
    return float(Terrain::hash(++state) >> 8) / 16777216.f;
  };
  unsigned grassSeed = state ^ 0x7ad93b5fu;
  auto scatter = [&]() {
    return float(Terrain::hash(++grassSeed) >> 8) / 16777216.f;
  };
  if (grass)
    grass->reserve(10000);
  V grid[N + 1][N + 1];
  for (int i = 0; i <= N; i++)
    for (int j = 0; j <= N; j++)
      grid[i][j] = land(ox + i, oz + j);
  for (int i = 0; i < N; i++)
    for (int j = 0; j < N; j++) {
      int x = ox + i, z = oz + j;
      V a = grid[i][j], b = grid[i + 1][j], c = grid[i + 1][j + 1],
        d = grid[i][j + 1];
      auto biome = Terrain::climate(x + .5f, z + .5f);
      auto tint = [&](V green, V ice, V sand) {
        return green * (1 - biome.snow - biome.sand) + ice * biome.snow +
               sand * biome.sand;
      };
      if (std::min({a.y, b.y, c.y, d.y}) < -1.12f) {
        V p{float(x), -1.12f, float(z)}, u{1, 0, 0}, v{0, 0, 1};
        m.quad(p, p + u, p + u + v, p + v,
               tint(rgb(0x4c9eac), rgb(0x93c6dc), rgb(0x58b8af)) *
                   (.955f + .08f * randf()));
      }
      float path = abs(z) > 26         ? 100.f
                   : z < 0 && z >= -10 ? fabsf(x + .5f)
                                       : fabsf(x + .5f - 1.6f * sinf(z * .28f));
      V col = rgb(a.y < -.8f    ? 0xbeaa7e
                  : path < 1.4f ? 0xab855d
                  : a.y > 2     ? 0x85a54b
                                : 0x65943e);
      col = tint(col, rgb(0xbdd5ea), rgb(0xe4aa62));
      col = col *
            (.95f + .12f * randf() - .78f * (b.y - a.y) + .4f * (d.y - a.y));
      m.tri(a, b, c, col);
      m.tri(a, c, d, col * (.92f + randf() * .12f));
      if (!grass || path < 1.4f || a.y < -.9f ||
          Cottage::inside({a.x, a.z}, 1.2f) || dist({a.x, a.z}, {0, 5}) < 1.6f)
        continue;
      float cover = 1 - biome.snow - biome.sand;
      for (int k = 0; k < 5; k++) {
        if (scatter() > cover * .91f)
          continue;
        // Match the exact diagonal and plane of the two rendered triangles.
        float u = scatter(), v = scatter();
        V p = a * (1 - std::max(u, v)) + c * std::min(u, v) +
              (u > v ? b : d) * fabsf(u - v);
        float angle = scatter() * 6.283185f;
        V axis{cosf(angle), 0, sinf(angle)};
        float h = .25f + .36f * scatter();
        V tip = rgb(scatter() < .12f ? 0xeed56e : 0xa7cd50) *
                (.85f + .2f * scatter());
        for (int blade = -1; blade <= 1; blade++) {
          V root = p + axis * (blade * .09f) + V{0, -.055f, 0};
          V edge = axis * .068f;
          grass->push_back({root + edge, col * .65f});
          grass->push_back({root + edge * (-1), col * .65f});
          grass->push_back(
              {root + axis * (blade * .16f) + V{0, h * (blade ? .78f : 1.f), 0},
               tip});
        }
      }
    }
  Terrain::forest(cx, cz, [&](Tree t, bool) {
    V p = land(t.p);
    auto biome = Terrain::climate(p.x, p.z);
    float h = t.h;
    if (biome.sand > .55f) {
      V green = rgb(0x519064);
      h *= .39f;
      m.pillar(p + V{0, -.18f, 0}, .26f, .19f, h, green, 7);
      for (int side : {-1, 1}) {
        V elbow = p + V{side * .51f, h * (side < 0 ? .29f : .49f), 0};
        m.beam(elbow + V{-side * .22f, 0, 0}, .63f, .19f, .21f, green);
        m.pillar(elbow, .14f, .11f, .27f * h, green);
      }
      m.pillar(p + V{0, h - .19f, 0}, .12f, 0, .17f, rgb(0xff5953));
      return;
    }
    m.pillar(p + V{0, -.28f, 0}, .23f, .12f, h * .65f, rgb(0x654032));
    bool gold = randf() < .14f;
    for (int i = 0; i < 3; i++) {
      m.pillar(p + V{0, h * (.22f + .19f * i), 0}, h * (.25f - .04f * i), 0,
               h * .41f,
               rgb(gold && biome.snow < .4f ? 0xe28a33 : 0x286050) *
                   (.72f + .24f * i));
      if (biome.snow > .4f)
        m.pillar(p + V{0, h * (.31f + .19f * i), 0},
                 h * (.25f - .04f * i) * .84f, 0, h * .36f, rgb(0xd6e8f4));
    }
  });
  for (int i = 0; i < 8; i++) {
    V p = land(ox + N * randf(), oz + N * randf());
    if (fabsf(p.x) < 3 || Cottage::inside({p.x, p.z}, 1.5f))
      continue;
    float r = .13f + randf() * .7f;
    m.pillar(p + V{0, -.2f, 0}, r, r * .61f, r,
             rgb(Terrain::climate(p.x, p.z).sand > .5f ? 0xad5335 : 0x756d68));
  }
  return m;
}
Mesh landmarks() {
  Mesh m;
  // Broken stone gate and suspended amber shard
  for (float x : {-2.f, 2.f}) {
    for (int j = -2; j < 5; j++)
      m.beam({x, j * 1.14f, 12}, j == 0 || j == 4 ? 1.6f : 1.15f, 1.12f, 1.26f,
             rgb(j % 2 ? 0x675960 : 0x79696a));
    m.beam({x, 4.7f, 12}, 1.7f, .12f, 1.36f, rgb(0xfab34c));
    m.pillar({x, 6.45f, 12}, .7f, 0, 1.6f, rgb(0x434056), 4);
  }
  m.beam({0, 5.7f, 12}, 6.6f, .78f, 1.54f, rgb(0x504757));
  m.pillar({0, 3.8f, 12}, 0, .49f, .95f, rgb(0xff9f22), 4);
  m.pillar({0, 4.75f, 12}, .49f, 0, .94f, rgb(0xffdf74), 4);
  for (int i = 0; i < 10; i++) {
    float a = i * .6283f;
    m.pillar(land(.63f * cosf(a), 5 + .63f * sinf(a)), .22f, .16f, .2f,
             rgb(0x574653));
  }
  return m;
}
Mesh objects(const Game &g) {
  Mesh m;
  for (Point l : g.logs) {
    if (dist(l, g.pos) > 20)
      continue;
    V p = land(l) + V{0, .13f, 0};
    for (int j = -1; j <= 1; j++) {
      V q = p + V{0, j == 0 ? .16f : 0, .17f * j};
      m.beam(q, .88f, .16f, .16f, rgb(0x803d1e));
      m.beam(q + V{.45f, 0, 0}, .025f, .16f, .16f, rgb(0xffcc79));
    }
    m.beam(p + V{0, -.02f, 0}, .11f, .36f, .56f, rgb(0xffbf43));
    float y = .87f + .08f * sinf(3 * g.time);
    m.tri(p + V{-.12f, y, 0}, p + V{.12f, y, 0}, p + V{0, y - .15f, 0},
          rgb(0xffe596));
  }
  if (dist(g.pos, g.fire) > 52)
    return m;
  V p = land(g.fire) + V{0, .08f, 0};
  m.beam(p, 1, .21f, .2f, rgb(0x492834));
  m.beam(p, .2f, .21f, 1, rgb(0x492834));
  if (g.fuel > 0)
    for (int i = 0; i < 8; i++) {
      float a = i * .785f + g.time;
      m.pillar(p + V{.25f * cosf(a), .13f, .25f * sinf(a)}, .22f, 0,
               .8f + .38f * sinf(13 * g.time + i),
               rgb(i % 2 ? 0xff6818 : 0xffe862));
    }
  return m;
}
