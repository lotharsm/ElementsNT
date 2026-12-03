/*
 * Redirect some of the projector's imports to this module, in all modes:
 * LoadLibraryA (to stand in for xobglu32.dll), the palette functions and
 * GetDiskFreeSpaceA. scale.c adds its own for the modes that keep the
 * resolution, with HookImport and FindDirectorWindows from here.
 */
#include "elementsnt.h"

/* Point one of a module's imports at repl; returns the old target, or NULL
 * if the module does not import fn from dll. */
void *HookImport(BYTE *module, const char *dll, const char *fn, void *repl)
{
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(module + ((IMAGE_DOS_HEADER *)module)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *d;
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)(module + dir->VirtualAddress); d->Name; d++) {
        IMAGE_THUNK_DATA *names, *iat;
        if (lstrcmpiA((char *)module + d->Name, dll) || !d->OriginalFirstThunk)
            continue;
        names = (IMAGE_THUNK_DATA *)(module + d->OriginalFirstThunk);
        iat = (IMAGE_THUNK_DATA *)(module + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            void *old;
            DWORD prot;
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) ||
                lstrcmpA((char *)((IMAGE_IMPORT_BY_NAME *)(module + names->u1.AddressOfData))->Name, fn))
                continue;
            old = (void *)iat->u1.Function;
            if (!VirtualProtect(&iat->u1.Function, 4, PAGE_READWRITE, &prot))
                return NULL;
            iat->u1.Function = (DWORD)repl;
            VirtualProtect(&iat->u1.Function, 4, prot, &prot);
            return old;
        }
    }
    return NULL;
}

/* ---- Director's windows ---------------------------------------------------- */

typedef struct { HWND top, stage; } DIRWIN;

