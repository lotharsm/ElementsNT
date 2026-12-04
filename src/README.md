# ElementsNT: technical notes

`ElementsNT.x32` is a 32-bit DLL that makes the Director 6 projector of all
official releases and variants of "Meesters van Macht" run on Windows NT,
starting with Windows 2000; up to and including Windows 11. It replaces the
16-bit `PUTCURS` XObject and Macromedia's `xobglu32` thunk layer, without
which the game can't run there at all, and adds quality of life improvements
for the display and colours. The game files, its protected scripts
and the original `PUTCURS.DLL` stay untouched; all changes exist only in the
running game's memory.

## How it gets into the game

The game reaches its XObjects through `xobglu32.dll`, Macromedia's glue
between Director and 16-bit XObjects such as `PUTCURS.DLL`. The X32 takes its
place without changing any file:

1. **Loading.** At start the projector loads every `.x32` file in its
   `XTRAS` folder to look for Xtras. `ElementsNT.x32` is a plain DLL, not an
   Xtra, but Windows runs its `DllMain` during that load. From then on it
   keeps itself loaded. The file name doesn't matter, only the extension.
2. **Checking.** `DllMain` compares the projector's build timestamp and the
   CRC32 of its EXE file with the known releases (`projectors.h`). With any
   other program it stops here.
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

If two copies of the X32 are in `XTRAS`, the first one loaded does the work
and the other stays idle.

## What it fixes

Without the X32 the game can't run at all on Windows NT, starting with
Windows 2000; up to and including Windows 11: it fails to load
`PUTCURS.DLL`, because the 16-bit DLL needs the Windows 9x flat thunk, which
these versions lack. This is the fix the game needs:

- **XObjects on NT.** The projector refuses to load XObjects on NT; the X32
  lifts that and serves the XObject calls itself.
- **PUTCURS.** The built-in copy implements `mNew`, `mDispose` and `mSet`,
  which the game uses to move the mouse cursor.

## Quality of life improvements

- **Display.** In `smooth`, `crt` and `native` the 640x480 stage is scaled
  to the largest 4:3 area of the monitor the game window is on, by a helper
  process (`rundll32.exe "<x32>",ElementsNTHelper`) that stays in true
  colour: Direct3D 9Ex with a bicubic (Catmull-Rom) or CRT pixel shader,
  bilinear without pixel shader 2.0, or GDI. Mouse input is mapped back to
  stage coordinates. If Direct3D fails during play, the helper carries on
  with GDI; when Director recreates its stage window, a new helper starts
  and tries Direct3D again. When the resolution changes or monitors are
  added or removed, the helper ends and the game starts a new one for the
  new layout. If the helper can't start or dies, the X32 switches the
  display to 640x480 at 256 colours, as in `switch` mode.
- **256 colours.** The game draws with Windows' 8-bit emulation
  (`DWM8And16BitMitigation`), so palette effects such as fades and the
  GRAVITY sky look right. If 8 bpp isn't offered, the X32 starts the
  projector again with that layer in `__COMPAT_LAYER` and waits for it;
  Windows then records the layer for the EXE under
  `HKCU`/`HKLM\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`.
  ElementsNT itself writes nothing to the registry. In the modes that keep
  the resolution the game gets 256 colours from the start; the Japanese and
  Dutch versions check the colour depth and otherwise stop with a warning.
- **Palette repaints.** Emulated 8-bit mode doesn't recolour pixels already
  on screen when the palette changes, so the X32 repaints the stage when the
  projector really changes palette entries.
- **Free disk space.** The Italian projector unpacks embedded Xtras to the
  TEMP folder at start. Director's free-space check overflows on large disks
  and stops with `Problem opening "…Temp"` / `-34`. The X32 reports at most
  2 GB free to the projector, as Windows 95 did.

Settings: `[display] mode=` in `elementsnt.ini` next to the projector (see
`elementsnt.ini.example`), or the environment variable `ELEMENTSNT_MODE`,
which takes precedence.

## Older Windows APIs

The projector still imports some functions from the Windows 3.x era
(`_lread`, `_llseek`, `IsBadReadPtr`, `GetProfileIntA`, and `WinHelpA`, which
the game never calls). All of them work on Windows 11. If Windows ever
dropped one, the projector would fail to load before the X32 could step in.

## Building

Needs Visual Studio 2017 or newer (any edition) with the C++ build tools and
the Windows SDK (for the shader compiler `fxc`), and Windows PowerShell.
`build.bat` finds Visual Studio by itself, or uses the environment of an x86
developer command prompt.

The result is `ElementsNT.x32` in this folder; intermediate files are
removed. The shaders are compiled for pixel shader 2.0 and stored in the
X32; a short PowerShell step drops the comment block `fxc` puts into them
(constant table, compiler name), which the shaders don't need. The build
uses no C runtime. To keep the file small, the linker writes no debug
directory (`/NOCOFFGRPINFO`) and no build-tool ("Rich") header
(`/EMITTOOLVERSIONINFO:NO`) and uses a 64-byte MS-DOS stub (`dosstub.bin`);
linkers that lack these options warn (`LNK4044`) and build a larger but
working file. `editbin` sets the PE OS and subsystem version to 5.0 so
Windows 2000 accepts the file; the warning `LNK4241` it prints is expected.

To support another projector build, add its timestamp, CRC32, NT-check
location and the five bytes of the call there to `projectors.h`.

## Files

| File | Purpose |
|---|---|
| `dllmain.c` | `DllMain`, display mode setting, 8-bit relaunch, `switch` mode |
| `projectors.h` | The known projectors: timestamp, CRC32, NT-check location and call bytes |
| `projector.c` | Recognises the projector, patches its NT check |
| `hooks.c` | Import hooks for all modes: `LoadLibraryA`, palette repaint, free disk space |
| `xobject.c` | The ten `xobglu32.dll` entry points and the built-in PUTCURS XObject |
| `scale.c` | `smooth`, `crt`, `native`: game side (helper start, input mapping, fallback to `switch`) |
| `helper.c` | ... the helper process: window, GDI scaling, mouse input |
| `d3d.c` | ... Direct3D scaling in the helper |
| `bicubic.hlsl`, `crt.hlsl` | Pixel shaders of `smooth` and `crt`, compiled by `build.bat` |
| `elementsnt.h`, `scale.h` | Shared declarations |
| `xmethtable.bin` | PUTCURS method table, copied from the original |
| `elementsnt.def`, `elementsnt.rc` | Exports and resources |
| `build.bat` | Build script |
| `dosstub.bin` | Minimal MS-DOS stub, keeps the PE headers small |
| `elementsnt.ini.example` | Optional settings |
