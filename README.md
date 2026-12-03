# ElementsNT

Play all official releases and variants of "Meesters van Macht" on Windows
2000 and newer, including Windows 10 and 11.

On these systems the game normally can't move the mouse cursor, shows wrong
colours or stops with an error. ElementsNT is one small file that you put
into the game's `XTRAS` folder. It fixes the game while it runs, so no game
file is changed. The picture fills your screen at its normal resolution, and
fades and other colour effects look as they did on Windows 95.

On Windows 95 and 98 the game runs as shipped and doesn't need ElementsNT.

## Supported releases

| Release | Game program |
|---|---|
| Masters of the Elements (USA) | `MVM\MVM.EXE` |
| Meister Zufall und die Herrscher der Elemente (Germany, including the 1999 rereleases) | `MVM\MVM.EXE` |
| I Signori degli Elementi (Italy) | `MVM\MVM.EXE` |
| Le Maître des éléments (France) | `MdE\mde.exe` |
| Masters of Elements: Unmei no Shihaisha (Japan) | `MVM.EXE` |
| Meesters van Macht (Belgium, Netherlands) | `MvM\MvM.exe` |

The game program must be the original one from the CD. With any other or
modified version ElementsNT does nothing.

## Install

1. Copy the game from the CD to your hard disk, if you haven't yet.
2. Get `ElementsNT.x32`: build it from the sources (see [Building](#building)).
3. Copy `ElementsNT.x32` into the `XTRAS` folder next to the game program
   from the table above, for example `MVM\XTRAS`.
4. Start the game program as usual.

To uninstall, delete `ElementsNT.x32`. If you used an older version called
`XOBGLU32.X32`, delete that file when you install this one.

## Display modes

By default the game keeps your desktop resolution and the picture is scaled
up smoothly to fill the screen, with black bars at the sides. To choose a
different look, create a text file `elementsnt.ini` next to the game program
(for example `MVM\elementsnt.ini`) with this content:

```ini
[display]
mode=crt
```

| Mode | Look |
|---|---|
| `smooth` | Scaled up and smoothed. The default. |
| `crt` | Like an old CRT monitor, with scanlines. |
| `native` | Scaled up with sharp, square pixels. |
| `switch` | Switches your monitor to 640x480 while the game runs, as on a 1997 PC. |
| `off` | Changes nothing on the display. The Japanese and Dutch versions then stop with a colour-depth message. |

`smooth`, `crt` and `native` need Windows 10 version 1703 or newer. On older
Windows, the game uses `switch` instead. A misspelled mode counts as
`smooth`.

## What to expect

- **The first start can take a moment longer.** If Windows doesn't offer the
  game 256 colours yet, ElementsNT starts the game a second time with
  Windows' 256-colour compatibility setting. Windows remembers the setting,
  so later starts are quick. Windows 7 and older can't remember it; there
  this can happen at every start, which costs only a moment.
- **The picture may fill the screen 1 to 10 seconds late** the first time
  after you install or update ElementsNT, while Windows checks the new file.
- **A second program, `rundll32.exe`, runs while you play.** It draws the
  scaled picture and ends with the game.
- **If security software blocks `rundll32.exe`,** the game switches the
  monitor to 640x480 (like `switch` mode) and carries on.
- **"Invalid projector file":** the game's folder path is too long.
  Director, the engine the game is built on, accepts at most 126
  characters in the full path of the game program. Move the game to a
  shorter path, such as `C:\Games\Elements`.

## Building

You need Visual Studio 2017 or newer (the free Community edition is fine)
with "Desktop development with C++", which includes the Windows SDK. Then run
in this folder:

```powershell
cmd /c src\build.bat
```

The result is `src\ElementsNT.x32`. Technical details, the build options and
a description of every source file are in [src/README.md](src/README.md).
