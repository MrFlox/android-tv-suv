#pragma once
#include <algorithm>
#include <array>
#include <cmath>

struct Stick {
  float x = 0, y = 0;
  static Stick filter(float x, float y, float dead, bool camera = false) {
    float r = sqrtf(x * x + y * y);
    if (r <= dead)
      return {};
    float amount = std::min(1.f, (r - dead) / (1 - dead));
    if (camera)
      amount *= .45f + .55f * amount;
    return {x * amount / r, y * amount / r};
  }
};

struct CameraInput {
  // Z, RZ, RX, RY. Signed one-based indices encode axis and direction.
  using Axes = std::array<float, 4>;
  int horizontal = 0, vertical = 0;
  int step = 0, pending = 0;
  void toggle() {
    step = step ? 0 : 1;
    pending = 0;
  }
  static float read(const Axes &axes, int code) {
    return axes[std::abs(code) - 1] * (code < 0 ? -1.f : 1.f);
  }
  Stick sample(const Axes &axes) {
    if (step) {
      int best = 0;
      for (int i = 1; i <= 4; i++) {
        if (step == 2 && i == std::abs(pending))
          continue;
        float value = read(axes, i);
        if (fabsf(value) > .72f &&
            (!best || fabsf(value) > fabsf(read(axes, best))))
          best = value < 0 ? -i : i;
      }
      if (best && step == 1) {
        pending = best;
        step = 2;
      } else if (best && step == 2 && fabsf(read(axes, pending)) < .25f) {
        horizontal = pending;
        vertical = -best;
        step = 0;
      }
      return {};
    }
    if (horizontal)
      return Stick::filter(read(axes, horizontal), read(axes, vertical), .16f,
                           true);
    Stick primary = Stick::filter(axes[0], axes[1], .16f, true);
    if (primary.x || primary.y)
      return primary;
    return Stick::filter(axes[2], axes[3], .16f, true);
  }
};

