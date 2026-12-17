#pragma once
#include "cottage.h"
#include "fauna.h"
#include "sky.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <android/native_window.h>
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "Mistvale", __VA_ARGS__)

const char *vert = R"(
attribute vec3 p,c,normal;
uniform vec3 fogColor,ambient,directLight,lightDir;
uniform vec3 eye;
uniform vec4 rot;
uniform int mode;
uniform float flame;
uniform float fogDistance;
varying vec3 color;
void main(){
 if(mode!=1){
   vec3 d=p-eye;
   float z=dot(d.xz,rot.xy);
   vec3 v=vec3(dot(d.xz,vec2(rot.y,-rot.x)),d.y*rot.w-z*rot.z,z*rot.w+d.y*rot.z);
   gl_Position=vec4(v.xy*vec2(.96,1.70667),v.z*1.002-.16,v.z);
   float fog=.87*smoothstep(3.,fogDistance,length(d));
   vec3 lit=c*(ambient+directLight*max(0.,dot(normal,lightDir)));
   lit+=vec3(1.,.42,.09)*flame*max(0.,1.-length(p-vec3(0.,1.,5.))*.28);
   if(p.z < -8.6 && p.z > -15.1 && abs(p.x)<4.2 && p.y>2.65 && p.y<6.1){
     float hearth=max(0.,1.-length(p-vec3(0.,3.55,-14.1))*.18);
     lit+=vec3(1.,.48,.13)*hearth*hearth*.92+c*vec3(.29,.19,.09);
     if(c.r>.93 && c.g>.59)lit=max(lit,c);
   }
   color=mix(mode==2?c:lit,fogColor,fog);
 }else{
   gl_Position=vec4(p,1.);
   color=c;
 }
})";
const char *frag = R"(
precision mediump float;
varying vec3 color;
void main(){gl_FragColor=vec4(color,1.);}
)";
void hud(Mesh &m, const Game &g, int fps, int step, int menu) {
  auto rect = [&](float x, float y, float w, float h, int c) {
    V p{x / 480 - 1, 1 - y / 270, 0}, a{w / 480, 0, 0}, b{0, -h / 270, 0};
    m.quad(p, p + a, p + a + b, p + b, rgb(c));
  };
  auto text = [&](int x, int y, const char *s, int col) {
    const char *chars = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const unsigned glyphs[] = {
        0x75557, 0x26227, 0x71747, 0x71717, 0x55711, 0x74717, 0x74757, 0x71111,
        0x75757, 0x75717, 0x25755, 0x65656, 0x74447, 0x65556, 0x74647, 0x74644,
        0x74557, 0x55755, 0x72227, 0x11157, 0x55655, 0x44447, 0x57755, 0x57775,
        0x75557, 0x75744, 0x75573, 0x75765, 0x74717, 0x72222, 0x55557, 0x55552,
        0x55775, 0x55255, 0x55222, 0x71247};
    for (; *s; s++, x += 12) {
      auto a = strchr(chars, *s);
      if (!a)
        continue;
      for (int j = 0; j < 5; j++)
        for (int i = 0; i < 3; i++)
          if (glyphs[a - chars] & (1 << (18 - j * 4 - i)))
            rect(x + i * 3, y + j * 3, 3, 3, col);
    }
  };
  if (menu >= 0) {
    constexpr int gold = 0xffcd78, ink = 0x17212b, cream = 0xffefd0;
    auto label = [&](const char32_t *word, int y, int scale, int color) {
      constexpr char32_t letters[] = U"ПАУЗРОДЛЖИТЬВЫХ";
      constexpr unsigned char font[][7] = {
          {31, 17, 17, 17, 17, 17, 17}, {14, 17, 17, 31, 17, 17, 17},
          {17, 17, 17, 15, 1, 1, 14},   {30, 1, 1, 14, 1, 1, 30},
          {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 17, 17, 14},
          {14, 10, 10, 10, 10, 31, 17}, {15, 9, 9, 9, 9, 9, 17},
          {21, 21, 21, 14, 21, 21, 21}, {17, 17, 19, 21, 25, 17, 17},
          {31, 4, 4, 4, 4, 4, 4},       {16, 16, 16, 30, 17, 17, 30},
          {30, 17, 17, 30, 17, 17, 30}, {17, 17, 17, 29, 21, 21, 29},
          {17, 17, 10, 4, 10, 17, 17}};
      int n = 0;
      while (word[n])
        ++n;
      int x = 480 - (6 * n - 1) * scale / 2;
      for (; *word; ++word, x += 6 * scale) {
        int k = 0;
        while (letters[k] && letters[k] != *word)
          ++k;
        if (!letters[k])
          continue;
        for (int i = 0; i < 7; i++)
          for (int j = 0; j < 5; j++)
            if (font[k][i] & (16 >> j))
              rect(x + j * scale, y + i * scale, scale, scale, color);
      }
    };
    rect(298, 131, 364, 288, 0x10151c);
    rect(298, 126, 364, 286, gold);
    rect(300, 128, 360, 282, ink);
    text(434, 151, "MISTVALE", gold);
    label(U"ПАУЗА", 183, 5, cream);
    for (int i = 0; i < 2; i++) {
      int y = 243 + i * 64;
      rect(326, y, 308, 52, i == menu ? gold : 0x293744);
      label(i ? U"ВЫХОД" : U"ПРОДОЛЖИТЬ", y + 16, 3, i == menu ? ink : cream);
    }
    text(391, 377, "A  OK     B  ESC", cream);
    return;
  }
  char counter[16];
  snprintf(counter, sizeof counter, "%3d FPS", fps);
  rect(819, 32, 106, 30, 0x21222c);
  text(831, 40, counter, fps >= 50 ? 0xb9ed96 : 0xffc767);
  rect(35, 32, 214, 44, 0x21222c);
  text(46, 39, "HEAT", 0xffebcc);
  char wood[16];
  snprintf(wood, sizeof wood, "WOOD %d", g.wood);
  text(145, 39, wood, g.pickups.empty() ? 0xffd379 : 0xffffff);
  for (auto pickup : g.pickups) {
    float t = pickup.age / .72f;
    for (int i = 0; i < 10; i++) {
      float a = i * 2.4f;
      float r = 8 + 25 * t;
      rect(226 + r * cosf(a), 45 + r * sinf(a) - 10 * t, 4 * (1 - t),
           4 * (1 - t), 0xffcf61);
    }
  }
  rect(46, 61, 192, 6, 0x554149);
  rect(46, 61, 1.92f * g.heat, 6, g.heat < 25 ? 0xff4433 : 0xf68b43);
  if (g.fuel > 0)
    rect(46, 70, 1.92f * g.fuel, 3, 0xffda73);
  rect(478, 268, 4, 4, 0xffffff);
  const char *msg = g.canBurn()       ? "A  ADD WOOD"
                    : g.nearby() >= 0 ? "A  TAKE WOOD"
                    : g.warming()     ? "WARMING"
                    : g.wood          ? "RETURN TO FIRE"
                                      : "FIND WOOD";
  if (g.atDoor())
    msg = !g.doorOpen                              ? "A  OPEN DOOR"
          : fabsf(g.pos.z - Cottage::front) > .55f ? "A  CLOSE DOOR"
                                                   : "DOORWAY";
  if (fabsf(g.pos.x) > 33.8f || fabsf(g.pos.z) > 33.8f)
    msg = "VALLEY EDGE";
  if (step)
    msg = step == 1 ? "RIGHT STICK   PUSH RIGHT" : "RIGHT STICK   PUSH UP";
  int w = strlen(msg) * 12;
  rect(468 - w / 2, 459, w + 24, 35, 0x21222c);
  text(481 - w / 2, 469, msg, 0xffdf96);
}
struct Renderer {
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLSurface surface = EGL_NO_SURFACE;
  EGLContext context = EGL_NO_CONTEXT;
  GLuint program = 0, buffer = 0, normals = 0;
  int count = 0, mode = 0;
  int requestedInterval = -1;
  bool init(ANativeWindow *window, const Game &g) {
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(display, nullptr, nullptr))
      return false;
    EGLConfig config;
    EGLint n, fmt;
    EGLint attrs[] = {EGL_SURFACE_TYPE,
                      EGL_WINDOW_BIT,
                      EGL_RENDERABLE_TYPE,
                      EGL_OPENGL_ES2_BIT,
                      EGL_RED_SIZE,
                      8,
                      EGL_GREEN_SIZE,
                      8,
                      EGL_BLUE_SIZE,
                      8,
                      EGL_DEPTH_SIZE,
                      16,
                      EGL_NONE};
    if (!eglChooseConfig(display, attrs, &config, 1, &n) || !n)
      return false;
    eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &fmt);
    if (ANativeWindow_setBuffersGeometry(window, 1920, 1080, fmt) != 0) {
      LOG("Failed to configure 1920x1080 window buffers");
      return false;
    }
    surface = eglCreateWindowSurface(display, config, window, nullptr);
    EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctx);
    if (!eglMakeCurrent(display, surface, surface, context))
      return false;
    EGLint minimum = -1, maximum = -1;
    eglGetConfigAttrib(display, config, EGL_MIN_SWAP_INTERVAL, &minimum);
    eglGetConfigAttrib(display, config, EGL_MAX_SWAP_INTERVAL, &maximum);
    LOG("EGL swap interval range %d..%d", minimum, maximum);
    EGLint w, h;
    eglQuerySurface(display, surface, EGL_WIDTH, &w);
    eglQuerySurface(display, surface, EGL_HEIGHT, &h);
    glViewport(0, 0, w, h);
    program = glCreateProgram();
    auto attach = [&](GLenum type, const char *src) {
      GLuint s = glCreateShader(type);
      glShaderSource(s, 1, &src, nullptr);
      glCompileShader(s);
      char log[512] = {};
      glGetShaderInfoLog(s, 511, nullptr, log);
      if (log[0])
        LOG("%s", log);
      glAttachShader(program, s);
      glDeleteShader(s);
    };
    attach(GL_VERTEX_SHADER, vert);
    attach(GL_FRAGMENT_SHADER, frag);
    glBindAttribLocation(program, 0, "p");
    glBindAttribLocation(program, 1, "c");
    glBindAttribLocation(program, 2, "normal");
    glLinkProgram(program);
    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
      return false;
    glUseProgram(program);
    mode = glGetUniformLocation(program, "mode");
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    Mesh m = landscape(g);
    Cottage::build(m);
    count = m.size();
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(Vertex), m.data(),
                 GL_STATIC_DRAW);
    // Keep the static world normals on the GPU throughout the cycle.
    std::vector<V> faces;
    faces.reserve(count);
    for (int i = 0; i < count; i += 3) {
      V u = m[i + 1].p + m[i].p * (-1), v = m[i + 2].p + m[i].p * (-1);
      V n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
      float length = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
      if (length > 0)
        n = n * ((n.y < 0 ? -1.f : 1.f) / length);
      faces.insert(faces.end(), 3, n);
    }
    glGenBuffers(1, &normals);
    glBindBuffer(GL_ARRAY_BUFFER, normals);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(V), faces.data(),
                 GL_STATIC_DRAW);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(V), nullptr);
    LOG("%s %dx%d triangles %d", glGetString(GL_RENDERER), w, h, count / 3);
    return true;
  }
  void close() {
    if (display != EGL_NO_DISPLAY) {
      eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      if (context)
        eglDestroyContext(display, context);
      if (surface)
        eglDestroySurface(display, surface);
      eglTerminate(display);
    }
    *this = Renderer{};
  }
  void draw(GLuint vbo, const Vertex *data, int size) {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), data);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void *)((uintptr_t)data + sizeof(V)));
    glDrawArrays(GL_TRIANGLES, 0, size);
  }
  void frame(const Game &g, int fps, int step, const Wildlife &wildlife,
             const Weather &weather, const Sky &lighting, int menu = -1) {
    int interval = g.rules.vsync ? 1 : 0;
    if (interval != requestedInterval) {
      requestedInterval = interval;
      if (eglSwapInterval(display, interval))
        LOG("EGL requested swap interval %d", interval);
      else
        LOG("EGL swap interval %d failed: %x", interval, eglGetError());
    }
    glClearColor(lighting.fog.x, lighting.fog.y, lighting.fog.z, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glUniform1i(mode, 1);
    Mesh sky = lighting.mesh(g);
    weather.lightning(sky, g);
    draw(0, sky.data(), sky.size());
    glUniform1i(mode, 0);
    glEnable(GL_DEPTH_TEST);
    glUniform4f(glGetUniformLocation(program, "rot"), sinf(g.yaw), cosf(g.yaw),
                sinf(g.pitch), cosf(g.pitch));
    glUniform3f(glGetUniformLocation(program, "eye"), g.pos.x, g.eyeY(),
                g.pos.z);
    glUniform1f(glGetUniformLocation(program, "flame"),
                g.fuel > 0 ? .83f + .13f * sinf(g.time * 14) : 0);
    glUniform1f(glGetUniformLocation(program, "fogDistance"), g.rules.fog);
    auto uniform = [&](const char *name, V v) {
      glUniform3f(glGetUniformLocation(program, name), v.x, v.y, v.z);
    };
    uniform("fogColor", lighting.fog);
    uniform("ambient", lighting.ambient);
    uniform("directLight", lighting.direct);
    uniform("lightDir", lighting.light);
    glEnableVertexAttribArray(2);
    draw(buffer, nullptr, count);
    glDisableVertexAttribArray(2);
    glVertexAttrib3f(2, 0, 1, 0);
    Mesh props = objects(g);
    Cottage::animate(props, g);
    wildlife.draw(props, g);
    draw(0, props.data(), props.size());
    if (!g.pickups.empty()) {
      Mesh sparks;
      V right{cosf(g.yaw), 0, -sinf(g.yaw)};
      for (auto pickup : g.pickups) {
        float t = pickup.age;
        V base = land(pickup.location) + V{0, .4f, 0};
        for (int i = 0; i < 26; i++) {
          float a = i * 2.4f, speed = .4f + .15f * (i % 7);
          V p =
              base + V{cosf(a) * speed * t, t * (3.3f + .36f * (i % 6) - 5 * t),
                       sinf(a) * speed * t};
          float size = (.025f + .008f * (i % 4)) * (1 - t / .72f);
          V u = right * size, v{0, size * 1.65f, 0};
          sparks.quad(p + u, p + v, p + u * (-1), p + v * (-1),
                      rgb(i % 3 ? 0xffbe40 : 0xfff4bc));
        }
      }
      glUniform1i(mode, 2);
      draw(0, sparks.data(), sparks.size());
      glUniform1i(mode, 0);
    }
    if (weather.rain > 0) {
      Mesh drops;
      weather.drops(drops, g);
      if (!drops.empty()) {
        glEnable(GL_BLEND);
        glBlendColor(0, 0, 0, .39f);
        glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
        glDepthMask(GL_FALSE);
        draw(0, drops.data(), drops.size());
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
      }
    }
    glUniform1i(mode, 1);
    glDisable(GL_DEPTH_TEST);
    Mesh ui;
    if (menu >= 0) {
      ui.quad({-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}, rgb(0x080f1c));
      glEnable(GL_BLEND);
      glBlendColor(0, 0, 0, .6f);
      glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
      draw(0, ui.data(), ui.size());
      glDisable(GL_BLEND);
      ui.clear();
    }
    hud(ui, g, fps, step, menu);
    draw(0, ui.data(), ui.size());
    eglSwapBuffers(display, surface);
  }
};
