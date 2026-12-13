# FramePerfect Counter (v0.1, UNTESTED: never compiled or run)

Target: GD 2.2091, Geode 6.0.0, Windows x64.

## Build without installing tools
1. Create a GitHub repository and upload this folder, including `.github`.
2. Open Actions, then Build. Download the FramePerfectCounter artifact and unzip it.

## Build locally
Install Visual Studio 2022 (C++ workload), CMake and the Geode CLI, then:

    geode sdk install
    geode sdk update 6.0.0
    geode sdk install-binaries
    geode build

## Install
Copy the `.geode` file to `<Geometry Dash>/geode/mods/` and restart the game.

## Use
Play a level (not practice mode), pause, press FRAMEPERFECT COUNTER, then ANALYZE LEVEL.
To cancel, pause, open the panel and press CANCEL.

## How it works
The game's own engine is the simulator: the mod replays the level from the start with
different inputs (depth-first search), verifies the route, then shifts each input
earlier and later to measure its window. Ticks are 240 per second (4 per 60 FPS frame).

## Limits
- No platformer or 2-player levels. Random triggers can desync.
- One jump button; holds tried are 2, 24, 60 and 120 ticks, so ship, wave and UFO sections often fail.
- Every attempt restarts at 0%, so long levels are very slow.
- A shifted input counts as passing if the player survives 2 more seconds; other inputs stay fixed.
  Windows apply to the found route only, and are capped at 12 ticks each side.
- Windows are measured only when a full route is found. Difficult sections are not reported otherwise.
