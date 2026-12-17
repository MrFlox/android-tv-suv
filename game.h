#pragma once
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

struct Point {
  float x, z;
};
inline float dist(Point a, Point b) { return hypotf(a.x - b.x, a.z - b.z); }
inline float ground(float x, float z) {
  float hills = 1.6f * sinf(.15f * x + .07f * z) + 1.2f * cosf(.19f * z) +
                .45f * cosf(.33f * x - .21f * z);
  return hills * .65f + .045f * fabsf(x) -
         2.8f * expf(-.009f * ((x - 8) * (x - 8) + (z - 16) * (z - 16)));
}
struct Tree {
  Point p;
  float h;
};
struct Game {
  struct Pickup {
    Point location;
    float age;
  };
  std::vector<Pickup> pickups;
  Point pos{0, 0}, fire{0, 5};
  float yaw = 0, pitch = -.03f, heat = 80, fuel = 0, time = 0, bob = 0;
  static constexpr float cycleSeconds = 120.f;
  float solarTime = 38.f;
  int wood = 0;
  std::vector<Tree> trees;
  std::vector<Point> logs{{-.9f, 2}, {1.6f, 3.8f}, {-2, 6}};
  Game() {
    std::mt19937 rng(471);
    std::uniform_real_distribution<float> coord(-48, 48);
    trees = {{{-4, 5}, 8}, {{5, 6}, 9}, {{-6, 10}, 6}};
    for (int i = 0; i < 320; i++) {
      Point p{coord(rng), coord(rng)};
      if (dist(p, pos) < 9 || ground(p.x, p.z) < -.95f ||
          (fabsf(p.x) < 4 && p.z > 0))
        continue;
      trees.push_back({p, 6 + .06f * coord(rng)});
      if (i % 3 == 0)
        logs.push_back({p.x + .9f, p.z});
    }
  }
  int nearby() const {
    int result = -1;
    float best = 2.6f;
    for (unsigned i = 0; i < logs.size(); i++) {
      float d = dist(pos, logs[i]);
      if (d < best) {
        best = d;
        result = i;
      }
    }
    return result;
  }
  bool canBurn() const {
    return wood > 0 && dist(pos, fire) < 2.7f && fuel < 75;
  }
  void interact() {
    if (canBurn()) {
      wood--;
      fuel += 25;
      return;
    }
    int n = nearby();
    if (n >= 0) {
      pickups.push_back({logs[n], 0});
      logs.erase(logs.begin() + n);
      wood++;
    }
  }
  // Resolve only the component penetrating a surface, keeping tangential
  // motion.
  bool resolve(Point &p, Point delta) const {
    for (int pass = 0; pass < 8; pass++) {
      bool corrected = false;
      auto circle = [&](Point center, float radius) {
        float x = p.x - center.x, z = p.z - center.z;
        float d2 = x * x + z * z;
        if (d2 >= radius * radius)
          return;
        if (d2 < 1e-10f) {
          x = delta.x;
          z = delta.z;
          if (x * x + z * z < 1e-10f)
            x = 1;
          d2 = x * x + z * z;
        }
        float scale = (radius + .0001f) / sqrtf(d2);
        p = {center.x + x * scale, center.z + z * scale};
        corrected = true;
      };
      p.x = std::clamp(p.x, -34.f, 34.f);
      p.z = std::clamp(p.z, -34.f, 34.f);
      circle(fire, .7f);
      for (auto &tree : trees)
        circle(tree.p, .48f);
      for (float x : {-2.f, 2.f})
        circle({x, 12}, .85f);
      if (!corrected)
        return true;
    }
    return false;
  }
  void move(Point delta) {
    Point start = pos;
    if (!resolve(start, delta)) {
      // Overlapping colliders or a tree against the map boundary.
      bool found = false;
      for (int ring = 1; ring <= 10 && !found; ring++)
        for (int i = 0; i < 16; i++) {
          float angle = i * .3926991f;
          Point q{pos.x + .15f * ring * cosf(angle),
                  pos.z + .15f * ring * sinf(angle)};
          if (resolve(q, delta)) {
            start = q;
            found = true;
            break;
          }
        }
      if (!found)
        return;
    }
    pos = start;
    float length = hypotf(delta.x, delta.z);
    if (length < .00001f)
      return;
    int steps = 1 + int(length / .075f);
    for (int i = 0; i < steps; i++) {
      Point q{pos.x + delta.x / steps, pos.z + delta.z / steps};
      if (resolve(q, delta))
        pos = q;
    }
    bob += dist(start, pos) * 2.5f;
  }
  void tick(float dt, float forward, float strafe, float turn, float look) {
    for (auto &p : pickups)
      p.age += dt;
    pickups.erase(std::remove_if(pickups.begin(), pickups.end(),
                                 [](auto &p) { return p.age >= .72f; }),
                  pickups.end());
    time += dt;
    solarTime = fmodf(solarTime + dt, cycleSeconds);
    yaw += turn * dt * 1.95f;
    pitch = std::clamp(pitch - look * dt * 1.45f, -1.2f, 1.1f);
    float speed = dt * 3.8f / std::max(1.f, hypotf(forward, strafe));
    move({speed * (forward * sinf(yaw) + strafe * cosf(yaw)),
          speed * (forward * cosf(yaw) - strafe * sinf(yaw))});
    fuel = std::max(0.f, fuel - dt);
    if (heat < 80 || bob > 0 || wood || fuel > 0) {
      heat = std::min(
          100.f, heat + dt * ((fuel > 0 && dist(pos, fire) < 4) ? 8.f : -.65f));
      if (heat <= 0) {
        float currentTime = solarTime;
        *this = Game{};
        solarTime = currentTime;
      }
    }
  }
};
