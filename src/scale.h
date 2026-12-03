/*
 * Shared by the game side (scale.c) and the helper process (helper.c,
 * render.c) of the modes that keep the desktop resolution.
 */
/* the DPI_AWARENESS_CONTEXT values of Windows 10, defined here so the code
 * doesn't need its headers; p_SetThreadDpiAwarenessContext is looked up by
 * ResolveDpiApis (scale.c), as Windows 2000 lacks it */
typedef HANDLE DPICTX;
#define DPI_CTX_UNAWARE        ((DPICTX)-1)
#define DPI_CTX_PER_MONITOR_V2 ((DPICTX)-4)
extern DPICTX (WINAPI *p_SetThreadDpiAwarenessContext)(DPICTX);

/* one block of shared memory, created by the game, used by both */
typedef struct {
    HWND top, stage;            /* Director's windows (game) */
    LONG sw, sh;                /* stage size */
    LONG mw, mh;                /* monitor size, physical pixels */
    POINT org;                  /* monitor origin, physical screen */
    RECT dest;                  /* stage rectangle in helper window pixels */
    volatile LONG dirty;        /* game: stage was drawn to */
    volatile HCURSOR cursor;    /* game: what Director last asked for */
    volatile HWND cover;        /* helper: its window, once it exists */
    int mode;                   /* MODE_SMOOTH, MODE_CRT or MODE_NATIVE */
} XSHARED;

/* scale.c */
BOOL ResolveDpiApis(void);
BOOL PhysToStage(const XSHARED *x, POINT p, POINT *s);

/* render.c: Direct3D presentation for "smooth" and "crt" */
BOOL D3DInit(HWND cover, const XSHARED *x);
BOOL D3DPresent(const void *bits);
void D3DRelease(void);
