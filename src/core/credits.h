#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/text_clean.h"

// The names shown in the opening film and at the end of the game. The game draws them again on every picture.
class Credits {
 public:
  // number: which text of the film it is, or 0. y: its place in a list that rolls. text as the game has it, with the marks of its lettering.
  void add(int number, std::string text, int64_t now_ms, int y = 0);
  void add_closing(std::string text, int64_t now_ms, int y);  // the list at the end of the game, of which the remastered game changes some texts while drawing
  void letters(Letters now) { letters_ = now; }  // how the titles of the film are written
  std::optional<std::string> take(int64_t now_ms);  // what appeared together, as one line
  void stop();
  bool ended();  // the last words of the game have come; said once

 private:
  struct Shown {
    int number, y;
    std::string text;
    int64_t last;
  };
  void put(int number, std::string text, int64_t now_ms, int y);  // text in UTF-8
  bool is_new(int number, const std::string& text, int64_t now_ms, int y);

  Letters letters_ = Letters::Western;
  std::vector<Shown> shown_;
  std::string page_;
  int64_t began_ = 0;
  enum class End { No, Come, Told } end_ = End::No;
};

// The credits in the menu, a list that rolls by itself; read at the speed of speech while it is open.
class CreditsRoll {
 public:
  explicit CreditsRoll(std::vector<std::string> lines) : lines_(std::move(lines)) {}
  std::optional<std::string> next(bool open, int64_t now_ms);

 private:
  std::vector<std::string> lines_;
  size_t at_ = 0;
  int64_t free_at_ = 0;
  bool was_open_ = false;
};

// The texts in ui/credits/credits.credits.xml, which is not XML but a list of records with all texts at its end.
std::vector<std::string> credits_in_file(const std::vector<uint8_t>& file);
