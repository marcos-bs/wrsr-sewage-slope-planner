# Sewage Slope Planner

[Português](README.pt-BR.md)

A mod for Workers & Resources: Soviet Republic that shows the slope of your sewage pipes, tests whether the sewage will flow, and suggests where to put a pump. It works on finished and planned networks.

It needs game version **1.2.0.9** (64-bit) and **TesmioLoader 0.4.6**. On any other game version it stays inactive and writes the reason to `tesmioloader.log`.

![Pipe profile and the height check while placing a switch](workshop/screenshots/heights.jpg)

## Install and remove

**Steam Workshop:** subscribe to the item and start the game with TesmioLoader's launcher, with `SewageSlopePlanner.dll` ticked. To remove it, unsubscribe.

**By hand:** with the game closed, copy `SewageSlopePlanner.dll` to `tesmioloader\plugins` in the game folder. To remove it, delete that file.

Use only one of the two. The mod writes nothing to your saves.

## Use

**Ctrl+Shift+E** turns the tool on and off. A banner at the top of the screen shows that it is on.

**Click a sewage pipe** to open its profile:
- The brown line is the ground. Green is a good pipe, dashed red is a bad section, and the thickest line is the section you clicked.
- **Test network** lists every problem in the network, not only those on the path shown. The window updates by itself when you build, connect or demolish something.
- **Go to problem** moves the camera to the marked line. Click another problem or suggestion to mark it.
- **Path 1 of N** appears when more than one path uses the pipe.

**Click a sewage building** to see its heights. It becomes the reference. While you place the next one, a box by the mouse says whether the sewage will pass and, if not, how far to lower or raise the ground.

**Esc** drops the building on the mouse or closes the game's window; with neither, it clears the reference.

## What it does not check

- Pipe capacity and pump power.
- Whether there is room for the suggested pump.
- The pipe you are still dragging with the mouse.

It suggests at most one pump per bad section. If none is enough, it says how many metres are missing.

## The game's rule

The game compares only the two ends, from one building to the next: the inlet must be less than 2 m above the outlet. Rises in the middle of a pipe do not count.

## Settings (optional)

`SewageSlopePlanner.ini`, next to the DLL, sets the key, the language (`auto`, `en` or `pt`) and the starting position of the windows. A Workshop update replaces that file: to keep your settings, copy it to the `tesmioloader` folder.

## Build

`./build.ps1 -Target test` runs the tests, `-Target plugin` makes `build/SewageSlopePlanner.dll`, and `-Target tool` makes `build/esgoto_save.exe`, which tests a copy of a save without opening the game. Requires PowerShell 7 and Microsoft's Build Tools 2022. Code comments and the notes in `docs/` are in Portuguese.

## Licence

GNU GPL v3, the same as TesmioLoader, whose plugin header (`third_party/tesmio/tesmio_api.h`) this project uses. See [LICENSE](LICENSE).

Written with the help of Claude Opus 5.5. Not affiliated with 3DIVISION or Hooded Horse.
