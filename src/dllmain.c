/*
 * ElementsNT - runs the Director 6 projector of all official releases and
 * variants of "Meesters van Macht" on Windows NT, starting with Windows
 * 2000; up to and including Windows 11. Installed as Xtras\ElementsNT.x32,
 * the projector loads it with its Xtras and DllMain does the rest:
 *   projector.c   recognise the projector, patch its NT check
 *   hooks.c       redirect some of its imports (LoadLibraryA, palette,
 *                 free disk space)
 *   xobject.c     stand in for xobglu32.dll, with a built-in PUTCURS
 *   scale.c       "smooth", "crt", "native": game side
 *   helper.c      ... and the helper process that shows the scaled picture
 *   d3d.c         ... with Direct3D (shaders: bicubic.hlsl, crt.hlsl)
 *   dllmain.c     DllMain, display mode, 8-bit relaunch, "switch" mode
 *   projectors.h  the known projector builds
 *   elementsnt.h, scale.h  shared declarations
 * No C runtime.
 */
#include "elementsnt.h"

HINSTANCE g_self;
int g_mode;

/* no C runtime: floating point (d3d.c) needs this symbol */
int _fltused;

/* no C runtime: ZeroMemory and zeroed structs compile to memset calls;
 * #pragma function allows defining it here */
#pragma function(memset)
void *memset(void *dst, int c, size_t n)
{
    unsigned char *p = (unsigned char *)dst;
    while (n--)
        *p++ = (unsigned char)c;
    return dst;
}

const char *BaseName(const char *p)
{
    const char *b = p;
    for (; *p; p++)
        if (*p == '\\' || *p == '/' || *p == ':')
            b = p + 1;
    return b;
}

void DepthOnlyMode(DEVMODEA *dm, DWORD bpp)
{
    ZeroMemory(dm, sizeof(*dm));
    dm->dmSize = sizeof(*dm);
    dm->dmBitsPerPel = bpp;
    dm->dmFields = DM_BITSPERPEL;
}

/* [display] mode in elementsnt.ini next to the projector; the environment
 * variable ELEMENTSNT_MODE overrides it. Unknown names count as the default,
 * "smooth", so a typo never changes the resolution. */
static int ReadDisplayMode(void)
{
    /* in MODE_* order */
    static const char *const names[] = { "smooth", "crt", "native", "switch", "off" };
    char v[16], ini[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("ELEMENTSNT_MODE", v, sizeof(v));
    int i;
    if (n >= sizeof(v)) {
        v[0] = 0;   /* too long for a mode name */
    } else if (!n) {
        n = GetModuleFileNameA(NULL, ini, sizeof(ini));
        while (n > 0 && ini[n - 1] != '\\')
            n--;
        lstrcpyA(ini + n, "elementsnt.ini");
        GetPrivateProfileStringA("display", "mode", "", v, sizeof(v), ini);
    }
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (!lstrcmpiA(v, names[i]))
            return i;
    return MODE_SMOOTH;
}

/*
 * 256 colours need the DWM8And16BitMitigation layer. Windows records it for
 * the EXE (AppCompatFlags\Layers) only after it was active once; ElementsNT
 * writes nothing to the registry. So if 8 bpp is not offered, start the
 * projector again with the layer in __COMPAT_LAYER, wait, and exit with its
 * exit code.
 */
static void RelaunchWith8Bit(void)
{
    static const char mitigation[] = "DWM8And16BitMitigation";
    char layer[512];
    DEVMODEA dm;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD n, code = 0;
    DepthOnlyMode(&dm, 8);
    if (ChangeDisplaySettingsA(&dm, CDS_TEST) == DISP_CHANGE_SUCCESSFUL ||
        GetEnvironmentVariableA("ELEMENTSNT_RELAUNCHED", NULL, 0))
        return;   /* 256 colours are offered, or this is the second start */
    /* leave room for " " + mitigation: sizeof counts its NUL, which pays
     * for the space */
    n = GetEnvironmentVariableA("__COMPAT_LAYER", layer, sizeof(layer) - sizeof(mitigation));
    if (n >= sizeof(layer) - sizeof(mitigation))
        return;   /* no room to add the layer */
    if (n)
        layer[n++] = ' ';
    lstrcpyA(layer + n, mitigation);
    SetEnvironmentVariableA("__COMPAT_LAYER", layer);
    SetEnvironmentVariableA("ELEMENTSNT_RELAUNCHED", "1");
    GetStartupInfoA(&si);
    if (!CreateProcessA(NULL, GetCommandLineA(), NULL, NULL, FALSE, CREATE_SUSPENDED,
                        NULL, NULL, &si, &pi))
        return;   /* carry on without 256 colours */
    /* let it come to the front as this one would have */
    AllowSetForegroundWindow(pi.dwProcessId);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    /* inside DllMain: TerminateProcess, not ExitProcess */
    TerminateProcess(GetCurrentProcess(), code);
}

/* SetGameDisplayMode changed the mode: restore it at DLL_PROCESS_DETACH */
static BOOL g_modeChanged;

/* "switch" mode, and the fallback where scaling is not available:
 * 640x480 at 256 colours while the game runs */
void SetGameDisplayMode(void)
{
    DEVMODEA dm;
    LONG r;
    DepthOnlyMode(&dm, 8);
    dm.dmPelsWidth = 640;
    dm.dmPelsHeight = 480;
    dm.dmFields |= DM_PELSWIDTH | DM_PELSHEIGHT;
    r = ChangeDisplaySettingsA(&dm, CDS_FULLSCREEN);
    if (r != DISP_CHANGE_SUCCESSFUL) {
        dm.dmFields &= ~DM_BITSPERPEL;   /* no 8 bpp offered: at least the resolution */
        r = ChangeDisplaySettingsA(&dm, CDS_FULLSCREEN);
    }
    g_modeChanged = r == DISP_CHANGE_SUCCESSFUL;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = inst;   /* also in the helper process, for the shaders */
        /* nothing to do in other programs (the helper's rundll32.exe among
         * them), or if another copy of this file (under another name)
         * already patched this projector */
        if (!FindProjector() || !PatchNtGate())
            return TRUE;
        g_mode = ReadDisplayMode();
        if (g_mode != MODE_OFF)
            RelaunchWith8Bit();
        /* the picture isn't scaled ("switch" mode, or before Windows 10
         * 1703): switch the display instead */
        if (!InstallHooks() && g_mode != MODE_OFF)
            SetGameDisplayMode();
    } else if (reason == DLL_PROCESS_DETACH && g_modeChanged) {
        ChangeDisplaySettingsA(NULL, 0);
    }
    return TRUE;
}
