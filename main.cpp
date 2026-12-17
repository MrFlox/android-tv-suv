#include "audio.h"
#include "live.h"
#include "render.h"
#include "stick.h"
#include <android_native_app_glue.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>

struct Controls {
  bool run = false;
  bool up = false, down = false, left = false, right = false;
  float forward = 0, strafe = 0, turn = 0, look = 0;
  float hatX = 0, hatY = 0;
};
// Mi Box Android 9 uses Generic.kl for the Bluetooth Pro Controller.
// Device ids change on reconnect, so look up the USB identifiers once per id.
static bool isProController(JavaVM *vm, int id) {
  if (id < 0)
    return false;
  JNIEnv *env = nullptr;
  bool attach = vm->GetEnv((void **)&env, JNI_VERSION_1_6) == JNI_EDETACHED;
  if (attach && vm->AttachCurrentThread(&env, nullptr) != JNI_OK)
    return false;
  if (!env)
    return false;
  auto cls = env->FindClass("android/view/InputDevice");
  auto lookup =
      env->GetStaticMethodID(cls, "getDevice", "(I)Landroid/view/InputDevice;");
  jobject pad = env->CallStaticObjectMethod(cls, lookup, id);
  if (env->ExceptionCheck())
    env->ExceptionClear();
  int vendor = 0, product = 0;
  if (pad) {
    vendor =
        env->CallIntMethod(pad, env->GetMethodID(cls, "getVendorId", "()I"));
    product =
        env->CallIntMethod(pad, env->GetMethodID(cls, "getProductId", "()I"));
    env->DeleteLocalRef(pad);
  }
  env->DeleteLocalRef(cls);
  if (attach)
    vm->DetachCurrentThread();
  LOG("Input %d vendor %04x product %04x", id, vendor, product);
  return vendor == 0x057e && product == 0x2009;
}
struct App {
  Game g;
  LiveScript live;
  Renderer r;
  Wildlife wildlife;
  Weather weather;
  ForestAudio sound;
  Controls keys;
  CameraInput camera;
  int padId = -999;
  bool pro = false;
  std::string settings;
  void loadMapping() {
    if (auto f = fopen(settings.c_str(), "r")) {
      int x, y;
      if (fscanf(f, "%d %d", &x, &y) == 2 && x && y && x >= -4 && x <= 4 &&
          y >= -4 && y <= 4 && abs(x) != abs(y)) {
        camera.horizontal = x;
        camera.vertical = y;
      }
      fclose(f);
    }
  }
  void saveMapping() {
    LOG("Camera mapping %d %d", camera.horizontal, camera.vertical);
    if (auto f = fopen(settings.c_str(), "w")) {
      fprintf(f, "%d %d\n", camera.horizontal, camera.vertical);
      fclose(f);
    }
  }
  bool focused = false, ready = false;
  bool paused = false, redraw = false, exiting = false;
  int selection = 0;
  void pause(bool on) {
    paused = on;
    redraw = true;
    selection = 0;
    keys = {};
    camera.step = 0;
    sound.active(focused && !paused);
    LOG("Pause %d time %.2f audio %u", paused, g.time, sound.blocks.load());
  }
  void select(int item) {
    if (item != selection) {
      selection = item;
      redraw = true;
    }
  }
};
static int32_t input(android_app *app, AInputEvent *e) {
  App &a = *(App *)app->userData;
  auto &k = a.keys;
  if (a.exiting)
    return 1;
  int source = AInputEvent_getSource(e);
  bool controller =
      (source & AINPUT_SOURCE_CLASS_JOYSTICK) ||
      (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY &&
       AKeyEvent_getScanCode(e) >= 304 && AKeyEvent_getScanCode(e) <= 318) ||
      (source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD;
  if (controller && a.padId != AInputEvent_getDeviceId(e)) {
    a.padId = AInputEvent_getDeviceId(e);
    a.pro = isProController(app->activity->vm, a.padId);
    k = {};
    a.settings = std::string(app->activity->internalDataPath) +
                 (a.pro ? "/pro-camera-v2.txt" : "/camera.txt");
    a.camera = {};
    a.loadMapping();
  }
  if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_MOTION &&
      (AInputEvent_getSource(e) & AINPUT_SOURCE_CLASS_JOYSTICK)) {
    if (AMotionEvent_getAction(e) == AMOTION_EVENT_ACTION_CANCEL) {
      k = {};
      return 1;
    }
    auto axis = [&](int n) { return AMotionEvent_getAxisValue(e, n, 0); };
    CameraInput::Axes raw{
        axis(AMOTION_EVENT_AXIS_X), axis(AMOTION_EVENT_AXIS_Y),
        axis(AMOTION_EVENT_AXIS_RX), axis(AMOTION_EVENT_AXIS_RY)};
    auto mapped = [&](int i) {
      return a.pro ? CameraInput::read(raw, a.g.rules.axes[i]) : raw[i];
    };
    if (a.paused) {
      float y = axis(AMOTION_EVENT_AXIS_HAT_Y);
      if (!y)
        y = mapped(1);
      if (fabsf(y) > .55f)
        a.select(y > 0 ? 1 : 0);
      return 1;
    }
    float x = mapped(0), y = mapped(1);
    auto move = a.pro ? Stick::pro(x, y) : Stick::filter(x, y, .18f);
    k.forward = -move.y;
    k.strafe = move.x;
    k.hatX = axis(AMOTION_EVENT_AXIS_HAT_X);
    k.hatY = axis(AMOTION_EVENT_AXIS_HAT_Y);
    bool calibrating = a.camera.step != 0;
    float rx = mapped(2), ry = mapped(3);
    auto view = a.pro && !calibrating && !a.camera.horizontal
                    ? Stick::pro(rx, ry, true)
                    : a.camera.sample({axis(AMOTION_EVENT_AXIS_Z),
                                       axis(AMOTION_EVENT_AXIS_RZ), rx, ry});
    if (calibrating && !a.camera.step)
      a.saveMapping();
    k.turn = view.x;
    k.look = view.y;
    return 1;
  }
  if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_KEY)
    return 0;
  bool pressed = AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_DOWN;
  int key = AKeyEvent_getKeyCode(e);
  bool tap = pressed && !AKeyEvent_getRepeatCount(e);
  if (a.pro && a.padId == AInputEvent_getDeviceId(e)) {
    if (tap)
      LOG("Pro key %d scan %d", key, AKeyEvent_getScanCode(e));
    int scan = AKeyEvent_getScanCode(e);
    auto &buttons = a.g.rules.buttons;
    if (scan == buttons[0])
      key = AKEYCODE_BUTTON_A;
    else if (scan == buttons[1])
      key = AKEYCODE_BUTTON_B;
    else if (scan == buttons[2])
      key = AKEYCODE_BUTTON_X;
    else if (scan == 313)
      key = AKEYCODE_BUTTON_START;
    else if (scan == 315)
      key = AKEYCODE_BUTTON_THUMBR;
    else if (scan >= 304 && scan <= 311)
      return 1;
  }
  switch (key) {
  case AKEYCODE_BUTTON_B:
    k.run = pressed && !a.paused;
    if (tap && a.paused)
      a.pause(false);
    return 1;
  case AKEYCODE_BUTTON_X:
  case AKEYCODE_SPACE:
    if (tap && !a.paused && a.g.jump())
      LOG("Jump started");
    return 1;
  case AKEYCODE_BACK:
  case AKEYCODE_BUTTON_START:
  case AKEYCODE_MENU:
  case AKEYCODE_MEDIA_PLAY_PAUSE:
  case AKEYCODE_MEDIA_PAUSE:
    if (tap)
      a.pause(!a.paused);
    return 1;
  }
  if (a.paused) {
    if (tap) {
      switch (key) {
      case AKEYCODE_DPAD_UP:
        a.select(0);
        break;
      case AKEYCODE_DPAD_DOWN:
        a.select(1);
        break;
      case AKEYCODE_DPAD_CENTER:
      case AKEYCODE_ENTER:
      case AKEYCODE_BUTTON_A:
        if (a.selection == 0)
          a.pause(false);
        else {
          LOG("Exit via pause menu");
          a.exiting = true;
          ANativeActivity_finish(app->activity);
        }
        break;
      }
    }
    return key == AKEYCODE_DPAD_UP || key == AKEYCODE_DPAD_DOWN ||
           key == AKEYCODE_DPAD_CENTER || key == AKEYCODE_ENTER ||
           (key >= AKEYCODE_BUTTON_A && key <= AKEYCODE_BUTTON_MODE);
  }
  switch (key) {
  case AKEYCODE_BUTTON_THUMBR:
    if (pressed && !AKeyEvent_getRepeatCount(e)) {
      a.camera.toggle();
      k.turn = k.look = 0;
    }
    break;
  case AKEYCODE_DPAD_UP:
    k.up = pressed;
    break;
  case AKEYCODE_DPAD_DOWN:
    k.down = pressed;
    break;
  case AKEYCODE_DPAD_LEFT:
    k.left = pressed;
    break;
  case AKEYCODE_DPAD_RIGHT:
    k.right = pressed;
    break;
  case AKEYCODE_DPAD_CENTER:
  case AKEYCODE_ENTER:
  case AKEYCODE_BUTTON_A:
    if (pressed && !AKeyEvent_getRepeatCount(e)) {
      int before = a.g.wood;
      a.g.interact();
      if (a.g.wood > before)
        a.sound.collect();
      LOG("Wood %d fuel %.1f", a.g.wood, a.g.fuel);
    }
    break;
  default:
    return 0;
  }
  return 1;
}
static void command(android_app *app, int32_t cmd) {
  App &a = *(App *)app->userData;
  switch (cmd) {
  case APP_CMD_INIT_WINDOW:
    a.redraw = true;
    a.ready = a.r.init(app->window, a.g);
    if (!a.ready) {
      LOG("Renderer failed %x", eglGetError());
      ANativeActivity_finish(app->activity);
    }
    break;
  case APP_CMD_TERM_WINDOW:
    a.ready = false;
    a.r.close();
    break;
  case APP_CMD_GAINED_FOCUS:
    a.focused = true;
    a.redraw = true;
    a.sound.active(!a.paused && !a.exiting);
    break;
  case APP_CMD_WINDOW_REDRAW_NEEDED:
    a.redraw = true;
    break;
  case APP_CMD_LOST_FOCUS:
    a.focused = false;
    a.sound.active(false);
    a.camera.step = 0;
    a.keys = {};
    break;
  }
}
void android_main(android_app *app) {
  App a;
  mkdir(app->activity->internalDataPath, 0700);
  a.live.init(app->activity, a.g);
  LOG("Audio %s, wildlife %zu",
      a.sound.init(app->activity->assetManager) ? "ready" : "failed",
      a.wildlife.animals.size());
  app->userData = &a;
  app->onAppCmd = command;
  app->onInputEvent = input;
  using Clock = std::chrono::steady_clock;
  auto last = Clock::now();
  int frames = 0;
  float seconds = 0;
  int fps = 0, sampleFrames = 0;
  float sampleTime = 0;
  while (!app->destroyRequested) {
    bool active = a.ready && a.focused && !a.paused && !a.exiting;
    android_poll_source *source = nullptr;
    if (ALooper_pollOnce(active ? 0 : -1, nullptr, nullptr, (void **)&source) >=
            0 &&
        source)
      source->process(app, source);
    auto now = Clock::now();
    float dt = std::chrono::duration<float>(now - last).count();
    last = now;
    if (!active || !a.ready || !a.focused) {
      frames = sampleFrames = 0;
      seconds = sampleTime = dt = 0;
    }
    if (!a.ready || !a.focused || app->destroyRequested || a.exiting)
      continue;
    if (a.paused) {
      if (a.redraw) {
        a.r.frame(a.g, fps, 0, a.wildlife, a.weather, Sky(a.g, a.weather),
                  a.selection);
        a.redraw = false;
      }
      continue;
    }
    auto &k = a.keys;
    float forward = k.up || k.down ? float(k.up - k.down) : -k.hatY;
    float turn = k.left || k.right ? float(k.right - k.left) : k.hatX;
    int previousStep = int(a.g.bob / 3.141593f);
    auto oldButtons = a.g.rules.buttons;
    a.live.tick(a.g, a.weather.rain, dt);
    if (oldButtons != a.g.rules.buttons)
      k.run = false;
    a.g.tick(std::min(dt, .1f), forward ? forward : k.forward, k.strafe,
             turn ? turn : k.turn, k.look, k.run);
    if (dt > 0) {
      sampleTime += dt;
      ++sampleFrames;
      if (sampleTime >= .5f) {
        fps = int(std::round(sampleFrames / sampleTime));
        sampleFrames = 0;
        sampleTime = 0;
      }
    }
    a.wildlife.tick(a.g, std::min(dt, .1f));
    a.weather.tick(std::min(dt, .1f), a.g);
    Sky sky(a.g, a.weather);
    bool step = a.g.landed || int(a.g.bob / 3.141593f) > previousStep;
    if (a.g.landed)
      LOG("Landed");
    float fire =
        std::min(1.f, a.g.fuel) * (1 - ramp(1, 9, dist(a.g.pos, a.g.fire)));
    bool inside = Cottage::inside(a.g.pos);
    if (inside)
      fire = 1 - ramp(1, 7, dist(a.g.pos, Cottage::hearth));
    a.sound.update(sky.night, a.wildlife.water, a.wildlife.frogs,
                   a.weather.rainSound() * (inside ? .32f : 1.f), fire, step,
                   a.weather.thunder);
    if (a.weather.flash == 1)
      LOG("Lightning, thunder in %.2fs", a.weather.untilThunder);
    if (a.weather.thunder)
      LOG("Thunder");
    a.r.frame(a.g, fps, a.camera.step, a.wildlife, a.weather, sky);
    seconds += dt;
    frames++;
    if (seconds >= 3) {
      LOG("%.1f FPS pos %.1f %.1f GL %x audio blocks %u chunk %d,%d visible %d "
          "uploads %u",
          frames / seconds, a.g.pos.x, a.g.pos.z, glGetError(),
          a.sound.blocks.load(), a.g.center.first, a.g.center.second,
          a.r.chunks.visible, a.r.chunks.uploads);
      frames = 0;
      seconds = 0;
    }
  }
  a.r.close();
}
