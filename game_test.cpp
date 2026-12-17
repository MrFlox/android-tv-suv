#include "game.h"
#include <cassert>
#include <cstdio>

int main() {
  Game g;
  g.interact();
  assert(g.wood == 1 && g.pickups.size() == 1);
  g.pos = {0, 4};
  g.interact();
  assert(!g.wood && g.fuel > 0 && g.pickups.size() == 1);
  g.tick(.8f, 0, 0, 0, 0);
  assert(g.pickups.empty());
  g.trees = {{{0, 0}, 5}};
  g.pos = {0, -.48f};
  g.move({.22f, .22f});
  assert(g.pos.x > .16f && dist(g.pos, {0, 0}) >= .48f);
  g.pos = {0, 0};
  g.move({0, 0});
  assert(dist(g.pos, {0, 0}) >= .48f);
  g.trees.push_back({{.5f, 0}, 6});
  g.pos = {.25f, 0};
  g.move({0, 0});
  for (auto t : g.trees)
    assert(dist(g.pos, t.p) >= .48f);
  g.pos = {34, 0};
  g.move({.2f, .2f});
  assert(g.pos.x == 34 && g.pos.z > .19f);
  g.pos = {0, 4};
  g.move({0, 2});
  assert(g.pos.z <= 4.3f);
  g.pos = {2, 11};
  g.move({0, 2});
  assert(g.pos.z <= 11.15f);
  g = Game{};
  std::mt19937 rng(123);
  for (int j = 0; j < 8000; j++) {
    g.pos = {float(int(rng() % 680) - 340) * .1f,
             float(int(rng() % 680) - 340) * .1f};
    g.move({.16f, -.21f});
    assert(fabsf(g.pos.x) <= 34 && fabsf(g.pos.z) <= 34);
    for (auto &tree : g.trees)
      assert(dist(g.pos, tree.p) >= .47999f);
    assert(dist(g.pos, g.fire) >= .69999f);
    for (float x : {-2.f, 2.f})
      assert(dist(g.pos, {x, 12}) >= .84999f);
  }
  puts("PASS pickups, sliding, overlaps, limits, fire, gate, 8000 positions");
}
