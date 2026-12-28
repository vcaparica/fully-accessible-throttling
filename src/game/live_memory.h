#pragma once
#include <windows.h>

#include "game/addresses.h"
#include "game/game_state.h"

// Reads the running game. A bad address gives false, never a crash.
struct LiveMemory : Memory {
  static uint8_t* at(uint32_t va) {
    static uint8_t* const base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    return base + (va - addr::kImageBase);
  }
  bool read(uint32_t va, void* out, size_t n) const override { return copy(at(va), out, n); }
  bool read_pointer(uint32_t p, void* out, size_t n) const override {
    return copy(reinterpret_cast<const void*>(p), out, n);
  }
  uint32_t moved_by() const override { return reinterpret_cast<uint32_t>(at(addr::kImageBase)) - addr::kImageBase; }

 private:
  static bool copy(const void* from, void* out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), from, out, n, &got) && got == n;
  }
};
