# Dance With Me 1.0.0 - source code

by nxtgenoutlaw

The full source of `DanceWithMe.asi`, a ViceHook plugin for GTA VI on PC (story mode). Ask people in a club to dance; they follow you and dance close with you the way Jason and Lucia do.

## Files

| File | What it does |
| --- | --- |
| `src/plugin.cpp` | The mod itself: asking, following, dancing, talking, controls and the page in Kerosene |
| `src/scene.h` | Starts the game's own close dance with you and your partner. Build 1.0.2.1 only: it compares every address first, and leaves the close dance out if one differs |
| `src/look.h` | Paints the button prompts |
| `src/clubs.h` | Where the three clubs are |
| `sdk/` | The ViceHook SDK and the Kerosene addon SDK it is built with, unchanged, with their licences |

The mod doesn't go online, and doesn't change any game files.

## Build

1. Install Visual Studio 2022 or newer with "Desktop development with C++".
2. Run `build.cmd`.
3. The result is `build\DanceWithMe.asi`.

`sdk/vicehook-0.27.0/lib/ViceHook.lib` is ViceHook's own import library, from https://github.com/0x000NULL/vicehook. The parts under `DWM_TEST` in `plugin.cpp` are for the author's tests and are not in the built mod.

## Licence

See `LICENSE.txt`. The SDKs keep their own licences.
