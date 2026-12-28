// The installer's window: a line of status and four buttons. What they do is in logic.cpp.
//   /dir FOLDER   use this folder as the game's, without looking in Steam
//   /lang en|pt   the window's language, whatever Windows is set to
#include <windows.h>

#include <shellapi.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <winhttp.h>

#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "ids.h"
#include "logic.h"
#include "words.h"

namespace fs = std::filesystem;

namespace {

constexpr wchar_t kHost[] = L"api.github.com";
constexpr wchar_t kLatest[] = L"/repos/vcaparica/fully-accessible-throttling/releases/latest";
constexpr wchar_t kPage[] = L"https://github.com/vcaparica/fully-accessible-throttling/releases/latest";
constexpr UINT kAnswer = WM_APP + 1;  // the update check is over; lParam is a std::string* with GitHub's answer
constexpr int kTimeout = 8000;        // milliseconds, for each step of the connection

const Words* words = &kEnglish;
std::optional<fs::path> game;  // the game's folder, once known

std::wstring wide(std::string_view s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
  return w;
}

const std::wstring kVersion = wide(SETUP_VERSION);

// A sentence with %1, %2 and %3 filled in.
std::wstring say(const wchar_t* sentence, const std::wstring& a = {}, const std::wstring& b = {}, const std::wstring& c = {}) {
  std::wstring out;
  for (const wchar_t* p = sentence; *p; ++p) {
    if (*p == L'%' && p[1] >= L'1' && p[1] <= L'3') {
      out += p[1] == L'1' ? a : p[1] == L'2' ? b : c;
      ++p;
    } else {
      out += *p;
    }
  }
  return out;
}

int box(HWND window, const std::wstring& text, UINT kind) {
  return MessageBoxW(window, text.c_str(), say(words->title, kVersion).c_str(), kind);
}
void tell(HWND window, const std::wstring& text) { box(window, text, MB_OK | MB_ICONINFORMATION); }
void warn(HWND window, const std::wstring& text) { box(window, text, MB_OK | MB_ICONWARNING); }
bool ask(HWND window, const std::wstring& text) { return box(window, text, MB_YESNO | MB_ICONQUESTION) == IDYES; }

std::optional<fs::path> registry_folder(HKEY root, const wchar_t* key, const wchar_t* value) {
  wchar_t text[1024];
  DWORD size = sizeof(text);
  if (RegGetValueW(root, key, value, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, nullptr, text, &size) != ERROR_SUCCESS) return {};
  if (!text[0]) return {};
  return fs::path(text).make_preferred();  // Steam writes its folder with forward slashes
}

std::vector<fs::path> steam_folders() {
  std::vector<fs::path> found;
  if (auto p = registry_folder(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath")) found.push_back(*p);
  if (auto p = registry_folder(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath")) found.push_back(*p);
  return found;
}

bool game_is_running() {
  const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (all == INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W one{};
  one.dwSize = sizeof(one);
  bool running = false;
  for (BOOL more = Process32FirstW(all, &one); more && !running; more = Process32NextW(all, &one))
    running = _wcsicmp(one.szExeFile, L"Throttle.exe") == 0;
  CloseHandle(all);
  return running;
}

// The files of the mod, which are inside this program.
std::optional<std::vector<setup::File>> packed_files() {
  const auto resource = [](int number) -> std::optional<std::span<const std::byte>> {
    const HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(number), RT_RCDATA);
    if (!found) return {};
    const HGLOBAL loaded = LoadResource(nullptr, found);
    if (!loaded) return {};
    return std::span(static_cast<const std::byte*>(LockResource(loaded)), SizeofResource(nullptr, found));
  };
  const auto list = resource(IDR_LIST);
  if (!list) return {};
  std::string_view text(reinterpret_cast<const char*>(list->data()), list->size());
  std::vector<setup::File> files;
  while (!text.empty()) {
    const auto end = text.find('\n');
    auto line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    const auto tab = line.find('\t');
    if (tab == std::string_view::npos) continue;
    const auto bytes = resource(atoi(std::string(line.substr(0, tab)).c_str()));
    if (!bytes) return {};
    files.push_back({fs::path(wide(line.substr(tab + 1))), *bytes});
  }
  if (files.empty()) return {};
  return files;
}

std::optional<fs::path> pick_folder(HWND window) {
  std::optional<fs::path> picked;
  IFileOpenDialog* dialog = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return {};
  DWORD options = 0;
  dialog->GetOptions(&options);
  dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
  dialog->SetTitle(words->pick_title);
  if (SUCCEEDED(dialog->Show(window))) {
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->GetResult(&item))) {
      PWSTR path = nullptr;
      if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        picked = fs::path(path);
        CoTaskMemFree(path);
      }
      item->Release();
    }
  }
  dialog->Release();
  return picked;
}

std::wstring status() {
  if (!game) return words->no_game;
  const auto folder = game->wstring();
  switch (setup::state_of(*game)) {
    case setup::State::NoGame: return words->no_game;
    case setup::State::Clean: return say(words->clean, folder);
    case setup::State::Foreign: return say(words->foreign, folder);
    case setup::State::Ours: break;
  }
  const auto has = setup::installed_version(*game);
  if (has.empty()) return say(words->installed_plain, folder, {}, kVersion);
  if (setup::compare_versions(has, SETUP_VERSION) != 0) return say(words->installed_older, folder, wide(has), kVersion);
  return say(words->installed, folder, wide(has));
}

// Only when it has changed: setting the text again would make a screen reader lose its place in it.
void show_status(HWND window) {
  const auto now = status();
  wchar_t shown[2048] = L"";
  GetDlgItemTextW(window, IDC_STATUS, shown, 2048);
  if (now != shown) SetDlgItemTextW(window, IDC_STATUS, now.c_str());
}

// Makes sure the game's folder is known, asking for it if Steam did not tell.
bool have_game(HWND window) {
  if (game && setup::state_of(*game) != setup::State::NoGame) return true;
  tell(window, words->ask_folder);
  const auto picked = pick_folder(window);
  if (!picked) return false;
  if (setup::state_of(*picked) == setup::State::NoGame) {
    warn(window, words->not_the_game);
    return false;
  }
  game = picked;
  show_status(window);
  return true;
}

void install(HWND window) {
  if (!have_game(window)) return;
  if (game_is_running()) return warn(window, words->running);
  const auto files = packed_files();
  if (!files) return warn(window, words->damaged);
  if (!setup::supported_build(*game) && !ask(window, words->other_build)) return;
  if (setup::state_of(*game) == setup::State::Foreign && !ask(window, words->replace_foreign)) return;
  const auto done = setup::install(*game, *files, SETUP_VERSION);
  show_status(window);
  if (done.ok) tell(window, words->install_done);
  else warn(window, say(words->cannot_write, done.failed_at.wstring()));
}

void uninstall(HWND window) {
  if (!have_game(window)) return;
  if (!setup::mod_present(*game)) return tell(window, words->not_installed);
  if (game_is_running()) return warn(window, words->running);
  if (!ask(window, say(words->ask_uninstall, game->wstring()))) return;
  const auto done = setup::uninstall(*game);
  show_status(window);
  if (done.ok) tell(window, words->uninstall_done);
  else warn(window, say(words->cannot_write, done.failed_at.wstring()));
}

// GitHub's answer about the newest release, or an empty text. Runs on a thread of its own.
std::string ask_github() {
  std::string answer;
  const HINTERNET session = WinHttpOpen(L"FullyAccessibleThrottling-Setup", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session) return answer;
  WinHttpSetTimeouts(session, kTimeout, kTimeout, kTimeout, kTimeout);
  const HINTERNET server = WinHttpConnect(session, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
  const HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", kLatest, nullptr, WINHTTP_NO_REFERER,
                                                         WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                                   : nullptr;
  DWORD code = 0, size = sizeof(code);
  if (request && WinHttpSendRequest(request, L"Accept: application/vnd.github+json\r\n", static_cast<DWORD>(-1),
                                    WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
      WinHttpReceiveResponse(request, nullptr) &&
      WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                          &code, &size, WINHTTP_NO_HEADER_INDEX) &&
      code == 200) {
    char part[4096];
    DWORD got = 0;
    // An answer about one release is a few thousand letters. More than a million is not one.
    while (WinHttpReadData(request, part, sizeof(part), &got) && got && answer.size() < 1'000'000) answer.append(part, got);
  }
  if (request) WinHttpCloseHandle(request);
  if (server) WinHttpCloseHandle(server);
  WinHttpCloseHandle(session);
  return answer;
}

void enable_buttons(HWND window, bool on) {
  for (int id : {IDC_INSTALL, IDC_UNINSTALL, IDC_UPDATES}) EnableWindow(GetDlgItem(window, id), on);
}

void check_updates(HWND window) {
  // Focus first: a disabled button that holds the focus leaves the keyboard nowhere.
  SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(window, IDC_STATUS)), TRUE);
  enable_buttons(window, false);
  SetDlgItemTextW(window, IDC_STATUS, words->checking);
  std::thread([window] {
    auto* answer = new std::string(ask_github());
    if (!PostMessageW(window, kAnswer, 0, reinterpret_cast<LPARAM>(answer))) delete answer;
  }).detach();
}

void updates_answered(HWND window, const std::string& answer) {
  enable_buttons(window, true);
  show_status(window);
  SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(window, IDC_UPDATES)), TRUE);
  const auto tag = setup::latest_tag(answer);
  // A tag that is not a number cannot be compared; saying "you have the newest" would be a guess.
  if (!tag || !setup::is_version(*tag)) return warn(window, words->check_failed);
  if (setup::compare_versions(*tag, SETUP_VERSION) <= 0) return tell(window, say(words->newest, kVersion));
  const auto newest = wide(tag->starts_with('v') || tag->starts_with('V') ? tag->substr(1) : *tag);
  if (ask(window, say(words->newer, newest, kVersion))) ShellExecuteW(window, L"open", kPage, nullptr, nullptr, SW_SHOWNORMAL);
}

