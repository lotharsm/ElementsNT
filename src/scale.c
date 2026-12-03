/*
 * "smooth", "crt" and "native" display modes, game side: keep the desktop
 * resolution and show the stage scaled to the largest centred rectangle of
 * its shape (4:3 for 640x480).
 *
 * Until a fallback (below), Hook_ChangeDisplaySettings(Ex)A let only
 * Director's colour-depth changes reach Windows, never the resolution. With
 * the 8-bit emulation layer (dllmain.c) palette effects look as on real
 * 256-colour hardware.
 *
 * The scaling runs in a helper process (helper.c) that stays in true colour.
 * Here the drawing hooks tell it when the stage changed, SetCursor passes
 * Director's cursor on to it, and GetCursorPos, SetGameCursorPos (PUTCURS),
 * WindowFromPoint and msg.pt are mapped so Lingo sees stage coordinates.
 * Both share one SHARED block. Needs Windows 10 1703 or newer (per-monitor
 * DPI v2); otherwise dllmain.c switches the display instead, as
 * FallbackIfPending does here if the helper can't run.
 */
#include "elementsnt.h"
#include "scale.h"

DPICTX (WINAPI *p_SetThreadDpiAwarenessContext)(DPICTX);

BOOL HasPerMonitorDpiV2(void)
{
    DPICTX old;
    p_SetThreadDpiAwarenessContext = (void *)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                            "SetThreadDpiAwarenessContext");
    /* Windows 10 1607 has the function but not per-monitor v2 (1703) */
    old = p_SetThreadDpiAwarenessContext ? p_SetThreadDpiAwarenessContext(DPI_CTX_PER_MONITOR_V2) : NULL;
    if (!old)
        return FALSE;
    p_SetThreadDpiAwarenessContext(old);
    return TRUE;
}

/* stage-local pixel from a physical screen point; FALSE if outside */
BOOL PhysToStage(const SHARED *shared, POINT p, POINT *s)
{
    int dw = shared->dest.right - shared->dest.left;
    int dh = shared->dest.bottom - shared->dest.top;
    LONG px = p.x - shared->org.x - shared->dest.left;
    LONG py = p.y - shared->org.y - shared->dest.top;
    BOOL in = px >= 0 && py >= 0 && px < dw && py < dh;
    /* floor(px * sw / dw) for both signs: C division truncates towards zero,
     * so negatives round up instead (ceil of the negated value). Outside the
     * stage the mapping keeps going past the edge. */
    s->x = px >= 0 ? px * shared->sw / dw : -((-px * shared->sw + dw - 1) / dw);
    s->y = py >= 0 ? py * shared->sh / dh : -((-py * shared->sh + dh - 1) / dh);
    return in;
}

/* ---- the helper process ------------------------------------------------------ */

static SHARED *g_shared;        /* shared block, from StartHelper to StopHelper;
                                 * stays (unused) once the helper failed */
static HANDLE g_map;            /* its mapping: kept open, as the block's name
                                 * exists only while a handle to it is open */
static HANDLE g_helper;         /* the helper process */

enum { FALLBACK_NONE, FALLBACK_PENDING, FALLBACK_DONE };
static int g_fallback;          /* FALLBACK_*: the helper can't run */

/* TRUE while the helper's window is up: FALSE before it appears and after
 * the helper ended */
#define HELPER_SHOWN (g_shared && IsWindow(g_shared->cover))

static void StopHelper(void)
{
    SHARED *shared = g_shared;
    g_shared = NULL;   /* before the block goes away */
    UnmapViewOfFile(shared);
    CloseHandle(g_map);      /* both set anew by StartHelper */
    CloseHandle(g_helper);
}

