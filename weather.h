#pragma once
#include "world.h"

struct Weather {
  std::mt19937 rng{9081};
  float remaining = 13, elapsed = 0, rain = 0, cloud = 0, flash = 0,
        boltYaw = 0;
  float untilBolt = 0, untilThunder = -1;
  float snowCover = 0;
  float rainSound() const { return rain * (1 - snowCover); }
  bool raining = false, storm = false, first = true, thunder = false;
  unsigned boltSeed = 0;
  int overrideMode = 0;
  void tick(float dt, const Game &g) {
    elapsed += dt;
    if (overrideMode != g.rules.weather) {
      overrideMode = g.rules.weather;
      raining = overrideMode >= 2;
      storm = overrideMode == 3;
      untilBolt = 3;
      remaining = overrideMode ? 30 : 13;
    }
    if (!overrideMode)
      remaining -= dt;
    if (remaining <= 0) {
      raining = !raining;
      if (raining)
        storm = first || rng() % 100 < 42;
      first = false;
      remaining = raining ? 32 + rng() % 17 : 45 + rng() % 55;
      if (storm)
        untilBolt = 9 + rng() % 5;
    }
    cloud = std::clamp(cloud + (raining ? dt : -dt) * .13f, 0.f, 1.f);
    rain =
        std::clamp((cloud - .25f) * 1.33333f, 0.f, 1.f) * (storm ? 1.f : .64f);
    // Keep precipitation fading gradually when leaving a storm.
    flash = std::max(0.f, flash - dt * 2.7f);
    thunder = false;
    if (untilThunder >= 0) {
      untilThunder -= dt;
      thunder = untilThunder < 0;
    }
    auto biome = Terrain::climate(g.pos.x, g.pos.z);
    snowCover = biome.snow;
    rain *= 1 - biome.sand;
    if (biome.sand < .5f && raining && storm && remaining > 3 &&
        (untilBolt -= dt) <= 0) {
      boltSeed = rng();
      boltYaw = g.yaw + ((int)(rng() % 120) - 60) * .01f;
      flash = 1;
      untilThunder = .65f + .01f * (rng() % 165);
      untilBolt = 9 + rng() % 7;
    }
  }
  void lightning(Mesh &m, const Game &g) const {
    if (flash <= 0 || cosf(boltYaw - g.yaw) < .45f)
      return;
    std::mt19937 noise(boltSeed);
    V p{.96f * tanf(boltYaw - g.yaw), -1.70667f * tanf(g.pitch) + .08f, 0};
    auto segment = [&](V a, V b, float width) {
      V w{width, 0, 0};
      m.quad(a + w, a + w * (-1), b + w * (-1), b + w,
             rgb(0xe4f6ff) * (.48f + .73f * flash));
    };
    for (int i = 0; i < 20; i++) {
      V q = p + V{(int(noise() % 101) - 50) * .00115f, .063f, 0};
      segment(p, q, .0036f);
      if (i == 6 || i == 11) {
        V r = p;
        for (int j = 0; j < 5; j++) {
          V s = r + V{(i == 6 ? 1.f : -1.f) * (.012f + .001f * (noise() % 35)),
                      -.045f, 0};
          segment(r, s, .0014f);
          r = s;
        }
      }
      p = q;
    }
  }
  void drops(Mesh &m, const Game &g) const {
    bool snow = snowCover > .5f;
    int count = int((snow ? 1050 : 1850) * rain);
    m.reserve(3 * count);
    float eye = g.eyeY();
    float c = cosf(g.yaw), s = sinf(g.yaw);
    auto wrap = [](float d, float span) {
      return d - span * floorf(d / span) - span * .5f;
    };
    for (int i = 0; i < count; i++) {
      unsigned hash = unsigned(i) * 2654435761u;
      float x =
          wrap((hash & 65535) * .00024414f + elapsed * 1.35f - g.pos.x, 16);
      float z = wrap((hash >> 16) * .00024414f - g.pos.z, 16);
      float depth = x * s + z * c;
      if (depth < .42f || fabsf(x * c - z * s) > depth * 1.3f + 2)
        continue;
      float y =
          wrap((hash % 9689) * .001f -
                   elapsed * ((snow ? 1.1f : 8.f) + (hash % 5) * .31f) - eye,
               10);
      V p{x + g.pos.x, eye + y, z + g.pos.z};
      if (p.y < 6.6f && Cottage::inside({p.x, p.z}, .4f))
        continue;
      if (snow) {
        V side = V{c, 0, -s} * (.012f + .002f * depth);
        V up{0, .016f + .002f * depth, 0};
        m.quad(p + side, p + up, p + side * (-1), p + up * (-1), rgb(0xe0f3ff));
        continue;
      }
      V w = V{c, 0, -s} * (.0017f * depth + .001f);
      m.tri(p + w, p + w * (-1), p + V{-.037f, .24f, 0}, rgb(0xd0eaff));
    }
  }
};
