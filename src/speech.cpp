#include "speech.h"

#include <windows.h>

#include <algorithm>
#include <format>
#include <mutex>
#include <vector>

#include "core/log.h"

namespace {
class TolkBackend : public SpeechBackend {
 public:
  explicit TolkBackend(const std::filesystem::path& a11y) {
    // Loaded first, so that Tolk finds it although it is not in the game's own folder.
    LoadLibraryW((a11y / "nvdaControllerClient32.dll").c_str());
    HMODULE tolk = LoadLibraryW((a11y / "Tolk.dll").c_str());
    if (!tolk) {
      log_line(std::format("Tolk.dll could not be loaded, error {}", GetLastError()));
      return;
    }
    auto find = [&](auto& function, const char* name) {
      function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(GetProcAddress(tolk, name));
    };
    void(__cdecl * load)() = nullptr;
    void(__cdecl * try_sapi)(bool) = nullptr;
    find(load, "Tolk_Load");
    find(try_sapi, "Tolk_TrySAPI");
    find(output_, "Tolk_Output");
    find(silence_, "Tolk_Silence");
    find(detect_, "Tolk_DetectScreenReader");
    if (!load || !try_sapi || !output_ || !detect_) {
      log_line("Tolk.dll is not the right one");
      output_ = nullptr;
      return;
    }
    try_sapi(true);
    load();
  }

  bool speak(const std::string& text, bool interrupt) override {
    if (!output_) return false;
    const wchar_t* found = detect_();
    if (const std::wstring reader = found ? found : L"none"; reader != reader_) {
      reader_ = reader;
      std::string name;
      for (wchar_t c : reader) name += static_cast<char>(c);
      log_line("speech through " + name);
    }
    std::wstring wide(text.size(), L'\0');
    wide.resize(MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), wide.data(), (int)wide.size()));
    return output_(wide.c_str(), interrupt);
  }

  void silence() override {
    if (silence_) silence_();
  }

 private:
  bool(__cdecl* silence_)() = nullptr;
  bool(__cdecl* output_)(const wchar_t*, bool) = nullptr;
  const wchar_t*(__cdecl* detect_)() = nullptr;
  std::wstring reader_;
};

// Lines wait here between the game's threads and the speech thread, so that the
// game never waits for a screen reader.
struct Request {
  Priority priority;
  std::string text;
  int64_t time;
  std::string kind;
};
std::mutex lock;
std::deque<Request> requests;
bool dialogue = true;
std::vector<Priority> cuts;
bool has_moved = false;

void speak_forever(void* folder) {
  const std::filesystem::path a11y = *static_cast<std::filesystem::path*>(folder);
  delete static_cast<std::filesystem::path*>(folder);
  const int rate = std::clamp<int>(GetPrivateProfileIntW(L"speech", L"ms_per_character", 60, (a11y / "config.ini").c_str()), 5, 500);
  TolkBackend backend(a11y);
  Speaker speaker(backend, rate);
  const char* names[] = {"credits", "description", "scene", "shout", "event", "change", "place", "dialogue", "menu", "warning"};
  for (;; Sleep(10)) {
    {
      std::scoped_lock hold(lock);
      speaker.queue.set_dialogue(dialogue);
      for (Priority kind : std::exchange(cuts, {})) speaker.cut(kind, GetTickCount64());
      if (std::exchange(has_moved, false)) speaker.queue.moved(GetTickCount64());
      for (auto& r : requests) speaker.queue.push(r.priority, std::move(r.text), r.time, r.kind);
      requests.clear();
    }
    if (auto said = speaker.tick(GetTickCount64()))
      log_line(std::format("say {}{} {}", names[(int)said->priority], said->interrupt ? " at once" : "", said->text));
  }
}

DWORD WINAPI run(void* folder) {
  try {
    speak_forever(folder);
  } catch (const std::exception& e) {
    log_line(std::format("speech stopped: {}", e.what()));
  }
  return 0;
}
}  // namespace

void speech_start(const std::filesystem::path& a11y) {
  CloseHandle(CreateThread(nullptr, 0, run, new std::filesystem::path(a11y), 0, nullptr));
}

void say(Priority priority, std::string text, std::string kind) {
  std::scoped_lock hold(lock);
  requests.push_back({priority, std::move(text), (int64_t)GetTickCount64(), std::move(kind)});
}

void speech_set_dialogue(bool on) {
  std::scoped_lock hold(lock);
  dialogue = on;
}

void speech_moved() {
  std::scoped_lock hold(lock);
  // What was said in the last moment and has not reached the queue is as old as what waits there.
  for (auto& r : std::exchange(requests, {}))
    if (r.priority != Priority::Place && r.priority != Priority::Description) requests.push_back(std::move(r));
  has_moved = true;
}

void speech_cut(Priority kind) {
  std::scoped_lock hold(lock);
  std::erase_if(requests, [&](const Request& r) { return r.priority == kind; });
  cuts.push_back(kind);
}