static void StartHelper(void)
{
    static int gen;
    HWND top, stage;
    MONITORINFO mi;
    DPICTX old;
    RECT cr;
    BOOL gotMonitor, started;
    int mw, mh, dw, dh;
    char name[64], dll[MAX_PATH], cmd[3 * MAX_PATH], layer[512];
    DWORD hadLayer;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    /* the stage, once Director has given it its size */
    FindDirectorWindows(&top, &stage);
    if (!stage)
        return;
    GetClientRect(stage, &cr);
    if (cr.right < 64 || cr.bottom < 48)
        return;   /* not given its size yet: no movie has a stage this small */
    mi.cbSize = sizeof(mi);
    old = p_SetThreadDpiAwarenessContext(DPI_CTX_PER_MONITOR_V2);
    gotMonitor = GetMonitorInfoA(MonitorFromWindow(top, MONITOR_DEFAULTTONEAREST), &mi);
    p_SetThreadDpiAwarenessContext(old);

    /* the shared block: a new name per helper, so a new helper never opens
     * the block of one that is still ending; MapViewOfFile(NULL) fails, so
     * one test covers both calls */
    wsprintfA(name, "ElementsNT_%lu_%d", GetCurrentProcessId(), ++gen);
    g_map = gotMonitor ? CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
                                            0, sizeof(SHARED), name)
                       : NULL;
    g_shared = (SHARED *)MapViewOfFile(g_map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SHARED));
    if (!g_shared) {
        g_fallback = FALLBACK_PENDING;
        return;
    }

    /* the layout: the stage, as large as the monitor allows */
    ZeroMemory(g_shared, sizeof(*g_shared));
    g_shared->top = top;
    g_shared->stage = stage;
    g_shared->sw = cr.right;
    g_shared->sh = cr.bottom;
    g_shared->mode = g_mode;
    mw = mi.rcMonitor.right - mi.rcMonitor.left;
    mh = mi.rcMonitor.bottom - mi.rcMonitor.top;
    if (mw * g_shared->sh >= mh * g_shared->sw) {
        dh = mh;
        dw = mh * g_shared->sw / g_shared->sh;
    } else {
        dw = mw;
        dh = mw * g_shared->sh / g_shared->sw;
    }
    g_shared->mw = mw;
    g_shared->mh = mh;
    g_shared->org.x = mi.rcMonitor.left;
    g_shared->org.y = mi.rcMonitor.top;
    g_shared->dest.left = (mw - dw) / 2;
    g_shared->dest.top = (mh - dh) / 2;
    g_shared->dest.right = g_shared->dest.left + dw;
    g_shared->dest.bottom = g_shared->dest.top + dh;

    /* "<system dir>\rundll32.exe" "<this file>",ElementsNTHelper <map>;
     * WOW64 redirects system32 to the 32-bit SysWOW64 on 64-bit Windows */
    cmd[0] = '"';
    GetSystemDirectoryA(cmd + 1, MAX_PATH);
    GetModuleFileNameA(g_self, dll, sizeof(dll));
    wsprintfA(cmd + lstrlenA(cmd), "\\rundll32.exe\" \"%s\",ElementsNTHelper %s", dll, name);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    /* should anything show a window with the start-up state, it must not
     * take the focus from the game */
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNOACTIVATE;
    /* the helper must stay in true colour: no 8-bit layer for it */
    hadLayer = GetEnvironmentVariableA("__COMPAT_LAYER", layer, sizeof(layer));
    SetEnvironmentVariableA("__COMPAT_LAYER", NULL);
    started = CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (hadLayer && hadLayer < sizeof(layer))
        SetEnvironmentVariableA("__COMPAT_LAYER", layer);
    if (!started) {
        g_fallback = FALLBACK_PENDING;   /* the block stays unused */
        return;
    }
    AllowSetForegroundWindow(pi.dwProcessId);   /* clicks on its window activate the game */
    CloseHandle(pi.hThread);
    g_helper = pi.hProcess;
}

/* Called after every drawing call; drawing into memory DCs (no window) is
 * ignored. Starts the helper on the first drawing once the stage is set up,
 * and anew after Director recreated its stage. Notices when the helper
 * ended (fallback). Marks the stage dirty for the helper. */
static void Drawn(HDC dc)
{
    HWND w = WindowFromDC(dc);
    if (!w || g_fallback)
        return;
    if (g_shared && !IsWindow(g_shared->stage)) {
        StopHelper();   /* Director made a new stage window: start over;
                         * the old helper ends by itself */
    } else if (g_shared && WaitForSingleObject(g_helper, 0) == WAIT_OBJECT_0) {
        g_fallback = FALLBACK_PENDING;   /* the helper ended (blocked, crashed) */
        return;
    }
    if (!g_shared)
        StartHelper();
    if (g_shared && w == g_shared->stage)
        g_shared->dirty = 1;
}

/* Once the helper can't run: switch the display as in "switch" mode, and
 * lay Director's windows out for 640x480 as it would have at start. Called
 * from the message hooks rather than from inside a drawing call. g_fallback
 * changes first, as the calls below re-enter the hooks. */
