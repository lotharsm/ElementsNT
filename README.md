# ElementsNT

Lets "Masters of the Elements" and its translations run on Windows NT
(Windows 2000 and newer, including Windows 10/11). One 32-bit file,
`ElementsNT.x32`, replaces the 16-bit `PUTCURS` XObject and the `xobglu32`
thunk layer and fixes the game's display and colours on modern Windows. The
game files, its protected scripts and the original `PUTCURS.DLL` stay
untouched.

On Windows 95/98 the game runs as shipped and needs none of this.

## Supported releases

| Release | Projector |
|---|---|
| Masters of the Elements (USA) | `MVM\MVM.EXE` |
| Meister Zufall und die Herrscher der Elemente (Germany; 1999-01-26 and 1999-05-10 rereleases) | `MVM\MVM.EXE` |
| I Signori degli Elementi (Italy) | `MVM\MVM.EXE` |
| Le Maître des éléments (France) | `MdE\mde.exe` |
| Masters of Elements: Unmei no Shihaisha (Japan) | `MVM.EXE` |
| Meesters van Macht (Belgium, Netherlands) | `MvM\MvM.exe` |

The projector must be exactly as shipped: the X32 checks its build timestamp
and the CRC32 of the whole EXE file (`src\projectors.h`). With any other or
changed projector it does nothing.

## Install

Copy `Xtras\ElementsNT.x32` into the `XTRAS` folder next to the game's
projector. That's all: no other files, no registry entries, no changes to the
projector. The file may be renamed; only the extension `.x32` matters.

To uninstall, delete it. When updating from an older version called
`XOBGLU32.X32`, delete that file. Windows itself keeps the 8-bit
compatibility layer it recorded for the projector (see "What to expect")
under `HKCU` and `HKLM\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`;
it does no harm and can be deleted there.

## How it gets into the game

The game reaches its XObjects through `xobglu32.dll`, Macromedia's glue
between Director and 16-bit XObjects such as `PUTCURS.DLL`. The X32 takes its
place without changing any file:

1. **Loading.** At start the projector loads every `.x32` file in its
   `XTRAS` folder to look for Xtras. `ElementsNT.x32` is a plain DLL, not an
   Xtra, but Windows runs its `DllMain` during that load. From then on it
   keeps itself loaded.
2. **Checking.** `DllMain` compares the projector's build timestamp and the
   CRC32 of its EXE file with the known releases. With any other program it
   stops here.
3. **Patching in memory.** It replaces the projector's call to its Windows NT
   check, so the projector uses XObjects as on Windows 95. It also redirects
   some of the projector's imported Windows functions to its own versions:
   `LoadLibraryA`, the palette and free-space functions, and in the modes
   that keep the resolution the drawing functions, `ChangeDisplaySettingsA`
   and `…ExA` (looked up through `GetProcAddress`), `GetCursorPos`,
   `SetCursor`, `WindowFromPoint`, `GetMessageA` and `PeekMessageA`.
4. **Standing in for xobglu32.dll.** When the projector calls
   `LoadLibraryA("xobglu32.dll")` to reach its XObjects, the redirected
   `LoadLibraryA` returns the X32 itself, whatever its file name. It exports
   the same ten functions as the original (`MyLoadLibrary32`, `Thunk…32`),
   but instead of reaching 16-bit XObjects through the Windows 9x flat thunk
   it serves the only one the game uses, `Xtras\Putcurs.dll`, from its
   built-in 32-bit copy. An eleventh export, `ElementsNTHelper`, is the
   entry point of the scaling helper.

All changes exist only in the running game's memory. If two copies of the
X32 are in `XTRAS`, the first one loaded does the work and the other stays
idle.

## What it does

- **XObjects on NT.** The projector refuses to load XObjects on NT; the X32
  lifts that and serves the XObject calls itself (see above).
- **PUTCURS.** The built-in copy implements `mNew`, `mDispose` and `mSet`,
  which the game uses to move the mouse cursor.
- **Display.** By default the desktop resolution stays as it is. The 640x480
  picture is scaled to the largest 4:3 area of the monitor the game window is
  on, with black bars, and smoothed on the graphics card; mouse input is
  mapped back.
- **256 colours.** The game draws with Windows' 8-bit emulation
  (`DWM8And16BitMitigation`), so palette effects such as fades and the
  GRAVITY sky look right. In the modes that keep the resolution the game
  gets 256 colours from the start; the Japanese and Dutch versions check the
  colour depth and otherwise stop with a colour-depth warning.
- **Free disk space.** The Italian projector unpacks embedded Xtras to the
  TEMP folder at start. Director's free-space check overflows on large disks
  and stops with `Problem opening "…Temp"` / `-34`. The X32 reports at most
  2 GB free to the projector, as Windows 95 did.

## Display modes

Optional: copy `src\elementsnt.ini.example` next to the projector as
`elementsnt.ini` and set `mode=` in its `[display]` section, or set the
`ELEMENTSNT_MODE` environment variable, which takes precedence over the ini.

