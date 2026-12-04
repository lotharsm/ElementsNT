# ElementsNT

Play all official releases and variants of "Meesters van Macht" on Windows
2000 and newer, including Windows 10 and 11.

Without ElementsNT the game can't run on these systems at all: it fails to
load `PUTCURS.DLL`, a 16-bit DLL it needs, because Windows 2000 and newer
lack the compatibility layer that lets the game use a 16-bit DLL.
ElementsNT is one small file that you put into the game's `XTRAS` folder.
It takes the place of that DLL while the game runs, so no game file is
changed.

ElementsNT also brings quality of life improvements: the picture fills your
screen at its normal resolution, and fades and other colour effects look as
they did on Windows 95.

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

## Building

You need Visual Studio 2017 or newer (the free Community edition is fine)
with "Desktop development with C++", which includes the Windows SDK. Then run
in this folder:

```powershell
cmd /c src\build.bat
```

The result is `src\ElementsNT.x32`. Technical details, the build options and
a description of every source file are in [src/README.md](src/README.md).
