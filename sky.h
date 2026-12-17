#pragma once
#include "weather.h"
#include "world.h"

inline V blend(V a, V b, float t) { return a * (1 - t) + b * t; }
inline float ramp(float lo, float hi, float t) {
  float u = std::clamp((t - lo) / (hi - lo), 0.f, 1.f);
  return u * u * (3 - 2 * u);
}
struct Sky {
  V fog, top, ambient, direct, light;
  float night, altitude, azimuth;
  bool moon;
  float cover;
  explicit Sky(const Game &g, const Weather &w) {
    constexpr float pi = 3.14159265f;
    float phase = g.solarTime / Game::cycleSeconds;
    moon = phase >= .5f;
    float arc = phase * 2 - (moon ? 1 : 0);
    float elevation = sinf(phase * 2 * pi);
    float day = ramp(.02f, .75f, elevation);
    night = 1 - ramp(-.55f, .08f, elevation);
    auto palette = [&](int sunset, int noon, int midnight) {
      return blend(blend(rgb(sunset), rgb(noon), day), rgb(midnight), night);
    };
    fog = palette(0xf49765, 0xffddb5, 0x405882);
    top = palette(0x533961, 0x428bc0, 0x070e2c);
    ambient = palette(0xb17066, 0xe2dfd5, 0x394977);
    direct = palette(0xff924a, 0xffe6bc, 0x85bbff) * (.42f * fabsf(elevation));
    auto biome = Terrain::climate(g.pos.x, g.pos.z);
    fog = blend(fog, rgb(0xb8deff), biome.snow * .72f * day);
    fog = blend(fog, rgb(0xffbd79), biome.sand * .65f * day);
    cover = w.cloud;
    V pulse = rgb(0x9cb6e9) * w.flash;
    fog = blend(fog, blend(rgb(0x8698a6), rgb(0x303d58), night), cover) +
          pulse * .62f;
    top = blend(top, blend(rgb(0x364459), rgb(0x10182a), night), cover) +
          pulse * .68f;
    ambient =
        blend(ambient, blend(rgb(0x929eac), rgb(0x374460), night), cover) +
        pulse * .85f;
    direct = direct * (1 - cover);
    altitude = .42f * sinf(pi * arc);
    azimuth = (arc - .5f) * 2.5f;
    light = {sinf(azimuth) * cosf(altitude), sinf(altitude),
             cosf(azimuth) * cosf(altitude)};
  }
  Mesh mesh(const Game &g) const {
    Mesh m;
    m.reserve(3800);
    float cp = cosf(g.pitch), sp = sinf(g.pitch);
    auto project = [&](float angle, float height) {
      float a = angle - g.yaw;
      float z = cosf(a) * cosf(height), y = sinf(height);
      float depth = z * cp + y * sp;
      if (depth < .4f)
        return V{5, 5, 0};
      return V{.96f * sinf(a) * cosf(height) / depth,
               1.70667f * (y * cp - z * sp) / depth, 0};
    };
    V center = project(azimuth, altitude);
    float visibility = ramp(0, .14f, altitude) * (1 - cover);
    auto skyVertex = [&](int x, int y) {
      V p{x / 12.f - 1, y / 9.f - 1, 0};
      float dx = p.x / .96f, dy = p.y / 1.70667f;
      float h = (dy * cp + sp) / sqrtf(1 + dx * dx + dy * dy);
      V c = blend(fog, top, ramp(.05f, .58f, h));
      if (cover > 0) {
        float u = dx * 3.1f + g.yaw * 3 + g.time * .09f;
        float v = h * 19 + sinf(u * 2);
        c = c *
            (1 + cover * .093f * (sinf(u + v) + .55f * sinf(3 * u - v * 2)));
      }
      float r = hypotf((p.x - center.x) * 1.77778f, p.y - center.y);
      V glow = moon ? rgb(0x5782ee) : rgb(0xffad48);
      return Vertex{p, c + glow * (visibility * .45f * (1 - ramp(0, .56f, r)))};
    };
    for (int y = 0; y < 18; y++)
      for (int x = 0; x < 24; x++) {
        Vertex a = skyVertex(x, y), b = skyVertex(x + 1, y),
               c = skyVertex(x + 1, y + 1), d = skyVertex(x, y + 1);
        m.insert(m.end(), {a, b, c, a, c, d});
      }
    if (night > 0 && cover < .7f) {
      for (int i = 1; i <= 360; i++) {
        V p = project(i * 2.399963f, asinf(.12f + .879f * i / 360));
        if (fabsf(p.x) > 1 || fabsf(p.y) > 1)
          continue;
        float s = i % 7 ? .0022f : .004f;
        V a{s, 0, 0}, b{0, s * 1.77778f, 0};
        V col = rgb(i % 4 ? 0xcbdfff : 0xffe0b0) *
                (.77f + .21f * sinf(g.time * 2 + i));
        m.quad(p + a, p + b, p + a * (-1), p + b * (-1),
               blend(fog, col, night * (1 - cover / .7f)));
      }
    }
    if (visibility > .02f && fabsf(center.x) < 1.2f && fabsf(center.y) < 1.3f) {
      auto disk = [&](float x, float y, float radius, V color) {
        V p = center + V{x * .5625f, y, 0};
        auto rim = [&](float t) {
          return p + V{.5625f * radius * cosf(t), radius * sinf(t), 0};
        };
        for (int i = 0; i < 32; i++)
          m.tri(p, rim(i * .19635f), rim((i + 1) * .19635f),
                blend(fog, color, visibility));
      };
      disk(0, 0, .112f, rgb(moon ? 0xe2f5ff : 0xfffebf));
      if (moon) {
        V blue = rgb(0xc0dcf2);
        disk(-.037f, .031f, .029f, blue);
        disk(-.059f, -.015f, .014f, blue);
        disk(.035f, -.049f, .022f, blue);
      }
    }
    return m;
  }
};
