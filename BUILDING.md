# Building Fully Accessible Throttling

This file is for developers. Players need only the installer from the Releases page.

A warning first: the files `text/scenes.*` and `tools/whole_game.steps` tell the whole story of the game and how its puzzles are solved. `README.md` and this file do not.

## What it is made of

The mod is a `version.dll` that Windows loads with the game. It passes the real library's functions on, reads the game's state from memory, and speaks through Tolk.

1. `src/core`: plain logic without the game: the speech queue, descriptions, the words of menus, exploring, names, credits. Fully tested.
2. `src/scenes`: one watcher for each special scene.
3. `src/game`: everything that knows the program. `addresses.h` has all addresses, for build 1.1.891868 of the Steam version. `hooks.cpp` compares the first bytes of every hooked function with what it expects; if one differs, the mod says that the version is not supported and turns itself off.
4. `src/main.cpp`: the mod's main loop. `src/speech.cpp`: the screen reader. `src/proxy`: the real version.dll's functions.
5. `text`: every word the mod says, one set of files for each language, named by the game's own codes: en, fr, it, de, sp, pt, and ru.
6. `installer`: the installer. `logic.cpp` is what it does, without a window, and is tested; `main.cpp` is its window; `words.h` holds its sentences in English and Portuguese.
7. `tests`: C++ tests with doctest, and some in Python and PowerShell.
8. `tools`: packaging, checks of the texts, and tools for studying the game and for test sessions.

## What you need

Windows, Visual Studio 2022 Build Tools with the C++ tools for x86, CMake, Ninja, and Python 3.12 with Pillow. Some tools also need numpy, capstone and pefile. The mod must be 32-bit, like the game; `build.bat` sees to it. `build.bat` expects the Build Tools in their usual folder.

## Build and check

1. `build.bat` builds into the folder `build` and runs the C++ tests.
2. `python tools/check_names.py`: everything the player can act on has a name, in every language. Expect "0 without a name".
3. `python tools/check_scenes.py`: descriptions of films fit between the spoken lines. Expect "0 that do not fit".

Checks 2 and 3 read files from your own copy of the game, in a folder `extracted` that is not part of the source: the game's scripts, made with `tools/dump_scripts.py`, and for Russian the fan translation in `extracted/russian`. Without them they stop with an error; the build and the C++ tests do not need them.

4. `python tests/test_readmes.py`: the manuals in all languages have the same sections.
5. `tools/package.ps1` builds the player's version from nothing, twice, and compares the two. Then it builds the installer, also twice, and packs the source. The results are in `dist`. It refuses if anything is not committed.
6. `tests/test_setup_window.ps1` presses the installer's buttons in a made-up game folder and checks what a screen reader is told.

## Rules of the house

1. Write the test first, and see it fail.
2. A new phrase, name or description goes into all seven languages, in the words the game's own translation uses.
3. The mod names what can be seen and gives no hints. If a value cannot be read from the game, it stays silent and writes to its log; it never announces a guess.
4. Every scene must be playable through the player's own actions.
5. The game's files are only read, never changed, and never shipped.
6. Comments and documents are in plain English. Remember that many of the readers use screen readers: no tables and no drawings made of characters.

## Licence

The mod's own code and texts are under the MIT licence: see `LICENSE`. The works of others in `third_party` have their own licences: see `THIRD-PARTY-NOTICES.txt`.
