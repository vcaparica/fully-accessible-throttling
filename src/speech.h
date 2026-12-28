#pragma once
#include <filesystem>
#include <string>

#include "core/speech_queue.h"

// Starts the one thread that talks to the screen reader. a11y holds the libraries and config.ini.
void speech_start(const std::filesystem::path& a11y);

// Safe from any thread; returns at once. text is UTF-8.
void say(Priority priority, std::string text, std::string kind = {});  // kind: see SpeechQueue::push
void speech_set_dialogue(bool on);
void speech_moved();             // to another room
void speech_cut(Priority kind);  // what has been said so far; not what comes after
