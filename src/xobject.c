/*
 * The ten entry points of xobglu32.dll, Director's glue to XObjects. The
 * original reached 16-bit XObjects over the Windows 9x flat thunk, which NT
 * lacks. The only XObject the games use is the 16-bit PUTCURS.DLL ("Put
 * Cursor XObject", Mauricio Piacentini, 1995); this serves a built-in
 * 32-bit copy of it. xmethtable.bin is the original's method table, byte for
 * byte. Its methods, called as (args..., callbacks, me):
 *   mNew / mDispose  create / free the object
 *   mSet x,y         SetCursorPos(x, y), mapped when the picture is scaled
 */
#include "elementsnt.h"

/* its "module handle": non-zero, and WORD-sized like the 16-bit module
 * handles the original returned */
#define PUTCURS 0x4000

typedef struct {
    DWORD version;
    void (WINAPI *xobj_Dispose)(DWORD me);
} XCALLBACKS;

static DWORD WINAPI PutCurs_mNew(const XCALLBACKS *cb, DWORD me)
{
    (void)cb;
    (void)me;
    return 0;
}

static DWORD WINAPI PutCurs_mDispose(const XCALLBACKS *cb, DWORD me)
{
    cb->xobj_Dispose(me);
    return 0;
}

/* x,y: screen coordinates, as the movie computes them from the stage */
static DWORD WINAPI PutCurs_mSet(LONG x, LONG y, const XCALLBACKS *cb, DWORD me)
{
    (void)cb;
    (void)me;
    SetGameCursorPos((int)x, (int)y);
    return 0;
}

DWORD WINAPI MyLoadLibrary32(LPCSTR path)
{
    return (path && !lstrcmpiA(BaseName(path), "putcurs.dll")) ? PUTCURS : 0;
}

DWORD WINAPI ThunkFreeLibrary32(DWORD h)
{
    (void)h;
    return 0;
}

DWORD WINAPI ThunkGetXMethResource32(DWORD h)
{
    return h == PUTCURS ? (DWORD)FindResourceA(g_self, "XMETHTABLE", RT_RCDATA) : 0;
}

DWORD WINAPI ThunkGetXMethSize32(DWORD h, DWORD res)
{
    (void)h;
    return res ? SizeofResource(g_self, (HRSRC)res) : 0;
}

DWORD WINAPI ThunkGetXMethHandle32(DWORD h, DWORD res)
{
    (void)h;
    return res ? (DWORD)LoadResource(g_self, (HRSRC)res) : 0;
}

DWORD WINAPI ThunkGetXMethData32(DWORD hData)
{
    return (DWORD)LockResource((HGLOBAL)hData);
}

DWORD WINAPI ThunkFreeXMethHandle32(DWORD hData)
{
    (void)hData;   /* resources of a loaded module need no freeing on Win32 */
    return 0;
}

/* case-insensitive, as on Win16 */
DWORD WINAPI ThunkGetXObjectProcAddress32(DWORD h, LPCSTR name)
{
    if (h != PUTCURS || !name)
        return 0;
    if (!lstrcmpiA(name, "_putCurs_mNew"))     return (DWORD)PutCurs_mNew;
    if (!lstrcmpiA(name, "_putCurs_mDispose")) return (DWORD)PutCurs_mDispose;
    if (!lstrcmpiA(name, "_putCurs_mSet"))     return (DWORD)PutCurs_mSet;
    return 0;
}

/* Fixed-signature method: proc(arg0..argN-1, callbacks, me). argv points at
 * the first Lingo value: 6-byte records, DWORD value at +2. PUTCURS has
 * methods with no and with two arguments. */
DWORD WINAPI ThunkCallFixed32(DWORD argc, const BYTE *argv, DWORD callbacks,
                              DWORD h, DWORD proc, DWORD me)
{
    (void)h;
    if (!proc)
        return 0;
    switch ((short)LOWORD(argc)) {   /* a 16-bit count in the low word */
    case 0:
        return ((DWORD (WINAPI *)(DWORD, DWORD))proc)(callbacks, me);
    case 2:
        return ((DWORD (WINAPI *)(DWORD, DWORD, DWORD, DWORD))proc)(
            *(const DWORD *)(argv + 2), *(const DWORD *)(argv + 6 + 2), callbacks, me);
    }
    return 0;
}

/* General (variable-argument) method: PUTCURS has none. */
DWORD WINAPI ThunkCallGeneral32(DWORD a1, DWORD a2, DWORD callbacks,
                                DWORD h, DWORD proc, DWORD me)
{
    (void)a1; (void)a2; (void)callbacks; (void)h; (void)proc; (void)me;
    return 0;
}
