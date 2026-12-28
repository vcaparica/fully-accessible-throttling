#pragma once
#include <cstring>
#include <map>

#include "game/game_state.h"

// Memory with only what a test put there; reading anything else fails.
struct FakeMemory : Memory {
  std::map<uint32_t, uint8_t> bytes;
  template <class T> void put(uint32_t va, T v) {
    uint8_t b[sizeof(T)];
    std::memcpy(b, &v, sizeof v);
    for (size_t i = 0; i < sizeof v; i++) bytes[va + (uint32_t)i] = b[i];
  }
  bool read(uint32_t va, void* out, size_t n) const override {
    for (size_t i = 0; i < n; i++) {
      auto it = bytes.find(va + (uint32_t)i);
      if (it == bytes.end()) return false;
      static_cast<uint8_t*>(out)[i] = it->second;
    }
    return true;
  }
  bool read_pointer(uint32_t p, void* out, size_t n) const override { return read(p, out, n); }
};
