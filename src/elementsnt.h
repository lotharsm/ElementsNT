/*
 * ElementsNT: declarations shared by its source files.
 */
#include <windows.h>
#pragma warning(disable: 4152)   /* function pointers as void * (GetProcAddress, hooks) */

/* display modes, [display] mode in elementsnt.ini (main.c). The order
 * matters: names[] in main.c follows it, and the modes before MODE_SWITCH
 * keep the desktop resolution. */
enum { MODE_SMOOTH, MODE_CRT, MODE_NATIVE, MODE_SWITCH, MODE_OFF };

/* main.c */
extern HINSTANCE g_self;        /* this module */
extern int g_mode;              /* MODE_* */
const char *BaseName(const char *path);
void DepthMode(DEVMODEA *dm, DWORD bpp);
void SetGameDisplayMode(void);   /* 640x480 at 256 colours: "switch" mode,
                                  * and the fallback when scaling fails */

/* projector.c */
BOOL KnownProjector(void);
BOOL PatchNtGate(void);

/* hooks.c */
void *HookImport(BYTE *module, const char *dll, const char *fn, void *repl);
void FindDirectorWindows(HWND *top, HWND *stage);
BOOL InstallHooks(void);

/* scale.c: game side of "smooth", "crt" and "native" */
BOOL InstallScaling(BYTE *exe);
BOOL WINAPI SetGameCursorPos(int x, int y);
