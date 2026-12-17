#include "stick.h"
int main() {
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
