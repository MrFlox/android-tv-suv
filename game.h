#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <set>
#include <vector>

struct Point {
  float x, z;
};
inline float dist(Point a, Point b) { return hypotf(a.x - b.x, a.z - b.z); }
namespace Cottage {
constexpr float base = 2.65f, front = -9, back = -15;
constexpr Point hearth{0, back + 1};
inline bool inside(Point p, float margin = 0) {
  return fabsf(p.x) < 4 + margin && p.z < front + margin && p.z > back - margin;
}
} // namespace Cottage
namespace Terrain {
constexpr int size = 16;
using Cell = std::pair<int, int>;
inline Cell cell(Point p) {
  return {int(floorf(p.x / size)), int(floorf(p.z / size))};
}
inline unsigned hash(unsigned v) {
  v ^= v >> 16;
  v *= 0x7feb352du;
  v ^= v >> 15;
  v *= 0x846ca68bu;
  return v ^ (v >> 16);
}
inline unsigned seed(int x, int z) {
  return hash(hash(unsigned(x) + 1427u) ^ unsigned(z) * 0x9e3779b9u);
}
inline float noise(float x, float z) {
  int i = int(floorf(x)), j = int(floorf(z));
  float u = x - i, v = z - j;
  u = u * u * (3 - 2 * u);
  v = v * v * (3 - 2 * v);
  auto sample = [](int a, int b) {
    return float(seed(a, b) >> 8) / 8388608.f - 1.f;
  };
  return (1 - v) * ((1 - u) * sample(i, j) + u * sample(i + 1, j)) +
         v * ((1 - u) * sample(i, j + 1) + u * sample(i + 1, j + 1));
}
// Continuous climate weights shared by terrain, vegetation and weather.
struct Climate {
  float snow, sand;
};
inline Climate climate(float x, float z) {
  float r = std::max(fabsf(x), fabsf(z));
  if (r < 16)
    return {};
  float remote = std::clamp((r - 76) / 54, 0.f, 1.f);
  float local = std::clamp(x / 54, -1.f, 1.f);
  float heat = local * (1 - remote) +
               remote * 1.65f * noise(x / 82 + 11, z / 82 - 7) +
               .15f * noise(x / 19, z / 19);
  auto weight = [](float t) {
    t = std::clamp((t - .46f) / .35f, 0.f, 1.f);
    return t * t * (3 - 2 * t);
  };
  return {weight(-heat), weight(heat)};
}
} // namespace Terrain
inline float ground(float x, float z) {
  float hills = 1.6f * sinf(.15f * x + .07f * z) + 1.2f * cosf(.19f * z) +
                .45f * cosf(.33f * x - .21f * z);
  float blend = std::clamp((std::max(fabsf(x), fabsf(z)) - 22) / 22, 0.f, 1.f);
  blend = blend * blend * (3 - 2 * blend);
  float wild = .95f + Terrain::noise(x / 36, z / 36) * 5.2f +
               Terrain::noise(x / 13 + 19, z / 13) * 1.5f;
  float natural =
      hills * .65f + (1 - blend) * .045f * fabsf(x) + blend * wild -
      2.8f * expf(-.009f * ((x - 8) * (x - 8) + (z - 16) * (z - 16)));
  auto biome = Terrain::climate(x, z);
  float dunes = 2.2f +
                1.45f * sinf(.19f * x + .065f * z + 1.3f * sinf(z * .12f)) +
                .54f * cosf(.32f * z - .08f * x);
  natural += biome.sand * (dunes - natural) + biome.snow * 1.35f;
  float d = hypotf(std::max(0.f, fabsf(x) - 4.5f),
                   std::max(0.f, fabsf(z + 12) - 4.f));
  float t = std::min(1.f, d / 8);
  return Cottage::base + (natural - Cottage::base) * t * t * (3 - 2 * t);
}
struct Tree {
  Point p;
  float h;
};
namespace Terrain {
// Shared by the visual mesh, collision bodies and wood pickups.
template <class Emit> void forest(int cx, int cz, Emit emit) {
  for (auto t : {Tree{{-4, 5}, 8}, Tree{{5, 6}, 9}, Tree{{-6, 10}, 6}})
    if (cell(t.p) == Cell{cx, cz})
      emit(t, false);
  unsigned state = seed(cx, cz);
  auto rnd = [&]() { return float(hash(++state) >> 8) / 16777216.f; };
  float density = .58f + .32f * noise(cx * .37f, cz * .37f);
  for (int i = 0; i < 16; i++) {
    Point p{float(cx * size + 4 * (i % 4)) + .65f + 2.7f * rnd(),
            float(cz * size + 4 * (i / 4)) + .65f + 2.7f * rnd()};
    if (rnd() > density * (1 - .78f * climate(p.x, p.z).sand) ||
        dist(p, {0, 0}) < 9 || Cottage::inside(p, 2.4f) ||
        (fabsf(p.x) < 4 && p.z > 0 && p.z < 24) || ground(p.x, p.z) < -.95f)
      continue;
    emit(Tree{p, 3.8f + 5.7f * rnd()}, rnd() < .34f);
  }
}
} // namespace Terrain
struct Rules {
  bool vsync = false;
  float jumpSpeed = 5.6f, gravity = 16;
  std::array<int, 3> buttons{305, 304, 307};
  std::array<int, 4> axes{1, 2, 3, 4};
  float walk = 3.8f, run = 6.6f, turn = 1.95f, look = 1.45f, day = 120,
        fog = 53;
  int weather = 0;
  float heatRate = NAN;
};
struct Game {
  Rules rules;
  float lift = 0, vertical = 0;
  bool airborne = false, landed = false;
  float floorY() const { return std::max(-1.12f, ground(pos.x, pos.z)); }
  float eyeY() const { return floorY() + 1.64f + lift + .046f * sinf(bob); }
  bool jump() {
    if (airborne)
      return false;
    airborne = true;
    vertical = rules.jumpSpeed;
    return true;
  }
  struct Pickup {
    Point location;
    float age;
  };
  std::vector<Pickup> pickups;
  Point pos{0, 0}, fire{0, 5};
  float yaw = 3.141593f, pitch = .07f, heat = 80, fuel = 0, time = 0, bob = 0;
  bool doorOpen = false;
  float door = 0;
  bool atDoor() const { return dist(pos, {0, Cottage::front}) < 2.45f; }
  bool warming() const {
    return (fuel > 0 && dist(pos, fire) < 4) ||
           (Cottage::inside(pos) && dist(pos, Cottage::hearth) < 3.7f);
  }
  static constexpr float cycleSeconds = 120.f;
  float solarTime = 38.f;
  int wood = 0;
  std::vector<Tree> trees;
  std::vector<Point> logs;
  std::set<std::pair<float, float>> collected;
  Terrain::Cell center{0, 0};
  Game() { stream(); }
  void stream() {
    center = Terrain::cell(pos);
    logs.clear();
    trees.clear();
    auto add = [&](Point p) {
      if (!collected.count({p.x, p.z}))
        logs.push_back(p);
    };
    if (dist(pos, {0, 0}) < 52) {
      add({-.9f, 2});
      add({1.6f, 3.8f});
      add({-2, 6});
    }
    for (int x = center.first - 2; x <= center.first + 2; x++)
      for (int z = center.second - 2; z <= center.second + 2; z++)
        Terrain::forest(x, z, [&](Tree t, bool wood) {
          trees.push_back(t);
          if (wood && ground(t.p.x + .9f, t.p.z) > -1.08f)
            add({t.p.x + .9f, t.p.z});
        });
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
    if (atDoor()) {
      if (!doorOpen || fabsf(pos.z - Cottage::front) > .55f)
        doorOpen = !doorOpen;
      return;
    }
    if (canBurn()) {
      wood--;
      fuel += 25;
      return;
    }
    int n = nearby();
    if (n >= 0) {
      pickups.push_back({logs[n], 0});
      collected.emplace(logs[n].x, logs[n].z);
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
      auto wall = [&](float x, float z, float w, float h) {
        float dx = p.x - x, dz = p.z - z;
        if (fabsf(dx) >= w || fabsf(dz) >= h)
          return;
        if (w - fabsf(dx) < h - fabsf(dz))
          p.x = x + copysignf(w + .0001f, dx);
        else
          p.z = z + copysignf(h + .0001f, dz);
        corrected = true;
      };
      if (Cottage::inside(p, 1)) {
        for (float s : {-1.f, 1.f}) {
          wall(s * 4, -12, .34f, 3.32f);
          wall(s * 2.5f, Cottage::front, 1.72f, .35f);
        }
        wall(0, Cottage::back, 4.32f, .35f);
        wall(0, -14.5f, 1.52f, 1.13f);
        if (!doorOpen || door < .7f)
          wall(0, Cottage::front, 1.25f, .35f);
      }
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
    if (Terrain::cell(pos) != center)
      stream();
    Point start = pos;
    if (!resolve(start, delta)) {
      // Recover from overlapping colliders.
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
      if (Terrain::cell(pos) != center)
        stream();
    }
    if (!airborne)
      bob += dist(start, pos) * 2.5f;
  }
  void tick(float dt, float forward, float strafe, float turn, float look,
            bool run = false) {
    door = std::clamp(door + (doorOpen ? 1 : -1) * dt * 2.6f, 0.f, 1.f);
    for (auto &p : pickups)
      p.age += dt;
    pickups.erase(std::remove_if(pickups.begin(), pickups.end(),
                                 [](auto &p) { return p.age >= .72f; }),
                  pickups.end());
    time += dt;
    solarTime = fmodf(solarTime + dt * cycleSeconds / rules.day, cycleSeconds);
    yaw += turn * dt * rules.turn;
    pitch = std::clamp(pitch - look * dt * rules.look, -1.2f, 1.1f);
    float speed = dt * (run ? rules.run : rules.walk) /
                  std::max(1.f, hypotf(forward, strafe));
    landed = false;
    float oldFloor = floorY();
    move({speed * (forward * sinf(yaw) + strafe * cosf(yaw)),
          speed * (forward * cosf(yaw) - strafe * sinf(yaw))});
    if (airborne && dt > 0) {
      lift += oldFloor - floorY() + dt * (vertical - .5f * rules.gravity * dt);
      vertical -= rules.gravity * dt;
      if (Cottage::inside(pos, .65f)) {
        float ceiling = fabsf(pos.z - Cottage::front) < .7f ? .46f : 1.04f;
        if (lift > ceiling) {
          lift = ceiling;
          vertical = std::min(vertical, 0.f);
        }
      }
      if (lift <= 0) {
        lift = vertical = 0;
        airborne = false;
        landed = true;
      }
    }
    fuel = std::max(0.f, fuel - dt);
    if (heat < 80 || bob > 0 || wood || fuel > 0) {
      float rate = std::isfinite(rules.heatRate) ? rules.heatRate
                                                 : (warming() ? 8.f : -.65f);
      heat = std::min(100.f, heat + dt * rate);
      if (heat <= 0) {
        float currentTime = solarTime;
        Rules activeRules = rules;
        *this = Game{};
        rules = activeRules;
        solarTime = currentTime;
      }
    }
  }
};
