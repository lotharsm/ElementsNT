@echo off
rem Builds ElementsNT.x32 in this folder. Needs Visual Studio 2017 or newer
rem (any edition) with the C++ build tools, the Windows SDK (fxc) and Windows
rem PowerShell. Run it from anywhere, or from an x86 developer command prompt.
setlocal
cd /d "%~dp0"

if /i "%VSCMD_ARG_TGT_ARCH%"=="x86" goto build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
rem vcvars32.bat looks for vswhere.exe on PATH
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1

:build
rem Size: /NOCOFFGRPINFO leaves out the debug directory (in .text, as .rdata
rem is merged into it). No "Rich" build-tool header (/EMITTOOLVERSIONINFO:NO)
rem and a 64-byte MS-DOS stub (dosstub.bin) keep the PE headers within 512
rem bytes. Linkers older than these options warn (LNK4044) and build a larger
rem file.
rem No C runtime: /GS- (no security cookie), /Gs999999 (no __chkstk stack
rem probes), /NODEFAULTLIB and /ENTRY:DllMain. /arch:IA32: x87 floating
rem point, no SSE, so it runs on every CPU Windows 2000 runs on.
set CFLAGS=/nologo /O1 /W4 /GS- /Gs999999 /arch:IA32 /c
set LFLAGS=/nologo /DLL /NODEFAULTLIB /ENTRY:DllMain /SUBSYSTEM:WINDOWS /MERGE:.rdata=.text /NOCOFFGRPINFO /EMITTOOLVERSIONINFO:NO /STUB:dosstub.bin

fxc /nologo /T ps_2_0 /E main /Fo bicubic.cso bicubic.hlsl >nul || exit /b 1
fxc /nologo /T ps_2_0 /E main /Fo crt.cso crt.hlsl >nul || exit /b 1
rem Drop the comment block fxc puts first (constant table, compiler name):
rem the shaders work without it, and fxc cannot strip ps_2_0 itself. A
rem shader is a version DWORD, then tokens; a comment token has 0xFFFE in
rem its low word (byte 4) and its length in DWORDs in the high word (byte 6).
rem Keep bytes 0-3 and everything after the comment.
powershell -NoProfile -Command "foreach ($f in 'bicubic.cso', 'crt.cso') { $b = [IO.File]::ReadAllBytes($f); if ([BitConverter]::ToUInt16($b, 4) -eq 0xFFFE) { $n = 8 + 4 * [BitConverter]::ToUInt16($b, 6); [IO.File]::WriteAllBytes($f, [byte[]]($b[0..3] + $b[$n..($b.Length - 1)])) } }" || exit /b 1
rc /nologo elementsnt.rc || exit /b 1
cl %CFLAGS% dllmain.c projector.c hooks.c xobject.c scale.c helper.c d3d.c || exit /b 1
link %LFLAGS% /DEF:elementsnt.def /OUT:ElementsNT.dll *.obj elementsnt.res kernel32.lib user32.lib gdi32.lib || exit /b 1

rem Windows 2000 needs OS and subsystem version 5.0 in the PE header; the
rem linker will not write less than 5.01. editbin does it, with warning
rem LNK4241, which is expected.
editbin /nologo /SUBSYSTEM:WINDOWS,5.00 /OSVERSION:5.00 ElementsNT.dll || exit /b 1

move /y ElementsNT.dll ElementsNT.x32 >nul || exit /b 1
del *.obj *.cso elementsnt.res ElementsNT.exp ElementsNT.lib 2>nul
echo Built %~dp0ElementsNT.x32
exit /b 0

:novs
echo Visual Studio with the C++ x86 build tools was not found.
exit /b 1
