#pragma once
#include <algorithm>
#ifdef _WIN32
#include "desktop.h"
#else
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <android/asset_manager.h>
#endif
#include <atomic>
#include <cstdint>
#include <vector>

class ForestAudio {
  std::atomic<bool> pickupPending{false};
  std::vector<int16_t> pickup;
  unsigned pickupPos = ~0u;
  static constexpr int rate = 24000, block = 1024;
  using Clip = std::vector<int16_t>;
  Clip forest, wind, river, cricket, frog, frog2, guitar;
  Clip rainLoop, fireLoop, rumble, feet[4];
  std::atomic<float> rain{0}, fire{0};
  std::atomic<bool> stepPending{false}, thunderPending{false};
  float downpour = 0, crackle = 0;
  unsigned foot = 0, footPos = ~0u, thunderPos = ~0u;
#ifdef _WIN32
  SDL_AudioDeviceID device = 0;
#else
  SLObjectItf engine = nullptr, mix = nullptr, player = nullptr;
  SLPlayItf play = nullptr;
  SLAndroidSimpleBufferQueueItf queue = nullptr;
#endif
  int16_t buffers[2][block];
  int index = 0;
  std::atomic<float> night{0}, water{0}, nearFrog{0};
  float dark = 0, wet = 0, croak = 0;
  uint64_t cursor = 0, nextTune = rate * 10, nextChirp = rate * 2,
           nextFrog = rate * 3;
  unsigned seed = 13579;
  bool second = false;
  unsigned randomSeconds(int n) {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) % n;
  }
#ifdef _WIN32
  static bool load(void *, const char *path, Clip &dest) {
    auto bytes = resource(path);
    if (bytes.empty() || bytes.size() % 2)
      return false;
    dest.resize(bytes.size() / 2);
    memcpy(dest.data(), bytes.data(), bytes.size());
    return true;
  }
#else
  static bool load(AAssetManager *mgr, const char *path, Clip &dest) {
    auto asset = AAssetManager_open(mgr, path, AASSET_MODE_BUFFER);
    if (!asset)
      return false;
    int length = AAsset_getLength(asset);
    dest.resize(length / 2);
    bool ok = length > 0 && length % 2 == 0 &&
              AAsset_read(asset, dest.data(), length) == length;
    AAsset_close(asset);
    return ok;
  }
  static void callback(SLAndroidSimpleBufferQueueItf, void *context) {
    static_cast<ForestAudio *>(context)->fill();
  }
#endif
  void fill() {
    if (pickupPending.exchange(false))
      pickupPos = 0;
    auto &buf = buffers[index];
    index ^= 1;
    if (stepPending.exchange(false)) {
      foot = (foot + 1 + randomSeconds(3)) % 4;
      footPos = 0;
    }
    if (thunderPending.exchange(false))
      thunderPos = 0;
    float dr = (rain.load() - downpour) / block,
          dc = (fire.load() - crackle) / block;
    float dd = (night.load() - dark) / block, dw = (water.load() - wet) / block,
          df = (nearFrog.load() - croak) / block;
    for (auto &output : buf) {
      dark += dd;
      wet += dw;
      croak += df;
      downpour += dr;
      crackle += dc;
      float v = .58f * wind[cursor % wind.size()] +
                (.87f - .83f * dark) * forest[cursor % forest.size()] +
                .74f * wet * river[cursor % river.size()];
      v *= 1 - .62f * downpour;
      if (downpour > 0)
        v += downpour * rainLoop[cursor % rainLoop.size()];
      if (crackle > 0)
        v += crackle * fireLoop[cursor % fireLoop.size()];
      if (footPos < feet[foot].size())
        v += .78f * feet[foot][footPos++];
      if (thunderPos < rumble.size())
        v += .88f * rumble[thunderPos++];
      if (cursor >= nextChirp) {
        v += dark * .61f * cricket[cursor - nextChirp];
        if (cursor - nextChirp + 1 == cricket.size())
          nextChirp = cursor + rate / 2 + randomSeconds(rate * 2);
      }
      if (cursor >= nextFrog) {
        const Clip &call = second ? frog2 : frog;
        v += croak * (.32f + .38f * dark) * call[cursor - nextFrog];
        if (cursor - nextFrog + 1 == call.size()) {
          nextFrog = cursor + rate * (3 + randomSeconds(6));
          second = !second;
        }
      }
      if (cursor >= nextTune) {
        v += (.91f - .46f * downpour) * guitar[cursor - nextTune];
        if (cursor - nextTune + 1 == guitar.size())
          nextTune = cursor + rate * (48 + randomSeconds(40));
      }
      if (pickupPos < pickup.size())
        v += pickup[pickupPos++];
      output = int16_t(std::clamp(v * std::min(1.f, float(cursor) / rate),
                                  -32767.f, 32767.f));
      ++cursor;
    }
#ifndef _WIN32
    if ((*queue)->Enqueue(queue, buf, sizeof buf) == SL_RESULT_SUCCESS)
#endif
      ++blocks;
  }

