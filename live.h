#pragma once
#include "game.h"
#ifdef _WIN32
#include "desktop.h"
#define LUA_LOG SDL_Log
#else
#include <android/asset_manager.h>
#include <android/log.h>
#include <android/native_activity.h>
#define LUA_LOG(...)                                                           \
  __android_log_print(ANDROID_LOG_INFO, "Mistvale", __VA_ARGS__)
#endif
#include <cstdlib>
#include <cstring>
#include <lua.hpp>
#include <memory>
#include <string>

class LiveScript {
  struct VM {
    size_t bytes = 0;
    static void *allocate(void *context, void *p, size_t old, size_t size) {
      auto &used = *static_cast<size_t *>(context);
      if (!p)
        old = 0;
      if (!size) {
        free(p);
        used -= old;
        return nullptr;
      }
      if (used - old + size > 512 * 1024)
        return nullptr;
      void *q = realloc(p, size);
      if (q)
        used = used - old + size;
      return q;
    }
    lua_State *L = lua_newstate(allocate, &bytes);
    ~VM() {
      if (L)
        lua_close(L);
    }
    static void limit(lua_State *state, lua_Debug *) {
      luaL_error(state, "instruction limit");
    }
    bool call(int args, int returns) {
      lua_sethook(L, limit, LUA_MASKCOUNT, 25000);
      return lua_pcall(L, args, returns, 0) == LUA_OK;
    }
    const char *error() {
      if (L && lua_gettop(L) > 0 && lua_type(L, -1) == LUA_TSTRING)
        return lua_tostring(L, -1);
      return "expected function or invalid return values";
    }
    bool load(const std::string &code) {
      if (!L)
        return false;
      luaL_requiref(L, "math", luaopen_math, 1);
      lua_pop(L, 1);
      return luaL_loadbufferx(L, code.data(), code.size(), "@game.lua", "t") ==
                 LUA_OK &&
             call(0, 1) && lua_isfunction(L, 1);
    }
    bool evaluate(const Game &g, float rain, Rules &result) {
      lua_pushvalue(L, 1);
      lua_pushboolean(L, g.warming());
      lua_pushboolean(L, Cottage::inside(g.pos));
      lua_pushnumber(L, rain);
      lua_pushnumber(L, g.heat);
      lua_pushinteger(L, g.wood);
      lua_pushnumber(L, g.time);
      if (!call(6, 18) || !lua_isboolean(L, 19))
        return false;
      result.vsync = lua_toboolean(L, 19);
      unsigned used = 0;
      for (int j = 0; j < 4; j++) {
        if (!lua_isinteger(L, 10 + j))
          return false;
        auto axis = lua_tointeger(L, 10 + j);
        if (!axis || axis < -4 || axis > 4)
          return false;
        unsigned bit = 1u << std::abs(int(axis));
        if (used & bit)
          return false;
        used |= bit;
        result.axes[j] = int(axis);
      }
      auto number = [&](int i, float lo, float hi, float &dest) {
        if (lua_type(L, i) != LUA_TNUMBER)
          return false;
        dest = lua_tonumber(L, i);
        return dest >= lo && dest <= hi;
      };
      if (!number(14, 2, 10, result.jumpSpeed) ||
          !number(15, 8, 35, result.gravity))
        return false;
      unsigned keys = 0;
      for (int j = 0; j < 3; j++) {
        if (!lua_isinteger(L, 16 + j))
          return false;
        auto code = lua_tointeger(L, 16 + j);
        if (code < 304 || code > 311)
          return false;
        unsigned bit = 1u << (code - 304);
        if (keys & bit)
          return false;
        keys |= bit;
        result.buttons[j] = int(code);
      }
      if (!number(2, .1f, 20, result.walk) || !number(3, .1f, 30, result.run) ||
          !number(4, .05f, 10, result.turn) ||
          !number(5, .05f, 10, result.look) ||
          !number(6, 5, 86400, result.day) || !number(7, 5, 150, result.fog) ||
          lua_type(L, 8) != LUA_TSTRING ||
          !number(9, -100, 100, result.heatRate))
        return false;
      const char *modes[] = {"auto", "clear", "rain", "storm"};
      int i = 0;
      while (i < 4 && strcmp(lua_tostring(L, 8), modes[i]))
        ++i;
      if (i == 4)
        return false;
      result.weather = i;
      lua_settop(L, 1);
      return true;
    }
  };
  std::unique_ptr<VM> current, previous;
  static constexpr size_t maxSize = 32768;
#ifndef _WIN32
  std::string path;
  float untilCheck = 0;
#endif
  bool install(const std::string &code, Game &g, float rain) {
    auto candidate = std::make_unique<VM>();
    Rules rules;
    if (code.size() > maxSize || !candidate->load(code) ||
        !candidate->evaluate(g, rain, rules)) {
      LUA_LOG("Lua rejected: %.200s", candidate->error());
      return false;
    }
    previous = std::move(current);
    current = std::move(candidate);
    g.rules = rules;
    LUA_LOG(
        "Lua applied walk %.2f run %.2f fog %.1f weather %d time %.2f wood %d",
        rules.walk, rules.run, rules.fog, rules.weather, g.time, g.wood);
    return true;
  }

public:
#ifdef _WIN32
  bool init(Game &g) {
    return install(std::string(resource("game.lua")), g, 0);
  }
#else
  void init(ANativeActivity *activity, Game &g) {
    path = std::string(activity->internalDataPath) + "/reload.lua";
    auto file = AAssetManager_open(activity->assetManager, "game.lua",
                                   AASSET_MODE_BUFFER);
    if (!file) {
      LUA_LOG("Lua missing game.lua");
      return;
    }
    std::string code(AAsset_getLength(file), ' ');
    if (AAsset_read(file, code.data(), code.size()) == int(code.size()))
      install(code, g, 0);
    AAsset_close(file);
  }
#endif
  void tick(Game &g, float rain, float dt) {
#ifndef _WIN32
    untilCheck -= dt;
    if (untilCheck <= 0) {
      untilCheck = .2f;
      if (auto file = fopen(path.c_str(), "rb")) {
        remove(path.c_str());
        std::string code(maxSize + 1, ' ');
        code.resize(fread(code.data(), 1, code.size(), file));
        fclose(file);
        if (install(code, g, rain))
          return;
      }
    }
#endif
    Rules next;
    while (current) {
      if (current->evaluate(g, rain, next)) {
        g.rules = next;
        return;
      }
      LUA_LOG("Lua rollback: %.200s", current->error());
      current = std::move(previous);
    }
    g.rules = Rules{};
  }
};
