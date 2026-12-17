#include "game.h"
#include <cassert>
#include <cstdio>

int main() {
  for (int hz : {30, 60, 120}) {
    Game jump;
    float base = jump.eyeY(), peak = 0;
    assert(jump.jump());
    int landings = 0;
    for (int i = 0; i < hz; i++) {
      jump.tick(1.f / hz, 0, 0, 0, 0);
      peak = std::max(peak, jump.eyeY() - base);
      if (i == hz / 3)
        assert(!jump.jump());
      if (jump.landed)
        landings++;
    }
    assert(landings == 1 && fabsf(peak - .98f) < .01f && jump.eyeY() == base);
    assert(jump.jump());
    for (int i = 0; i < hz; i++)
      jump.tick(1.f / hz, 1, 0, 0, 0, true);
    assert(!jump.airborne && jump.pos.z < -6.5f);
    jump.pos = {0, -9};
    jump.doorOpen = true;
    jump.door = 1;
    assert(jump.jump());
    for (int i = 0; i < hz; i++) {
      jump.tick(1.f / hz, 0, 0, 0, 0);
      assert(jump.lift <= .46f);
    }
    assert(!jump.airborne);
  }
  puts("PASS jump at 30/60/120 Hz, landing, slope, sprint, doorway");
  Game walk, run;
  for (int i = 0; i < 60; i++) {
    walk.tick(1.f / 60, 1, 0, 0, 0);
    run.tick(1.f / 60, 1, 0, 0, 0, true);
  }
  assert(fabsf(walk.pos.z + 3.8f) < .01f && fabsf(run.pos.z + 6.6f) < .01f);
  run.move({0, -4});
  assert(run.atDoor() && !Cottage::inside(run.pos));
  run.interact();
  for (int i = 0; i < 55; i++)
    run.tick(1.f / 60, 1, 0, 0, 0, true);
  assert(Cottage::inside(run.pos) && run.warming() && run.pos.z > -13.4f);
  float heat = run.heat;
  run.tick(.1f, 0, 0, 0, 0);
  assert(run.heat > heat);
  run.move({0, 6});
  assert(!Cottage::inside(run.pos) && run.atDoor());
  run.interact();
  assert(!run.doorOpen);
  run.pos = {6, -12};
  run.move({-4, 0});
  assert(run.pos.x > 4);
  puts("PASS sprint, closed door, entrance, hearth, exit, wall");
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
