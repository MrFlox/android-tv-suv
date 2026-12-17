#pragma once
#include "world.h"

enum class Species { Fox, Hare, Frog, Bird };
struct Animal {
  Species kind;
  Point home, p;
  float yaw, seed, stride = 0, lift = 0;
};
struct Wildlife {
  std::vector<Animal> animals;
  float water = 0, frogs = 0;
  Terrain::Cell center{0, 0};
  Wildlife() { populate(center, true); }
  void populate(Terrain::Cell next, bool initial = false) {
    auto near = [](Terrain::Cell a, Terrain::Cell b) {
      return abs(a.first - b.first) <= 3 && abs(a.second - b.second) <= 3;
    };
    animals.erase(std::remove_if(animals.begin(), animals.end(),
                                 [&](const Animal &a) {
                                   return !near(Terrain::cell(a.home), next);
                                 }),
                  animals.end());
    for (int x = next.first - 3; x <= next.first + 3; x++)
      for (int z = next.second - 3; z <= next.second + 3; z++) {
        if (!initial && near({x, z}, center))
          continue;
        unsigned state = Terrain::seed(x, z) ^ 0xf20a091u;
        auto rnd = [&]() {
          return float(Terrain::hash(++state) >> 8) / 16777216.f;
        };
        auto add = [&](Species s, Point p, float angle) {
          animals.push_back({s, p, p, angle, 6.28f * rnd()});
        };
        if (x == -1 && z == 0)
          add(Species::Fox, {-2.15f, 4.7f}, 1.95f);
        if (x == 0 && z == 0) {
          add(Species::Hare, {2.45f, 4.6f}, -1.95f);
          add(Species::Hare, {3.2f, 5.2f}, -2.2f);
        }
        auto point = [&]() {
          return Point{(x + rnd()) * Terrain::size,
                       (z + rnd()) * Terrain::size};
        };
        if (rnd() < .3f)
          add(Species::Bird, point(), 0);
        Point p = point();
        if (ground(p.x, p.z) > -.6f && dist(p, {0, 0}) > 9 &&
            !Cottage::inside(p, 1))
          add(rnd() < .3f ? Species::Fox : Species::Hare, p, rnd() * 6.28f);
        for (int i = 0; i < 12; i++) {
          p = point();
          if (fabsf(ground(p.x, p.z) + 1.03f) < .12f) {
            add(Species::Frog, p, rnd() * 6.28f);
            break;
          }
        }
      }
    center = next;
  }
  void tick(const Game &g, float dt) {
    if (center != g.center)
      populate(g.center);
    water = std::clamp((.15f - g.floorY()) * .78f, 0.f, 1.f);
    frogs = 0;
    for (auto &a : animals) {
      float t = g.time + a.seed;
      if (a.kind == Species::Bird) {
        float angle = .28f * g.time + a.seed;
        a.p = {a.home.x + 11 * sinf(angle), a.home.z + 11 * cosf(angle)};
        a.yaw = angle + 1.5708f;
        a.lift =
            std::max(0.f, ground(a.p.x, a.p.z)) + 6.6f + 1.7f * sinf(t * .72f);
        a.stride = t * 12;
        continue;
      }
      bool fox = a.kind == Species::Fox, frog = a.kind == Species::Frog;
      float d = dist(g.pos, a.p);
      if (frog)
        frogs = std::max(frogs, 1 - d / 10);
      bool flee = d < (frog ? 1.8f : fox ? 3.4f : 3.f);
      bool moving = flee || sinf(t * .98f) > (frog ? .83f : .18f);
      if (!moving && (fox || a.stride == 0))
        continue;
      float target = a.yaw + .45f * sinf(t);
      if (dist(a.home, a.p) > (frog ? 1.2f : 6.f))
        target = atan2f(a.home.x - a.p.x, a.home.z - a.p.z);
      if (flee)
        target = atan2f(a.p.x - g.pos.x, a.p.z - g.pos.z);
      a.yaw += std::clamp(atan2f(sinf(target - a.yaw), cosf(target - a.yaw)),
                          -dt * 6, dt * 6);
      float speed = fox ? 1.15f : frog ? .78f : 1.55f;
      if (flee)
        speed *= 2;
      a.stride += dt * (fox ? 10.f : frog ? 2.8f : 2.1f) * (flee ? 1.4f : 1);
      if (!fox && a.stride >= 1)
        a.stride = 0;
      a.lift = fox ? .034f * fabsf(sinf(a.stride))
                   : (frog ? .22f : .38f) * 4 * a.stride * (1 - a.stride);
      Point q{a.p.x + dt * speed * sinf(a.yaw),
              a.p.z + dt * speed * cosf(a.yaw)};
      float h = ground(q.x, q.z);
      if (!Cottage::inside(q, .6f) &&
          (frog ? fabsf(h + 1.1f) < .42f : h > -.97f) && dist(q, g.fire) > 1)
        a.p = q;
      else
        a.yaw += 3.14f;
    }
  }
  void draw(Mesh &m, const Game &g) const {
    for (auto &a : animals) {
      bool bird = a.kind == Species::Bird;
      if (dist(a.p, g.pos) > (bird ? 36 : 20))
        continue;
      V base{a.p.x,
             (bird ? 0 : std::max(-1.16f, ground(a.p.x, a.p.z))) + a.lift,
             a.p.z};
      size_t start = m.size();
      auto box = [&](float x, float y, float z, float w, float h, float depth,
                     int color) {
        m.beam({x, y, z}, w, h, depth, rgb(color));
      };
      constexpr int black = 0x291e27, white = 0xffefcf, red = 0xe9651f;
      if (a.kind == Species::Fox) {
        box(0, .27, 0, .39, .39, .88, red);
        box(0, .41, .42, .43, .43, .38, red);
        box(0, .36, .51, .36, .19, .39, white);
        box(0, .49, .71, .13, .09, .08, black);
        float swing = .14f * sinf(g.time * 3 + a.seed);
        box(swing * .5f, .34, -.65, .24, .25, .56, red);
        box(swing, .42, -.99, .23, .22, .23, white);
        for (float s : {-1.f, 1.f}) {
          m.pillar({s * .145f, .8f, .39f}, .116f, 0, .26f, rgb(black), 4);
          box(s * .125f, .63, .618f, .062, .072, .036, black);
          for (float z : {-.29f, .29f})
            box(s * .125f, 0, z + s * z * .37f * sinf(a.stride), .104, .32,
                .115, black);
        }
      } else if (a.kind == Species::Hare) {
        int fur = 0xc4a38c;
        box(0, .08, 0, .32, .32, .42, fur);
        box(0, .29, .19, .29, .26, .25, fur);
        box(0, .17, -.235, .16, .17, .14, white);
        box(0, .29, .325, .135, .108, .09, white);
        for (float s : {-1.f, 1.f}) {
          box(s * .081f, .52, .16, .084, .33, .083, fur);
          box(s * .081f, .56, .206, .047, .245, .01, 0xf29387);
          box(s * .105f, .425, .314, .048, .057, .03, black);
          box(s * .137f, 0, -.055, .128, .21, .26, fur);
          box(s * .085f, 0, .18, .093, .13, .16, white);
        }
      } else if (a.kind == Species::Frog) {
        box(0, .035, 0, .345, .165, .33, 0x71bc37);
        box(0, .04, .16, .27, .078, .073, 0xccea68);
        for (float s : {-1.f, 1.f}) {
          box(.107f * s, .17, .1, .097, .097, .09, 0xefdf54);
          box(.107f * s, .19, .15, .06, .062, .02, black);
          box(.18f * s, 0, -.06, .105, .111, .255, 0x449738);
        }
      } else {
        box(0, 0, 0, .16, .16, .46, 0x263344);
        box(0, .05, .27, .09, .084, .15, 0xffbb39);
        for (float s : {-1.f, 1.f}) {
          V tip{s * .72f, .09f + .31f * sinf(a.stride), -.15f};
          m.tri({0, .09f, .18f}, {s * .36f, .18f, .18f}, tip, rgb(0x243449));
          m.tri({0, .09f, .18f}, {0, .09f, -.21f}, tip, rgb(0x415978));
        }
      }
      float c = cosf(a.yaw), s = sinf(a.yaw);
      for (size_t i = start; i < m.size(); i++) {
        V p = m[i].p;
        m[i].p = base + V{p.x * c + p.z * s, p.y, p.z * c - p.x * s};
      }
    }
  }
};
