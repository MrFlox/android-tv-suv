#include "audio.h"
#include "live.h"
#include "render.h"
#include "stick.h"

static int runGame(SDL_Window *window, bool test) {
  Game g;
  LiveScript live;
  Renderer renderer;
  ForestAudio sound;
  Wildlife wildlife;
  Weather weather;
  if (!live.init(g))
    return 3;
  if (!loadGL() || !renderer.init(window, g))
    return 4;
  if (!sound.init() && test)
    return 5;
  SDL_GameController *pad = nullptr;
  int menu = -1;
  auto pause = [&](bool on) {
    menu = on ? 0 : -1;
    if (!test)
      SDL_SetRelativeMouseMode(on ? SDL_FALSE : SDL_TRUE);
    sound.active(!on);
  };
  pause(false);
  bool running = true;
  auto last = SDL_GetPerformanceCounter();
  float elapsed = 0;
  int frames = 0, fps = 0;
  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT)
        running = false;
      if (e.type == SDL_WINDOWEVENT &&
          e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && !test)
        pause(true);
      if (e.type == SDL_CONTROLLERDEVICEADDED && !pad)
        pad = SDL_GameControllerOpen(e.cdevice.which);
      if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad &&
          !SDL_GameControllerGetAttached(pad)) {
        SDL_GameControllerClose(pad);
        pad = nullptr;
      }
      if (e.type == SDL_MOUSEMOTION && menu < 0) {
        g.yaw += e.motion.xrel * .0025f;
        g.pitch = std::clamp(g.pitch - e.motion.yrel * .0025f, -1.2f, 1.1f);
      }
      int key = -1, button = -1;
      if (e.type == SDL_KEYDOWN && !e.key.repeat)
        key = e.key.keysym.scancode;
      else if (e.type == SDL_CONTROLLERBUTTONDOWN && pad &&
               SDL_GameControllerFromInstanceID(e.cbutton.which) == pad)
        button = e.cbutton.button;
      else
        continue;
      if (key == SDL_SCANCODE_F11) {
        bool full = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
        SDL_SetWindowFullscreen(window,
                                full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
      } else if (key == SDL_SCANCODE_ESCAPE ||
                 button == SDL_CONTROLLER_BUTTON_START)
        pause(menu < 0);
      else if (menu >= 0) {
        if (key == SDL_SCANCODE_UP || key == SDL_SCANCODE_DOWN ||
            key == SDL_SCANCODE_W || key == SDL_SCANCODE_S ||
            button == SDL_CONTROLLER_BUTTON_DPAD_UP ||
            button == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
          menu ^= 1;
        if (button == SDL_CONTROLLER_BUTTON_B)
          pause(false);
        if (key == SDL_SCANCODE_RETURN || button == SDL_CONTROLLER_BUTTON_A) {
          if (menu == 1)
            running = false;
          else
            pause(false);
        }
      } else if (key == SDL_SCANCODE_SPACE || button == SDL_CONTROLLER_BUTTON_X)
        g.jump();
      else if (key == SDL_SCANCODE_E || button == SDL_CONTROLLER_BUTTON_A) {
        int wood = g.wood;
        g.interact();
        if (g.wood > wood)
          sound.collect();
      }
    }
    auto now = SDL_GetPerformanceCounter();
    float delta = float(now - last) / SDL_GetPerformanceFrequency();
    last = now;
    int w, h;
    SDL_GL_GetDrawableSize(window, &w, &h);
    int vw = std::min(w, h * 16 / 9), vh = std::min(h, w * 9 / 16);
    glViewport((w - vw) / 2, (h - vh) / 2, vw, vh);
    if (menu >= 0) {
      renderer.frame(g, fps, 0, wildlife, weather, Sky(g, weather), menu);
      SDL_GL_SwapWindow(window);
      SDL_Delay(30);
      continue;
    }
    elapsed += delta;
    ++frames;
    if (elapsed >= .5f) {
      fps = int(std::round(frames / elapsed));
      elapsed = 0;
      frames = 0;
    }
    float dt = std::min(delta, .1f);
    auto keys = SDL_GetKeyboardState(nullptr);
    auto axis = [&](SDL_GameControllerAxis a) {
      return pad ? SDL_GameControllerGetAxis(pad, a) / 32768.f : 0.f;
    };
    auto move = Stick::filter(axis(SDL_CONTROLLER_AXIS_LEFTX),
                              axis(SDL_CONTROLLER_AXIS_LEFTY), .18f);
    auto look = Stick::filter(axis(SDL_CONTROLLER_AXIS_RIGHTX),
                              axis(SDL_CONTROLLER_AXIS_RIGHTY), .16f, true);
    int forward = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
    int right = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
    bool sprint =
        keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT] ||
        (pad && SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B));
    int previousStep = int(g.bob / 3.141593f);
    live.tick(g, weather.rain, dt);
    g.tick(dt, forward ? forward : -move.y, right ? right : move.x, look.x,
           look.y, sprint);
    wildlife.tick(g, dt);
    weather.tick(dt, g);
    Sky sky(g, weather);
    bool step = g.landed || int(g.bob / 3.141593f) > previousStep;
    bool inside = Cottage::inside(g.pos);
    float fire =
        inside ? 1 - ramp(1, 7, dist(g.pos, Cottage::hearth))
               : std::min(1.f, g.fuel) * (1 - ramp(1, 9, dist(g.pos, g.fire)));
    sound.update(sky.night, wildlife.water, wildlife.frogs,
                 weather.rainSound() * (inside ? .32f : 1.f), fire, step,
                 weather.thunder);
    renderer.frame(g, fps, 0, wildlife, weather, sky);
    if (test) {
      if (glGetError() != GL_NO_ERROR || !renderer.chunks.visible)
        return 6;
      if (g.time > .25f) {
        // Sample the world before presentation, away from the HUD.
        unsigned pixels[256];
        glReadPixels(w / 2 - 128, h / 3, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                     pixels);
        if (glGetError() || std::all_of(pixels, pixels + 256, [&](unsigned p) {
              return p == pixels[0];
            }))
          return 8;
        return sound.blocks.load() ? 0 : 7;
      }
      SDL_Delay(10);
    }
    SDL_GL_SwapWindow(window);
  }
  if (pad)
    SDL_GameControllerClose(pad);
  return 0;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR args, int) {
  bool test = std::string_view(args) == "--smoke-test";
  SDL_SetMainReady();
  SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "1");
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0)
    return 1;
  SDL_InitSubSystem(SDL_INIT_AUDIO);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  auto window = SDL_CreateWindow("Mistvale", SDL_WINDOWPOS_CENTERED,
                                 SDL_WINDOWPOS_CENTERED, 1280, 720,
                                 SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                                     (test ? SDL_WINDOW_HIDDEN : 0));
  auto context = window ? SDL_GL_CreateContext(window) : nullptr;
  int result = context ? runGame(window, test) : 2;
  if (result && !test)
    SDL_ShowSimpleMessageBox(
        SDL_MESSAGEBOX_ERROR, "Mistvale",
        result == 3 ? "Failed to load game.lua"
                    : "OpenGL 2.1 required. Check your graphics driver.",
        window);
  if (context)
    SDL_GL_DeleteContext(context);
  if (window)
    SDL_DestroyWindow(window);
  SDL_Quit();
  return result;
}