| Mode | Effect |
|---|---|
| `smooth` (default) | Keep the desktop resolution and scale the picture, filtered on the graphics card (Direct3D 9): bicubic (Catmull-Rom), or bilinear if the card lacks pixel shader 2.0. Without Direct3D it looks like `native`. Needs Windows 10 1703 or newer; on older systems, or if the scaling helper can't run, `switch` is used. |
| `crt` | Like `smooth`, but looks like a CRT monitor: scanlines, wider for bright lines, and an aperture-grille mask. Falls back to `smooth` if its shader can't be used. |
| `native` | Like `smooth`, but with hard pixels (scaled with GDI). |
| `switch` | Switch the monitor to 640x480 at 256 colours while the game runs. |
| `off` | Leave the display and colour depth alone: no scaling, no 8-bit restart. XObjects, PUTCURS, palette repaints and the free-space fix still work. On Windows 8 and newer the Japanese and Dutch versions then stop with their colour-depth warning. |

Unknown mode names count as `smooth`, the default, so a typo never changes the
resolution.

## What to expect

- **First start on a PC:** if Windows doesn't yet offer 256 colours to the
  projector, the X32 starts the game a second time with the 8-bit
  compatibility layer (not in `off` mode). The first copy waits invisibly
  until the game ends. Windows 8 and newer remember the layer for that EXE
  afterwards, so later starts skip this. Older Windows lack the layer: there
  this happens at every start if the graphics driver offers no 256 colours
  at the desktop resolution, which costs only a moment.
- **First start after installing or updating the X32:** scaling may begin
  1–10 s late. Windows checks the new file before it starts the scaling
  helper (`rundll32.exe`). Later starts scale within about 0.3 s.
- In `smooth`, `crt` and `native` mode a second process, `rundll32.exe`,
  runs while the game runs. It ends with the game, and starts anew when
  Director recreates its stage window. If Direct3D stops working during
  play, it carries on with GDI scaling (as in `native`).
- **If the helper can't run** (for example `rundll32.exe` blocked by
  security software, or the helper crashed), the X32 switches the display
  to 640x480 at 256 colours as in `switch` mode, and the game carries on.
- **Older Windows APIs:** the projector still imports some functions from the
  Windows 3.x era (`_lread`, `_llseek`, `IsBadReadPtr`, `GetProfileIntA`,
  and `WinHelpA`, which the game never calls). All of them work on Windows
  11. If Windows ever dropped one, the projector would fail to load before
  the X32 could step in.
- **Path length:** Director 6 projectors don't start if the full path of the
  projector is longer than 126 characters; they show "Invalid projector
  file". This happens before any Xtra loads, so the X32 can't help: move the
  game to a shorter path.

## Building

Needs Visual Studio 2017 or newer (any edition) with the C++ build tools and
the Windows SDK (for the shader compiler `fxc`), and Windows PowerShell.
`build.bat` finds Visual Studio by itself, or uses the environment of an x86
developer command prompt:

```powershell
cmd /c src\build.bat
```

The result is `src\ElementsNT.x32`; intermediate files are removed. The
shaders are compiled for pixel shader 2.0 and stored in the X32; a short
PowerShell step drops the comment block `fxc` puts into them (constant
table, compiler name), which the shaders don't need. The build uses no C
runtime. To keep the file small, the linker writes no debug directory
(`/NOCOFFGRPINFO`) and no build-tool ("Rich") header
(`/EMITTOOLVERSIONINFO:NO`) and uses a 64-byte MS-DOS stub
(`dosstub.bin`); linkers that lack these options warn (`LNK4044`) and build
a larger but working file. `editbin` sets the PE OS and subsystem version to
5.0 so Windows 2000 accepts the file; the warning `LNK4241` it prints is
expected.

To support another projector build, add its timestamp, CRC32, NT-check
location and the five bytes of the call there to `src\projectors.h`.

## Files

| File | Purpose |
|---|---|
| `Xtras\ElementsNT.x32` | The patch, ready to install |
| `src\main.c` | `DllMain`, display mode setting, 8-bit relaunch, `switch` mode |
| `src\projectors.h` | The known projectors: timestamp, CRC32, NT-check location and call bytes |
| `src\projector.c` | Recognises the projector, patches its NT check |
| `src\hooks.c` | Import hooks for all modes: `LoadLibraryA`, palette repaint, free disk space |
| `src\xobject.c` | The ten `xobglu32.dll` entry points and the built-in PUTCURS XObject |
| `src\scale.c` | `smooth`, `crt`, `native`: game side (helper start, input mapping, fallback to `switch`) |
| `src\helper.c` | ... the helper process: window, GDI scaling, mouse input |
| `src\render.c` | ... Direct3D scaling in the helper |
| `src\bicubic.hlsl`, `src\crt.hlsl` | Pixel shaders of `smooth` and `crt`, compiled by `build.bat` |
| `src\elementsnt.h`, `src\scale.h` | Shared declarations |
| `src\xmethtable.bin` | PUTCURS method table, copied from the original |
| `src\elementsnt.def`, `src\elementsnt.rc` | Exports and resources |
| `src\build.bat` | Build script |
| `src\dosstub.bin` | Minimal MS-DOS stub, keeps the PE headers small |
| `src\elementsnt.ini.example` | Optional settings |
