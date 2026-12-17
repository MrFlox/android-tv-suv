#include "stick.h"
int main() {
  auto up = Stick::pro(.17f, -1);
  auto right = Stick::pro(.99f, .43f);
  auto look = Stick::pro(.13f, -1, true);
  auto turn = Stick::pro(1, .22f, true);
  if (up.x != 0 || up.y > -.99f || right.x < .97f || right.y != 0)
    return 5;
  if (look.x != 0 || look.y > -.99f || turn.x < .99f || turn.y != 0)
    return 6;
  auto diagonal = Stick::pro(-1, 1);
  if (diagonal.x > -.7f || diagonal.y < .7f)
    return 7;
  CameraInput camera;
  if (camera.sample({.08f, -.05f, 0, 0}).x != 0)
    return 1;
  if (camera.sample({0, 0, 1, 0}).x < .99f)
    return 2;
  if (camera.sample({0, -1, 0, 0}).y > -.99f)
    return 3;
  for (int x = 0; x < 4; x++)
    for (int y = 0; y < 4; y++)
      if (x != y)
        for (int sx : {1, -1})
          for (int sy : {1, -1}) {
            CameraInput::Axes right{}, up{};
            right[x] = sx;
            up[y] = sy;
            camera.toggle();
            camera.sample(right);
            camera.sample({});
            camera.sample(up);
            if (camera.step || camera.sample(right).x < .99f ||
                camera.sample(up).y > -.99f)
              return 4;
          }
  return 0;
}
