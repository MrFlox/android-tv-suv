#include "fauna.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  assert(Terrain::climate(-60, 0).snow == 1);
  assert(Terrain::climate(60, 0).sand == 1);
  auto camp = Terrain::climate(0, 0);
  assert(camp.sand == 0 && camp.snow == 0);
  Mesh blades;
  auto bare = chunkMesh(0, 0);
  auto lush = chunkMesh(0, 0, &blades);
  assert(bare.size() == lush.size() &&
         !memcmp(bare.data(), lush.data(), bare.size() * sizeof(Vertex)));
  assert(!blades.empty() && blades.size() % 3 == 0);
  for (size_t i = 0; i < blades.size(); i += 3) {
    assert(blades[i].p.y == blades[i + 1].p.y);
    assert(blades[i + 2].p.y > blades[i].p.y);
  }
  for (int x : {-4, 3}) {
    Mesh sparse;
    chunkMesh(x, 0, &sparse);
    assert(sparse.size() < blades.size() / 10);
  }
  puts("PASS climate, forest grass, sparse dunes and snow");
  Game travel;
  Wildlife wildlife;
  // Neighbouring terrain triangles must share every vertex on their seam.
  auto seam = [](const Mesh &mesh, float x) {
    std::set<std::pair<float, float>> points;
    for (auto &v : mesh)
      if (v.p.x == x && v.p.z == floorf(v.p.z) && v.p.y == ground(x, v.p.z))
        points.emplace(v.p.z, v.p.y);
    return points;
  };
  for (int x : {-80, -1, 0, 1, 80}) {
    float edge = x * Terrain::size;
    auto west = seam(chunkMesh(x - 1, -3), edge);
    auto east = seam(chunkMesh(x, -3), edge);
    assert(west == east && east.size() == Terrain::size + 1);
  }
  puts("PASS shared seam heights across positive and negative chunks");
  travel.interact();
  auto before = chunkMesh(-3, 4);
  assert(Terrain::cell({-.1f, -16}) == Terrain::Cell(-1, -1));
  for (int j = -100; j <= 100; j++) {
    travel.pos = {j * 16.f + .25f, j * -32.f + .5f};
    travel.stream();
    wildlife.tick(travel, .016f);
    assert(wildlife.animals.size() < 160 && !wildlife.animals.empty());
    assert(travel.trees.size() < 410 && travel.logs.size() < 410);
    assert(fabsf(travel.floorY()) < 11);
    auto chunk = chunkMesh(j, -2 * j);
    assert(!chunk.empty() && chunk.size() % 3 == 0);
    for (auto &tree : travel.trees)
      assert(dist(tree.p, travel.pos) < 70);
  }
  travel.pos = {0, 0};
  travel.stream();
  assert(travel.nearby() < 0);
  auto after = chunkMesh(-3, 4);
  assert(before.size() == after.size() &&
         !memcmp(before.data(), after.data(), before.size() * sizeof(Vertex)));
  for (Point dir : {Point{1, 0}, Point{-1, 0}, Point{0, 1}, Point{0, -1}}) {
    travel.pos = {dir.x * 33, dir.z * 33};
    travel.move({dir.x * 4, dir.z * 4});
    assert(dist(travel.pos, {0, 0}) > 36);
  }
  puts("PASS 201 distant chunks, deterministic return, harvested wood, four "
       "exits");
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
  g.pos = {2, 1.52f};
  g.stream();
  g.trees = {{{2, 2}, 5}};
  g.move({.22f, .22f});
  assert(g.pos.x > 2.16f && dist(g.pos, {2, 2}) >= .48f);
  g.pos = {2, 2};
  g.move({0, 0});
  assert(dist(g.pos, {2, 2}) >= .48f);
  g.trees.push_back({{2.5f, 2}, 6});
  g.pos = {2.25f, 2};
  g.move({0, 0});
  for (auto t : g.trees)
    assert(dist(g.pos, t.p) >= .48f);
  g.pos = {34, 0};
  g.move({.2f, .2f});
  assert(g.pos.x > 34 && g.pos.z > .19f);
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
    assert(Terrain::cell(g.pos) == g.center);
    for (auto &tree : g.trees)
      assert(dist(g.pos, tree.p) >= .47999f);
    assert(dist(g.pos, g.fire) >= .69999f);
    for (float x : {-2.f, 2.f})
      assert(dist(g.pos, {x, 12}) >= .84999f);
  }
  puts(
      "PASS pickups, sliding, overlaps, streaming, fire, gate, 8000 positions");
}