INT_PTR CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_INITDIALOG:
      SetWindowTextW(window, say(words->title, kVersion).c_str());
      SetDlgItemTextW(window, IDC_ABOUT, words->about);
      SetDlgItemTextW(window, IDC_STATUS_LABEL, words->status_label);
      SetDlgItemTextW(window, IDC_INSTALL, words->install);
      SetDlgItemTextW(window, IDC_UNINSTALL, words->uninstall);
      SetDlgItemTextW(window, IDC_UPDATES, words->updates);
      SetDlgItemTextW(window, IDCANCEL, words->close);
      show_status(window);
      // The status first, so that a screen reader says at once what was found.
      SetFocus(GetDlgItem(window, IDC_STATUS));
      return FALSE;
    case WM_ACTIVATE:
      // The player may have closed the game or changed the folder meanwhile. Not while the check for updates runs.
      if (LOWORD(wparam) != WA_INACTIVE && IsWindowEnabled(GetDlgItem(window, IDC_UPDATES))) show_status(window);
      return FALSE;
    case WM_COMMAND:
      switch (LOWORD(wparam)) {
        case IDC_INSTALL: install(window); return TRUE;
        case IDC_UNINSTALL: uninstall(window); return TRUE;
        case IDC_UPDATES: check_updates(window); return TRUE;
        case IDCANCEL: EndDialog(window, 0); return TRUE;
        // Enter in the status field. No button is the default one: nothing may be installed by a stray Enter.
        case IDOK: return TRUE;
      }
      return FALSE;
    case kAnswer: {
      const auto* answer = reinterpret_cast<std::string*>(lparam);
      updates_answered(window, *answer);
      delete answer;
      return TRUE;
    }
  }
  return FALSE;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
  if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_PORTUGUESE) words = &kPortuguese;
  // A library on a drive that is not there, a card reader for example, must not raise a box of Windows' own.
  SetErrorMode(SEM_FAILCRITICALERRORS);
  int count = 0;
  if (wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count)) {
    for (int i = 1; i + 1 < count; ++i) {
      if (_wcsicmp(arguments[i], L"/dir") == 0) {
        // "C:\Game\" arrives with the closing quote as its last letter: a backslash before a quote keeps it.
        std::wstring folder = arguments[++i];
        while (!folder.empty() && (folder.back() == L'"' || folder.back() == L' ')) folder.pop_back();
        game = fs::path(folder).make_preferred();
      }
      else if (_wcsicmp(arguments[i], L"/lang") == 0) words = _wcsicmp(arguments[++i], L"pt") == 0 ? &kPortuguese : &kEnglish;
    }
    LocalFree(arguments);
  }
  if (!game) game = setup::find_game(steam_folders());
  const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
  DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETUP), nullptr, window_proc, 0);
  if (com) CoUninitialize();
  return 0;
}
