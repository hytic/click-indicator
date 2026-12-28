# Click Indicator

Geode mod for Geometry Dash 2.2091 (Geode 6.2.0 or newer). Shows when to click using a macro,
plus your own clicks, CPS and click count.

## The guide
Notes fall like osu!mania with downscroll. Click when a note lines up with the ring at the bottom,
and hold while it has a tail.
A Bloodbath macro (ID 10565740, by gamerkal2014gd) is included. For other levels, put a `.gdr2` macro
in the mod's config folder. It is matched by the level ID or name saved in the macro.
Play from 0%. If the timing feels early or late, change "Timing Offset" in the settings.

## Build with GitHub (nothing to install)
1. Every upload to this repository starts a Windows build.
2. Open the **Actions** tab and wait for "Build Geode Mod" to finish.
3. Open the finished run and download **Build Output**. Unzip it to get the `.geode` file.

## Build on your PC
With Geode's CLI, SDK and a C++ compiler set up (https://docs.geode-sdk.org/getting-started/),
run `geode build` in this folder.

## Install
In GD, open the Geode menu, use the button for installing a mod from a file and pick the `.geode` file,
or put it in the `geode/mods` folder inside your GD folder. Then restart the game.

## Files
- `src/main.cpp` - hooks into the game (level start, restart, pause, button presses)
- `src/ClickIndicator.cpp` - draws the boxes and counts clicks
- `src/Macro.cpp` - reads `.gdr2` macros
- `src/MacroGuide.cpp` - draws the guide and plays the tick
- `mod.json` - mod info and settings