static void FallbackIfPending(void)
{
    HWND top, stage, w;
    if (g_fallback != FALLBACK_PENDING)
        return;
    g_fallback = FALLBACK_DONE;
    SetGameDisplayMode();
    FindDirectorWindows(&top, &stage);
    /* -1,-1: the stage's 1-pixel border off screen, as Director places it
     * when it starts at 640x480 */
    SetWindowPos(stage, NULL, -1, -1, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    /* each window from the stage's parent up to Director's main window
     * fills the screen */
    for (w = stage; w && w != top; ) {
        w = GetAncestor(w, GA_PARENT);
        SetWindowPos(w, NULL, 0, 0, 640, 480, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

/* ---- hooks ------------------------------------------------------------------- */

static BOOL (WINAPI *Real_BitBlt)(HDC, int, int, int, int, HDC, int, int, DWORD);
static BOOL (WINAPI *Real_PatBlt)(HDC, int, int, int, int, DWORD);
static int (WINAPI *Real_SetDIBitsToDevice)(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT,
                                            const void *, const BITMAPINFO *, UINT);
static int (WINAPI *Real_StretchDIBits)(HDC, int, int, int, int, int, int, int, int,
                                        const void *, const BITMAPINFO *, UINT, DWORD);
static BOOL (WINAPI *Real_StretchBlt)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
static FARPROC (WINAPI *Real_GetProcAddress)(HMODULE, LPCSTR);
static BOOL (WINAPI *Real_GetCursorPos)(LPPOINT);
static HWND (WINAPI *Real_WindowFromPoint)(POINT);
static HCURSOR (WINAPI *Real_SetCursor)(HCURSOR);
static BOOL (WINAPI *Real_GetMessageA)(LPMSG, HWND, UINT, UINT);
static BOOL (WINAPI *Real_PeekMessageA)(LPMSG, HWND, UINT, UINT, UINT);

/* the drawing hooks: draw, then tell Drawn */
static BOOL WINAPI Hook_BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop)
{
    BOOL r = Real_BitBlt(d, x, y, w, h, s, sx, sy, rop);
    Drawn(d);
    return r;
}

static BOOL WINAPI Hook_PatBlt(HDC d, int x, int y, int w, int h, DWORD rop)
{
    BOOL r = Real_PatBlt(d, x, y, w, h, rop);
    Drawn(d);
    return r;
}

static int WINAPI Hook_SetDIBitsToDevice(HDC d, int x, int y, DWORD w, DWORD h, int sx, int sy,
                                         UINT start, UINT lines, const void *bits,
                                         const BITMAPINFO *bi, UINT usage)
{
    int r = Real_SetDIBitsToDevice(d, x, y, w, h, sx, sy, start, lines, bits, bi, usage);
    Drawn(d);
    return r;
}

static int WINAPI Hook_StretchDIBits(HDC d, int x, int y, int w, int h, int sx, int sy, int sw, int sh,
                                     const void *bits, const BITMAPINFO *bi, UINT usage, DWORD rop)
{
    int r = Real_StretchDIBits(d, x, y, w, h, sx, sy, sw, sh, bits, bi, usage, rop);
    Drawn(d);
    return r;
}

static BOOL WINAPI Hook_StretchBlt(HDC d, int x, int y, int w, int h,
                                   HDC s, int sx, int sy, int sw, int sh, DWORD rop)
{
    BOOL r = Real_StretchBlt(d, x, y, w, h, s, sx, sy, sw, sh, rop);
    Drawn(d);
    return r;
}

/* Director imports ChangeDisplaySettingsA (hooked without keeping the old
 * target) and looks up ...ExA through GetProcAddress (hooked below). Both
 * end here and reach Windows through this module's own import, which is not
 * hooked. Pass on a reset (dm NULL) and the colour depth of a mode, never
 * the resolution, and report success. After a fallback, pass everything on,
 * as in "switch" mode. */
static LONG WINAPI Hook_ChangeDisplaySettingsExA(LPCSTR dev, DEVMODEA *dm, HWND w, DWORD f, LPVOID p)
{
    DEVMODEA d;
    if (g_fallback)
        return ChangeDisplaySettingsExA(dev, dm, w, f, p);   /* as in "switch" */
    if (!dm) {
        ChangeDisplaySettingsExA(dev, NULL, w, f, p);
    } else if (dm->dmFields & DM_BITSPERPEL) {
        DepthOnlyMode(&d, dm->dmBitsPerPel);
        ChangeDisplaySettingsExA(dev, &d, w, f, p);
    }
    return DISP_CHANGE_SUCCESSFUL;
}

static LONG WINAPI Hook_ChangeDisplaySettingsA(DEVMODEA *dm, DWORD f)
{
    return Hook_ChangeDisplaySettingsExA(NULL, dm, NULL, f, NULL);
}

/* Director looks up ChangeDisplaySettingsExA at run time */
static FARPROC WINAPI Hook_GetProcAddress(HMODULE m, LPCSTR name)
{
    FARPROC r = Real_GetProcAddress(m, name);
    /* name may also be an ordinal */
    if (r && !IS_INTRESOURCE(name) && !lstrcmpA(name, "ChangeDisplaySettingsExA"))
        return (FARPROC)Hook_ChangeDisplaySettingsExA;
    return r;
}

/* While the helper is shown: the stage pixel under the cursor on the scaled
 * picture, as the screen point where that pixel is on Director's own
 * (hidden) stage. Read in a per-monitor-aware thread, so the cursor is in
 * physical pixels like the SHARED layout. */
static BOOL WINAPI Hook_GetCursorPos(LPPOINT out)
{
    POINT p, s, o;
    DPICTX old;
    BOOL ok;
    if (!HELPER_SHOWN)
        return Real_GetCursorPos(out);
    old = p_SetThreadDpiAwarenessContext(DPI_CTX_PER_MONITOR_V2);
    ok = Real_GetCursorPos(&p);
    p_SetThreadDpiAwarenessContext(old);
    if (!ok)
        return Real_GetCursorPos(out);
    PhysToStage(g_shared, p, &s);
    o.x = o.y = 0;
    ClientToScreen(g_shared->stage, &o);   /* where Director's stage really is */
    out->x = o.x + s.x;
    out->y = o.y + s.y;
    return TRUE;
}

/* SetCursorPos for PUTCURS's mSet (xobject.c), in all modes; the projector
 * itself doesn't import SetCursorPos. x,y in the projector's (logical)
 * screen coordinates. */
BOOL WINAPI SetGameCursorPos(int x, int y)
{
    POINT o;
    LONG dw, dh;
    DPICTX old;
    BOOL r;
    if (!HELPER_SHOWN)
        return SetCursorPos(x, y);
    o.x = o.y = 0;
    ClientToScreen(g_shared->stage, &o);
    dw = g_shared->dest.right - g_shared->dest.left;
    dh = g_shared->dest.bottom - g_shared->dest.top;
    /* the centre of stage pixel (x - o.x, y - o.y) on the scaled picture,
     * in physical screen pixels */
    old = p_SetThreadDpiAwarenessContext(DPI_CTX_PER_MONITOR_V2);
    r = SetCursorPos(
        g_shared->org.x + g_shared->dest.left + ((x - o.x) * dw + dw / 2) / g_shared->sw,
        g_shared->org.y + g_shared->dest.top + ((y - o.y) * dh + dh / 2) / g_shared->sh);
    p_SetThreadDpiAwarenessContext(old);
    return r;
}

static HWND WINAPI Hook_WindowFromPoint(POINT p)
{
    HWND w = Real_WindowFromPoint(p);
    if (HELPER_SHOWN && w == g_shared->cover) {   /* look through the helper's window */
        RECT r;
        GetWindowRect(g_shared->stage, &r);
        w = PtInRect(&r, p) ? g_shared->stage : GetParent(g_shared->stage);
    }
    return w;
}

/* msg.pt is the real cursor position: give Director the stage-mapped one */
static BOOL WINAPI Hook_GetMessageA(LPMSG msg, HWND w, UINT a, UINT b)
{
    BOOL r;
    FallbackIfPending();
    r = Real_GetMessageA(msg, w, a, b);
    if (r > 0 && HELPER_SHOWN)
        Hook_GetCursorPos(&msg->pt);
    return r;
}

static BOOL WINAPI Hook_PeekMessageA(LPMSG msg, HWND w, UINT a, UINT b, UINT f)
{
    BOOL r;
    FallbackIfPending();
    r = Real_PeekMessageA(msg, w, a, b, f);
    if (r && HELPER_SHOWN)
        Hook_GetCursorPos(&msg->pt);
    return r;
}

/* the helper shows Director's cursor over its window */
static HCURSOR WINAPI Hook_SetCursor(HCURSOR c)
{
    if (g_shared)
        g_shared->cursor = c;
    return Real_SetCursor(c);
}

#define HOOK(dll, fn) Real_##fn = HookImport(exe, dll, #fn, Hook_##fn)

BOOL InstallScaling(BYTE *exe)
{
    DEVMODEA d;
    if (!HasPerMonitorDpiV2())
        return FALSE;
    HOOK("GDI32.dll", BitBlt);
    HOOK("GDI32.dll", PatBlt);
    HOOK("GDI32.dll", SetDIBitsToDevice);
    HOOK("GDI32.dll", StretchDIBits);
    HOOK("GDI32.dll", StretchBlt);
    HOOK("KERNEL32.dll", GetProcAddress);
    HOOK("USER32.dll", GetCursorPos);
    HOOK("USER32.dll", WindowFromPoint);
    HOOK("USER32.dll", SetCursor);
    HOOK("USER32.dll", GetMessageA);
    HOOK("USER32.dll", PeekMessageA);
    HookImport(exe, "USER32.dll", "ChangeDisplaySettingsA", Hook_ChangeDisplaySettingsA);
    /* 256 colours from the start: the Japanese and Dutch movies check the
     * colour depth instead of asking for it. Nothing to restore at exit:
     * from Windows 10 1703 on, 8 bpp exists only as the 8-bit layer's
     * emulation for this process. */
    DepthOnlyMode(&d, 8);
    ChangeDisplaySettingsA(&d, CDS_FULLSCREEN);
    return TRUE;
}