public:
  void collect() { pickupPending = true; }
  std::atomic<unsigned> blocks{0};
#ifdef _WIN32
  bool init() {
    void *mgr = nullptr;
#else
  bool init(AAssetManager *mgr) {
#endif
    if (!load(mgr, "pickup.pcm", pickup))
      return false;
    if (!load(mgr, "rain.pcm", rainLoop) || !load(mgr, "fire.pcm", fireLoop) ||
        !load(mgr, "thunder.pcm", rumble))
      return false;
    for (int i = 0; i < 4; i++) {
      char name[] = "foot0.pcm";
      name[4] += i;
      if (!load(mgr, name, feet[i]))
        return false;
    }
    if (!load(mgr, "forest.pcm", forest) || !load(mgr, "wind.pcm", wind) ||
        !load(mgr, "river.pcm", river) || !load(mgr, "cricket.pcm", cricket) ||
        !load(mgr, "frog.pcm", frog) || !load(mgr, "frog2.pcm", frog2) ||
        !load(mgr, "guitar.pcm", guitar))
      return false;
#ifdef _WIN32
    SDL_AudioSpec spec{};
    spec.freq = rate;
    spec.channels = 1;
    spec.format = AUDIO_S16SYS;
    spec.samples = block;
    spec.userdata = this;
    spec.callback = [](void *ctx, Uint8 *stream, int len) {
      auto &self = *static_cast<ForestAudio *>(ctx);
      if (len != sizeof(self.buffers[0])) {
        memset(stream, 0, len);
        return;
      }
      self.fill();
      memcpy(stream, self.buffers[self.index ^ 1], len);
    };
    device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
    return device != 0;
#else
    SLEngineItf api;
    if (slCreateEngine(&engine, 0, nullptr, 0, nullptr, nullptr) ||
        (*engine)->Realize(engine, SL_BOOLEAN_FALSE) ||
        (*engine)->GetInterface(engine, SL_IID_ENGINE, &api) ||
        (*api)->CreateOutputMix(api, &mix, 0, nullptr, nullptr) ||
        (*mix)->Realize(mix, SL_BOOLEAN_FALSE))
      return false;
    SLDataLocator_AndroidSimpleBufferQueue loc{
        SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2};
    SLDataFormat_PCM pcm{SL_DATAFORMAT_PCM,
                         1,
                         rate * 1000,
                         16,
                         16,
                         SL_SPEAKER_FRONT_CENTER,
                         SL_BYTEORDER_LITTLEENDIAN};
    SLDataSource source{&loc, &pcm};
    SLDataLocator_OutputMix output{SL_DATALOCATOR_OUTPUTMIX, mix};
    SLDataSink sink{&output, nullptr};
    const SLInterfaceID id = SL_IID_ANDROIDSIMPLEBUFFERQUEUE;
    const SLboolean required = SL_BOOLEAN_TRUE;
    if ((*api)->CreateAudioPlayer(api, &player, &source, &sink, 1, &id,
                                  &required) ||
        (*player)->Realize(player, SL_BOOLEAN_FALSE) ||
        (*player)->GetInterface(player, id, &queue) ||
        (*queue)->RegisterCallback(queue, callback, this) ||
        (*player)->GetInterface(player, SL_IID_PLAY, &play))
      return false;
    fill();
    fill();
    return blocks == 2;
#endif
  }
  void active(bool on) {
#ifdef _WIN32
    if (device)
      SDL_PauseAudioDevice(device, !on);
#else
    if (play)
      (*play)->SetPlayState(play,
                            on ? SL_PLAYSTATE_PLAYING : SL_PLAYSTATE_PAUSED);
#endif
  }
  void update(float n, float w, float f, float rainfall, float flame, bool step,
              bool thunder) {
    rain = rainfall;
    fire = flame;
    if (step)
      stepPending = true;
    if (thunder)
      thunderPending = true;
    night = n;
    water = w;
    nearFrog = f;
  }
  ~ForestAudio() {
#ifdef _WIN32
    if (device)
      SDL_CloseAudioDevice(device);
#else
    if (player)
      (*player)->Destroy(player);
    if (mix)
      (*mix)->Destroy(mix);
    if (engine)
      (*engine)->Destroy(engine);
#endif
  }
};
