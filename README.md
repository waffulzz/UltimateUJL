# Ultimate Um Jammer Lammy

A PC port of the PlayStation game Um Jammer Lammy, built by static recompilation. The PS1 executable and its code
overlays are translated from MIPS to C and compiled against a hand-written PS1 hardware and BIOS layer, with an
OpenGL renderer that goes past the original 320x240. It runs on Windows, Linux, macOS and iOS/iPadOS.

No game data comes with it. The game reads your own disc images every time it starts.

## Download

The latest builds of `main`, via [nightly.link](https://nightly.link/waffulzz/UltimateUJL/workflows/builds/main)
(no GitHub account needed):

| Platform | Download |
| --- | --- |
| Windows x64 | [UltimateUJL-windows-x64.zip](https://nightly.link/waffulzz/UltimateUJL/workflows/builds/main/UltimateUJL-windows-x64.zip) |
| Linux x64 | [UltimateUJL-linux-x64.zip](https://nightly.link/waffulzz/UltimateUJL/workflows/builds/main/UltimateUJL-linux-x64.zip) |
| macOS (Apple Silicon) | [UltimateUJL-macos-arm64.zip](https://nightly.link/waffulzz/UltimateUJL/workflows/builds/main/UltimateUJL-macos-arm64.zip) |
| macOS (Intel) | [UltimateUJL-macos-x64.zip](https://nightly.link/waffulzz/UltimateUJL/workflows/builds/main/UltimateUJL-macos-x64.zip) |
| iOS / iPadOS (unsigned IPA) | [UltimateUJL-ios-arm64-unsigned.zip](https://nightly.link/waffulzz/UltimateUJL/workflows/builds/main/UltimateUJL-ios-arm64-unsigned.zip) |

These are the artifacts of the **Playable builds** workflow, kept for 90 days. macOS builds aren't notarized, and
the IPA has to be signed by your sideloading tool. More about the packages is in [ci/README.md](ci/README.md).

## What you need

- **Required:** a disc image of Um Jammer Lammy, Japan (SCPS-18011). The game runs from this disc.
- **Optional:** Um Jammer Lammy, USA (SCUS-94448). It adds the English title logo, menu text and tooltips, memory
  card messages and the English credits song, and the option of the USA versions of Stages 1, 5 and 6.
- **Optional:** the UJL NOW! arcade CD and ROM set, for arcade extras (attract movies, cutscenes, restored
  Stage 1 song endings, arcade guitar sounds).

Disc images are raw `.bin` or `.img` files; picking the `.cue` or `.ccd` next to one works too. On the first start
a setup wizard asks where they are. You can drag files onto its window, and change them later in Settings > Discs.

## Playing

- **Settings:** F1 or Esc on a keyboard. On a controller, the Guide button (PS / Xbox / Home), or Start while
  holding Select. The settings window and the setup wizard work with a controller alone: the d-pad or left stick
  moves, A/Cross selects, B/Circle goes back or closes.
- **Fullscreen:** F11, or the Fullscreen checkbox in Settings. It's remembered for the next start.
- **Pause:** Start (Enter) during a song.
- **Keyboard:** arrows or WASD for the d-pad, X/K Cross, C/L Circle, Z/J Square, V/I Triangle, Q L1, E R1,
  1 L2, 3 R2, Enter Start, Backspace Select.
- **Two players:** Settings > Controllers > Player 2 plugs a second controller (or the keyboard) into port 2 for
  versus and co-op.

The settings also cover the renderer (internal resolution up to 8x, anti-aliasing, smooth textures, widescreen up
to 32:9), instant loading, unlock-all, Autoplay, memory card import, replays as files and Discord Rich Presence.

## Building from source

Building needs your Japanese disc image, because the recompiled C is generated from its executable:

```sh
source tools/env.sh          # Windows (Git Bash): puts llvm-mingw clang, cmake and ninja on PATH
bash tools/prepare.sh        # extracts the executable and overlays from the disc and generates the C
cmake -S . -B build/cmake -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build/cmake
```

Clone with `git submodule update --init` for SDL and Dear ImGui. Platform packages, the iOS build, the test tools
and how everything fits together are in [AGENTS.md](AGENTS.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Legal

This repository and its builds contain no disc images, executables, textures, audio, captions or other game data.
You need your own copies of the discs. Um Jammer Lammy belongs to its rights holders; this project isn't
affiliated with them.