static BOOL CALLBACK FindStage(HWND h, LPARAM l)
{
    char cls[32];
    if (GetClassNameA(h, cls, sizeof(cls)) && !lstrcmpA(cls, "ASISubWndClass") && IsWindowVisible(h)) {
        ((DIRWIN *)l)->stage = h;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK FindTop(HWND h, LPARAM l)
{
    DWORD pid;
    char cls[32];
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !GetClassNameA(h, cls, sizeof(cls)) ||
        lstrcmpA(cls, "ASIMainWndClass"))
        return TRUE;
    ((DIRWIN *)l)->top = h;
    EnumChildWindows(h, FindStage, l);
    return !((DIRWIN *)l)->stage;
}

/* Director's main window, and the visible stage in it; NULL if not found */
void FindDirectorWindows(HWND *top, HWND *stage)
{
    DIRWIN w = { NULL, NULL };
    EnumWindows(FindTop, (LPARAM)&w);
    *top = w.top;
    *stage = w.stage;
}

/* ---- palette ------------------------------------------------------------------
 * Emulated 8-bit mode does not recolour pixels already on screen when the
 * palette changes, so palette fades stayed invisible. Repaint the stage
 * when the projector really changes palette entries.
 */
static BOOL (WINAPI *Real_AnimatePalette)(HPALETTE, UINT, UINT, const PALETTEENTRY *);
static UINT (WINAPI *Real_SetPaletteEntries)(HPALETTE, UINT, UINT, const PALETTEENTRY *);

static void RepaintStage(void)
{
    static HWND top;
    HWND stage;
    if (!top || !IsWindow(top))
        FindDirectorWindows(&top, &stage);
    if (top)   /* the stage is a child window; coalesced into one WM_PAINT */
        RedrawWindow(top, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

/* so a WM_PAINT that re-applies the same palette cannot loop */
static BOOL EntriesDiffer(HPALETTE pal, UINT start, UINT n, const PALETTEENTRY *e)
{
    PALETTEENTRY cur[256];
    UINT i;
    if (!e || !n || start >= 256)
        return FALSE;
    if (n > 256 - start)
        n = 256 - start;
    if (GetPaletteEntries(pal, start, n, cur) != n)
        return TRUE;   /* can't read them back: assume changed */
    for (i = 0; i < n; i++)   /* red, green, blue and flags at once */
        if (*(const DWORD *)&cur[i] != *(const DWORD *)&e[i])
            return TRUE;
    return FALSE;
}

static BOOL WINAPI Hook_AnimatePalette(HPALETTE pal, UINT start, UINT n, const PALETTEENTRY *e)
{
    BOOL changed = EntriesDiffer(pal, start, n, e);
    BOOL r = Real_AnimatePalette(pal, start, n, e);
    if (changed)
        RepaintStage();
    return r;
}

static UINT WINAPI Hook_SetPaletteEntries(HPALETTE pal, UINT start, UINT n, const PALETTEENTRY *e)
{
    BOOL changed = EntriesDiffer(pal, start, n, e);
    UINT r = Real_SetPaletteEntries(pal, start, n, e);
    if (changed)
        RepaintStage();
    return r;
}

/* ---- xobglu32.dll -------------------------------------------------------------
 * The projector loads "xobglu32.dll" for XObjects: hand it this module,
 * which has the same exports (xobject.c), whatever this file is called.
 */
static HMODULE (WINAPI *Real_LoadLibraryA)(LPCSTR);

/* one more reference to this module */
static HMODULE LoadSelf(void)
{
    char me[MAX_PATH];
    GetModuleFileNameA(g_self, me, MAX_PATH);
    return LoadLibraryA(me);   /* this module's own import: not hooked */
}

static HMODULE WINAPI Hook_LoadLibraryA(LPCSTR name)
{
    if (!name || lstrcmpiA(BaseName(name), "xobglu32.dll"))
        return Real_LoadLibraryA(name);
    return LoadSelf();
}

/* ---- free disk space ----------------------------------------------------------
 * Before it unpacks the Xtras embedded in a projector (Italian release),
 * Director checks the free space on the TEMP drive. Its 32-bit arithmetic
 * overflows on large disks and it stops with "Problem opening ... -34"
 * (disk full). Report at most 2 GB, as Windows 95 did.
 */
static BOOL (WINAPI *Real_GetDiskFreeSpaceA)(LPCSTR, LPDWORD, LPDWORD, LPDWORD, LPDWORD);

static BOOL WINAPI Hook_GetDiskFreeSpaceA(LPCSTR root, LPDWORD spc, LPDWORD bps,
                                          LPDWORD freeCl, LPDWORD totalCl)
{
    DWORD max;
    if (!Real_GetDiskFreeSpaceA(root, spc, bps, freeCl, totalCl))
        return FALSE;
    if (spc && bps && *spc && *bps) {
        /* 0x7FFF8000 = 65535 clusters x 32 KB: 2 GB minus 32 KB, so
         * Director's 32-bit result stays below 2^31 */
        max = 0x7FFF8000 / (*spc * *bps);
        if (freeCl && *freeCl > max)
            *freeCl = max;
        if (totalCl && *totalCl > max)
            *totalCl = max;
    }
    return TRUE;
}

/* All known projectors import every function hooked here and in scale.c.
 * TRUE if the scaling hooks are in place, so the picture is scaled; should
 * the helper fail later, scale.c switches the display itself. */
BOOL InstallHooks(void)
{
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL);
    BOOL scaled;
    Real_AnimatePalette    = HookImport(exe, "GDI32.dll", "AnimatePalette", Hook_AnimatePalette);
    Real_SetPaletteEntries = HookImport(exe, "GDI32.dll", "SetPaletteEntries", Hook_SetPaletteEntries);
    Real_LoadLibraryA      = HookImport(exe, "KERNEL32.dll", "LoadLibraryA", Hook_LoadLibraryA);
    Real_GetDiskFreeSpaceA = HookImport(exe, "KERNEL32.dll", "GetDiskFreeSpaceA", Hook_GetDiskFreeSpaceA);
    scaled = g_mode < MODE_SWITCH && InstallScaling(exe);
    LoadSelf();   /* the hooks live in this module: never let it be unloaded */
    return scaled;
}
