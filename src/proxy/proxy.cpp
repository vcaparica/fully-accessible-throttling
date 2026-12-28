// Stands in for the system's version.dll: every function is passed on to the real one.
#include <windows.h>

#include <mutex>

namespace {
constexpr const char* kNames[] = {
    "GetFileVersionInfoA",
    "GetFileVersionInfoByHandle",
    "GetFileVersionInfoExA",
    "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA",
    "GetFileVersionInfoSizeExA",
    "GetFileVersionInfoSizeExW",
    "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW",
    "VerFindFileA",
    "VerFindFileW",
    "VerInstallFileA",
    "VerInstallFileW",
    "VerLanguageNameA",
    "VerLanguageNameW",
    "VerQueryValueA",
    "VerQueryValueW",
};
constexpr int kCount = sizeof kNames / sizeof *kNames;
FARPROC real[kCount];
std::once_flag once;
}  // namespace

extern "C" void __cdecl load_real_version_dll() {
  std::call_once(once, [] {
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH - 16);
    wcscpy_s(path + n, MAX_PATH - n, L"\\version.dll");
    HMODULE dll = LoadLibraryW(path);
    for (int i = 0; i < kCount; i++) real[i] = GetProcAddress(dll, kNames[i]);
  });
}

// clang-format off
#define FORWARD(n)                                    \
  extern "C" __declspec(naked) void forward_##n() {   \
    __asm { pushad }                                  \
    __asm { call load_real_version_dll }              \
    __asm { popad }                                   \
    __asm { jmp dword ptr [real + n * 4] }            \
  }
// clang-format on
FORWARD(0)
FORWARD(1)
FORWARD(2)
FORWARD(3)
FORWARD(4)
FORWARD(5)
FORWARD(6)
FORWARD(7)
FORWARD(8)
FORWARD(9)
FORWARD(10)
FORWARD(11)
FORWARD(12)
FORWARD(13)
FORWARD(14)
FORWARD(15)
FORWARD(16)
