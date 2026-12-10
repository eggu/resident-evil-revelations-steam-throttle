# Resident Evil Revelations 1 & 2 — Steam Throttle

Lowers the CPU use of Resident Evil Revelations and Resident Evil Revelations 2, most noticeably on a Mac running the games through Wine on Apple Silicon.

The main loop of both games never rests: between frames it spins hundreds of thousands of times a second and calls Steam on every pass. Each Steam call takes a lock whose memory straddles a boundary that Apple Silicon cannot lock in one step, so under an x86 emulator every call traps and is emulated. This mod lets the games call Steam at most 120 times a second and makes the loop sleep briefly on the passes in between.

[한국어](README.ko.md)

## Supported environment

The current Steam PC versions of Resident Evil Revelations (`rerev.exe`) and Resident Evil Revelations 2 (`rerev2.exe`), with a 32-bit ASI loader that loads ASI files from the game's `scripts` folder. Tested on macOS with Wine and the FEX emulator. On any other version of the games the mod changes nothing.

Measured on the title screen, macOS, Apple Silicon:

| Game | Without the mod | With the mod |
|---|---|---|
| Revelations | about 105% CPU | about 45–53% CPU |
| Revelations 2 | about 100% CPU | about 70% CPU |

## Installation

1. Exit the game.
2. In Steam, right-click the game and choose **Manage → Browse local files**.
3. Copy the two files for your game into the `scripts` folder. Create the folder if it does not exist.
   - Revelations: `RERev.SteamThrottle.asi` and `RERev.SteamThrottle.ini`
   - Revelations 2: `RERev2.SteamThrottle.asi` and `RERev2.SteamThrottle.ini`
4. Start the game.

The package does not include an ASI loader. Resident Evil Revelations Fusion Fix already includes one. Otherwise, put the **Win32** `dinput8.dll` from [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) next to the game's `.exe`. Back up any existing `dinput8.dll` instead of overwriting it.

## Settings

Edit the `.ini` file with a text editor, then restart the game. A missing file or key uses the default.

| Key | Default | What it changes |
|---|---|---|
| `MaxPerSecond` | 120 | How many times a second the game may call Steam. `0` turns the mod off. |
| `IdleSleepMs` | 2 | Milliseconds the main loop sleeps on a pass that does not call Steam. `0` keeps the original busy loop. |

## Known limitations

- A longer `IdleSleepMs` saves more CPU but can make frame pacing slightly uneven. If the picture judders in places you have already visited, try `1`.
- Short stutters when you enter an area for the first time come from shader compilation in the graphics layer, not from this mod.
- The first 60 seconds of each session are logged to the `.log` file next to the ASI.

## Removal

Exit the game and delete the `.asi` file from the `scripts` folder. The `.ini` and `.log` files can be deleted too. The mod does not modify the game executable or save files.

## Build

Requires `i686-w64-mingw32-gcc`:

```sh
./build.sh
```

The files are written to `build/`. Building does not need the game.

## License

[MIT](LICENSE)
