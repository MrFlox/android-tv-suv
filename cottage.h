#pragma once
#include "world.h"

namespace Cottage {
constexpr float pi = 3.14159265f;
constexpr int oak = 0x663827, trim = 0x412432, plaster = 0xe6b579;
inline V local(float x, float y, float depth = 0) {
  return {x, base + y, front - depth};
}

inline void ring(Mesh &m, V center, float radius, float width, int color) {
  auto edge = [&](float a, float r) {
    return center + V{cosf(a) * r, sinf(a) * r, 0};
  };
  for (int i = 0; i < 32; i++) {
    float a = i * pi / 16, b = (i + 1) * pi / 16;
    m.quad(edge(a, radius), edge(b, radius), edge(b, radius + width),
           edge(a, radius + width), rgb(color) * (.97f + .11f * sinf(i * 4)));
  }
}

inline void build(Mesh &m) {
  // Timber shell and floorboards.
  m.beam(local(0, -.2f, 6), 8.2f, 3.55f, .22f, rgb(plaster));
  for (int i = 0; i < 16; i++)
    m.beam(local(i * .5f - 3.75f, -.1f, 3), .495f, .14f, 6,
           rgb(i % 2 ? 0xa35e34 : 0x925332));
  for (float s : {-1.f, 1.f}) {
    m.beam(local(s * 4, -.2f, 3), .22f, 3.55f, 6, rgb(plaster));
    for (int j = 0; j <= 3; j++)
      m.beam(local(s * 3.93f, 0, j * 2), .34f, 3.4f, .3f, rgb(oak));
    for (int i = 0; i < 7; i++)
      m.beam(local(s * (1.59f + i * .36f), -.08f), .358f, 3.4f, .18f,
             rgb(i % 2 ? plaster : 0xd9a469));
  }
  for (int i = 0; i <= 3; i++)
    m.beam(local(0, 3.03f, 2 * i), 8.35f, .31f, .33f, rgb(oak));
  m.quad(local(-4, 3.27f), local(4, 3.27f), local(4, 3.27f, 6),
         local(-4, 3.27f, 6), rgb(0x935531));
  // Turf-covered barrel roof with a wooden fascia.
  for (int i = 0; i < 24; i++) {
    auto roof = [](int j, float y, float z) {
      float a = pi * j / 24;
      return local(4.65f * cosf(a), 2.85f + 1.24f * sinf(a) + y, z);
    };
    m.quad(roof(i, 0, -.62f), roof(i + 1, 0, -.62f), roof(i + 1, 0, 6.6f),
           roof(i, 0, 6.6f), rgb(i % 3 ? 0x799533 : 0x91ac3b));
    for (float z : {-.62f, 6.6f}) {
      m.quad(roof(i, 0, z), roof(i + 1, 0, z), roof(i + 1, -.28f, z),
             roof(i, -.28f, z), rgb(i % 3 ? 0x658130 : 0x7d9438));
      m.quad(roof(i, -.28f, z), roof(i + 1, -.28f, z), roof(i + 1, -.51f, z),
             roof(i, -.51f, z), rgb(oak));
      m.tri(roof(i, -.51f, z), roof(i + 1, -.51f, z), local(0, 2.38f, z),
            rgb(0x854328));
    }
    m.quad(roof(i, -.51f, -.62f), roof(i + 1, -.51f, -.62f),
           roof(i + 1, -.51f, 6.6f), roof(i, -.51f, 6.6f), rgb(oak));
  }
  // Fill the facade above and below the circular opening.
  for (int i = 0; i < 40; i++) {
    float x = (i - 20) * .071f, u = (i - 19) * .071f;
    auto arc = [](float v) {
      return sqrtf(std::max(0.f, 1.31f * 1.31f - v * v));
    };
    for (float s : {1.f, -1.f}) {
      float a = 1.28f + s * arc(x), b = 1.28f + s * arc(u),
            y = s > 0 ? 3.3f : 0;
      m.quad(local(x, a), local(u, b), local(u, y), local(x, y), rgb(plaster));
    }
  }
  for (float z : {-.124f, .13f}) {
    ring(m, local(0, 1.28f, z), 1.25f, .235f, oak);
    ring(m, local(0, 1.28f, z - .005f), 1.42f, .035f, 0xf1ad48);
  }
  for (float s : {-1.f, 1.f}) {
    for (float side : {1.f, -1.f}) {
      V c = local(s * 2.7f, 1.53f, side * .12f);
      ring(m, c, 0, .587f, 0xffdb63);
      ring(m, c, .585f, .115f, oak);
      m.beam(c + V{0, -.6f, 0}, .073f, 1.2f, .055f, rgb(oak));
      m.beam(c + V{0, -.04f, 0}, 1.2f, .08f, .055f, rgb(oak));
    }
    m.beam(local(s * 2.7f, .73f, -.21f), 1.6f, .17f, .5f, rgb(oak));
    for (int j = -3; j <= 3; j++) {
      V p = local(s * 2.7f + j * .19f, .89f, -.32f);
      m.pillar(p, .15f, .1f, .14f, rgb(0x52762a));
      m.pillar(p + V{0, .11f, 0}, .085f, .06f, .09f,
               rgb(j % 2 ? 0xff8222 : 0xffe6a5));
    }
    // Low benches against the side walls.
    m.beam(local(s * 3.42f, .08f, 3.4f), .7f, .45f, 3, rgb(oak));
    m.beam(local(s * 3.42f, .53f, 3.4f), .71f, .14f, 3, rgb(0x7a3032));
  }
  // Hearth, lintel and chimney.
  m.beam(local(0, 0, 5.84f), 2.7f, 3.2f, .2f, rgb(trim));
  for (int j = 0; j < 13; j++) {
    int stone = j % 2 ? 0x806860 : 0x735953;
    if (j < 4)
      for (float s : {-1.f, 1.f})
        m.beam(local(s * 1.04f, .42f * j, 5.44f), .54f, .41f, 1.1f, rgb(stone));
    else
      m.beam(local(0, .42f * j, 5.44f), j == 4 ? 2.75f : 1.55f, .41f, 1.12f,
             rgb(stone));
  }
  m.beam(local(0, 5.45f, 5.44f), 1.88f, .21f, 1.44f, rgb(trim));
  m.beam(local(0, 2.09f, 5.25f), 3.18f, .18f, 1.3f, rgb(oak));
  m.beam(local(0, 0, 5.2f), 2.8f, .25f, 1.44f, rgb(0x52434a));
  m.beam(local(0, .25f, 5.1f), 1.39f, .21f, .54f, rgb(0x4c2117));
  for (int j = 0; j < 5; j++)
    m.beam(local(0, .05f + j * .001f, 2.6f), 3.7f - j * .25f, .01f,
           2.7f - j * .25f, rgb(j % 2 ? 0xe2a049 : 0x952f24));
}

inline void animate(Mesh &m, const Game &g) {
  if (dist(g.pos, {0, front}) > 34)
    return;
  size_t first = m.size();
  for (int i = 0; i < 18; i++) {
    float x = (i - 9) * .14f, u = x + .14f;
    auto y = [](float v) {
      return sqrtf(std::max(0.f, 1.26f * 1.26f - v * v));
    };
    m.quad(local(x, 1.28f - y(x)), local(u, 1.28f - y(u)),
           local(u, 1.28f + y(u)), local(x, 1.28f + y(x)),
           rgb(i % 2 ? 0x276d49 : 0x317e53));
    m.quad(local(x, 1.28f - y(x), -.004f),
           local(x + .009f, 1.28f - y(x), -.004f),
           local(x + .009f, 1.28f + y(x), -.004f),
           local(x, 1.28f + y(x), -.004f), rgb(0x15382b));
  }
  for (float s : {-1.f, 1.f}) {
    ring(m, local(0, 1.28f, s * .035f), 1.13f, .073f, 0x263933);
    ring(m, local(0, 1.28f, s * .05f), 0, .19f, 0x9e5622);
    m.pillar(local(0, 1.17f, s * .128f), .128f, .105f, .226f, rgb(0xffbf47), 8);
  }
  float angle = g.door * 1.57f;
  for (size_t i = first; i < m.size(); i++) {
    V &p = m[i].p;
    float x = p.x - 1.26f, z = p.z - front;
    p.x = 1.26f + x * cosf(angle) - z * sinf(angle);
    p.z = front + x * sinf(angle) + z * cosf(angle);
  }
  for (int i = 0; i < 9; i++) {
    float a = i * 2.4f + g.time * .83f;
    m.pillar(local(.47f * cosf(a), .42f, 5.13f + .23f * sinf(a)), .24f, 0,
             .79f + .37f * sinf(9 * g.time + i),
             rgb(i % 2 ? 0xff5d14 : 0xffda49));
  }
  for (int i = 0; i < 6; i++) {
    float age = fmodf(g.time + i * .6f, 3.6f);
    m.pillar(local(age * .5f, 5.7f + age, 5.44f), .15f + age * .061f, .2f, .34f,
             rgb(0xb4a69e));
  }
}
} // namespace Cottage
