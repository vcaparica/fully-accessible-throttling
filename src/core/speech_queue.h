#pragma once
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

// An event is old after some seconds, and so is what a cutscene shows; a change is still true, and waits.
enum class Priority { Credits, Description, Scene, Shout, Event, Change, Place, Dialogue, Menu, Warning };

struct Output {
  std::string text;
  bool interrupt;
  Priority priority;
};

// Decides what is said next. Screen readers do not tell when they finish, so the
// end of each line is estimated from its length.
class SpeechQueue {
 public:
  explicit SpeechQueue(int ms_per_character = 60) : ms_per_character_(ms_per_character) {}
  // kind: of two events of one kind, only the newer one waits.
  void push(Priority priority, std::string text, int64_t now_ms, std::string_view kind = {});
  std::optional<Output> next(int64_t now_ms);
  void clear();
  void set_dialogue(bool on);
  bool cut(Priority kind, int64_t now_ms);  // nobody wants to hear these any more; true if one is being said
  void moved(int64_t now_ms);  // to another room: what waits about the old one is no news for long

 private:
  struct Item {
    Priority priority;
    std::string text;
    int64_t time;
    std::string kind;
    int64_t fades_at = 0;  // 0: it does not
  };
  int ms_per_character_;
  bool dialogue_ = true;
  std::deque<Item> waiting_;
  std::string last_dialogue_;
  int64_t last_dialogue_time_ = -1'000'000;
  int64_t busy_until_ = 0;
  Priority speaking_ = Priority::Description;  // or spoken last
  bool cut_ = false;  // what is being said is not wanted any more
};

struct SpeechBackend {
  virtual ~SpeechBackend() = default;
  virtual bool speak(const std::string& text, bool interrupt) = 0;
  virtual void silence() = 0;
};

// Hands the queue's lines to the screen reader. While nothing can speak, only the
// newest line is kept and tried again every 2 seconds.
class Speaker {
 public:
  explicit Speaker(SpeechBackend& backend, int ms_per_character = 60) : queue(ms_per_character), backend_(backend) {}
  std::optional<Output> tick(int64_t now_ms);  // the line that was spoken, if any
  void cut(Priority kind, int64_t now_ms);     // see SpeechQueue::cut
  SpeechQueue queue;

 private:
  SpeechBackend& backend_;
  std::optional<Output> unspoken_;
  int64_t retry_at_ = 0;
};
