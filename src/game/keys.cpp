#include "game/keys.h"

#include <windows.h>

#include "core/log.h"
#include "game/hooks.h"
#include "game/menu_walk.h"

namespace {
KeyBox* keys;
HWND watched;
constexpr wchar_t kOwn[] = L"FullyAccessibleThrottling";  // where each window keeps its own procedure

LRESULT CALLBACK window(HWND w, UINT message, WPARAM code, LPARAM more) {
  // The menus that are walked as one list come first: there the arrow keys are neither the game's nor the explorer's.
  if (message == WM_KEYDOWN && menu_arrow_down((int)code, (more & (1 << 30)) != 0)) return 0;
  if (message == WM_KEYUP && menu_arrow_up((int)code)) return 0;
  const bool ours = message == WM_KEYDOWN ? keys->down((int)code, (more & (1 << 30)) != 0, GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0)
                    : message == WM_KEYUP ? keys->up((int)code)
                    : message == WM_CHAR  ? keys->character()
                                          : false;
  if (const Skip skip = message == WM_KEYDOWN ? keys->take_skip() : Skip::None; skip != Skip::None) spoken_line_skipped(skip == Skip::Scene);
  if (ours) return 0;
  if (message == WM_KEYDOWN && !(more & (1 << 30)) && (code == VK_LEFT || code == VK_RIGHT)) turn_key_pressed(code == VK_RIGHT);
  const auto game_window = reinterpret_cast<WNDPROC>(GetPropW(w, kOwn));
  if (!game_window) return DefWindowProcW(w, message, code, more);
  return IsWindowUnicode(w) ? CallWindowProcW(game_window, w, message, code, more) : CallWindowProcA(game_window, w, message, code, more);
}
}  // namespace

void watch_keys(KeyBox& box) {
  const HWND front = GetForegroundWindow();
  DWORD process = 0;
  if (front == watched || !GetWindowThreadProcessId(front, &process) || process != GetCurrentProcessId()) return;
  char kind[8]{};
  GetClassNameA(front, kind, sizeof kind);
  if (!strcmp(kind, "#32770")) return;  // a message box of Windows
  keys = &box;
  const bool wide = IsWindowUnicode(front);
  watched = front;
  if (GetPropW(front, kOwn)) return;  // back at a window seen before
  const LONG_PTR own = wide ? GetWindowLongPtrW(front, GWLP_WNDPROC) : GetWindowLongPtrA(front, GWLP_WNDPROC), ours = reinterpret_cast<LONG_PTR>(window);
  if (!SetPropW(front, kOwn, reinterpret_cast<HANDLE>(own))) return log_line("the keys of the game's window cannot be watched");
  if (!(wide ? SetWindowLongPtrW(front, GWLP_WNDPROC, ours) : SetWindowLongPtrA(front, GWLP_WNDPROC, ours))) log_line("the keys of the game's window cannot be watched");
}
