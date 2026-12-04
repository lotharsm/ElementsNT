/*
 * Shared by the game side (scale.c) and the helper process (helper.c,
 * d3d.c) of the modes that keep the desktop resolution.
 */
/* the DPI_AWARENESS_CONTEXT values of Windows 10, defined here so the code
 * doesn't need its headers; p_SetThreadDpiAwarenessContext is looked up by
 * HasPerMonitorDpiV2 (scale.c), as Windows 2000 lacks it */
typedef HANDLE DPICTX;
#define DPI_CTX_UNAWARE        ((DPICTX)-1)
#define DPI_CTX_PER_MONITOR_V2 ((DPICTX)-4)
extern DPICTX (WINAPI *p_SetThreadDpiAwarenessContext)(DPICTX);

/* One block of shared memory, created by the game, used by both. The game
 * fills in everything before it starts the helper; the fields marked
 * "game:" or "helper:" change later, written by that side only. */
typedef struct {
    HWND top, stage;            /* Director's main window and stage */
    LONG sw, sh;                /* stage size */
    RECT mon;                   /* the monitor, physical screen pixels */
    RECT dest;                  /* stage rectangle in cover window pixels */
    volatile LONG dirty;        /* game: stage was drawn to */
    volatile HCURSOR cursor;    /* game: what Director last asked for */
    volatile HWND cover;        /* helper: its monitor-sized window over the
                                 * game (the "cover"), once it exists */
    volatile LONG relayout;     /* helper: the display changed, it ended:
                                 * start a new one */
    int mode;                   /* MODE_SMOOTH, MODE_CRT or MODE_NATIVE */
} SHARED;

/* scale.c */
BOOL HasPerMonitorDpiV2(void);   /* also sets p_SetThreadDpiAwarenessContext */
BOOL PhysToStage(const SHARED *shared, POINT p, POINT *s);

/* d3d.c: Direct3D presentation for "smooth" and "crt" */
BOOL D3DInit(HWND cover, const SHARED *shared);
BOOL D3DPresent(const void *bits);
void D3DRelease(void);
