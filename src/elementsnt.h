/*
 * ElementsNT: declarations shared by its source files.
 */
#include <windows.h>
#pragma warning(disable: 4152)   /* function pointers as void * (GetProcAddress, hooks) */

/* display modes, [display] mode in elementsnt.ini (dllmain.c). The order
 * matters: names[] in dllmain.c follows it, and the modes before MODE_SWITCH
 * keep the desktop resolution. */
enum { MODE_SMOOTH, MODE_CRT, MODE_NATIVE, MODE_SWITCH, MODE_OFF };

/* dllmain.c */
extern HINSTANCE g_self;        /* this module */
extern int g_mode;              /* MODE_* */
const char *BaseName(const char *path);
void DepthOnlyMode(DEVMODEA *dm, DWORD bpp);   /* fill dm to change only the colour depth */
void SetGameDisplayMode(void);   /* 640x480 at 256 colours: "switch" mode,
                                  * and the fallback when scaling fails */

/* projector.c */
BOOL FindProjector(void);   /* TRUE if this is a known projector; remembers
                             * which one for PatchNtGate */
BOOL PatchNtGate(void);

/* hooks.c */
void *HookImport(BYTE *module, const char *dll, const char *fn, void *repl);
void FindDirectorWindows(HWND *top, HWND *stage);
BOOL InstallHooks(void);    /* TRUE if the picture is scaled ("smooth",
                             * "crt", "native"); FALSE in the other modes
                             * and before Windows 10 1703 */

/* scale.c: game side of "smooth", "crt" and "native" */
BOOL InstallScaling(BYTE *exe);   /* FALSE before Windows 10 1703 */
BOOL WINAPI SetGameCursorPos(int x, int y);
