/*
 * The helper process of "smooth", "crt" and "native", started by scale.c as
 *   rundll32.exe "<this file>",ElementsNTHelper <mapping name>
 * It stays in true colour and shows a monitor-sized window over the game:
 * whenever the game drew to the stage it copies the stage and shows it
 * scaled, with Direct3D (d3d.c) or GDI. It shows Director's cursor and
 * posts mouse input to the stage. It ends when the stage is gone, or when
 * the display changed, for the game to start a new one.
 */
#include "elementsnt.h"
#include "scale.h"

static SHARED *h_shared;
static HDC h_copyDC;            /* the stage copy, 32-bit DIB section */
static void *h_bits;            /* ... its pixels, top-down */
static BOOL h_d3d;              /* Direct3D is up */
static HCURSOR h_cursor;        /* the cursor h_shared had at the last timer tick */

static void Present(HDC dc)
{
    RECT r;
    HDC src = GetDC(h_shared->stage);
    if (src) {
        BitBlt(h_copyDC, 0, 0, h_shared->sw, h_shared->sh, src, 0, 0, SRCCOPY);
        ReleaseDC(h_shared->stage, src);
    }
    if (h_d3d) {
        GdiFlush();   /* let the BitBlt into h_bits finish before Direct3D reads it */
        if (D3DPresent(h_bits))
            return;
        D3DRelease();   /* device gone: carry on with GDI */
        h_d3d = FALSE;
    }
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, h_shared->dest.left, h_shared->dest.top,
               h_shared->dest.right - h_shared->dest.left, h_shared->dest.bottom - h_shared->dest.top,
               h_copyDC, 0, 0, h_shared->sw, h_shared->sh, SRCCOPY);
    /* black bars around it */
    GetClientRect(h_shared->cover, &r);
    ExcludeClipRect(dc, h_shared->dest.left, h_shared->dest.top,
                    h_shared->dest.right, h_shared->dest.bottom);
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
}

static void ShowDirectorCursor(void)
{
    SetCursor(h_shared->cursor ? h_shared->cursor : LoadCursor(NULL, IDC_ARROW));
}

static LRESULT CALLBACK CoverProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_DISPLAYCHANGE:
        /* a new resolution, or monitors added or removed: end, and let the
         * game start a helper for the new layout once it draws again; make
         * it redraw */
        h_shared->relayout = 1;
        DestroyWindow(h);
        RedrawWindow(h_shared->top, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        Present(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_TIMER:
        if (!IsWindow(h_shared->stage)) {   /* the game ended, or made a new stage */
            DestroyWindow(h);
            return 0;
        }
        if (InterlockedExchange((LONG *)&h_shared->dirty, 0)) {
            HDC dc = GetDC(h);
            Present(dc);
            ReleaseDC(h, dc);
        }
        if (h_shared->cursor != h_cursor) {
            POINT p;
            h_cursor = h_shared->cursor;
            if (GetCursorPos(&p) && WindowFromPoint(p) == h)
                ShowDirectorCursor();
        }
        return 0;
    case WM_MOUSEACTIVATE:
        SetForegroundWindow(h_shared->top);
        return MA_NOACTIVATE;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) {
            ShowDirectorCursor();
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK: {
        POINT p, s;
        HWND to;
        p.x = (short)LOWORD(l) + h_shared->mon.left;
        p.y = (short)HIWORD(l) + h_shared->mon.top;
        /* the stage, or the window behind it outside the stage */
        to = PhysToStage(h_shared, p, &s) ? h_shared->stage : GetParent(h_shared->stage);
        if (to) {
            /* post in the projector's DPI-unaware space */
            DPICTX old = p_SetThreadDpiAwarenessContext(DPI_CTX_UNAWARE);
            MapWindowPoints(h_shared->stage, to, &s, 1);
            PostMessageA(to, m, w, MAKELPARAM(s.x, s.y));
            p_SetThreadDpiAwarenessContext(old);
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

void CALLBACK ElementsNTHelper(HWND hw, HINSTANCE hi, LPSTR cmd, int show)
{
    HANDLE map;
    BITMAPINFO bi;
    WNDCLASSA wc;
    HWND cover;
    RECT mon;
    MSG msg;
    (void)hw; (void)show;
    while (*cmd == ' ')
        cmd++;
    map = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, cmd);
    h_shared = map ? (SHARED *)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SHARED)) : NULL;
    if (!h_shared || !HasPerMonitorDpiV2())
        return;
    p_SetThreadDpiAwarenessContext(DPI_CTX_PER_MONITOR_V2);

    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = h_shared->sw;
    bi.bmiHeader.biHeight = -h_shared->sh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    h_copyDC = CreateCompatibleDC(NULL);
    SelectObject(h_copyDC, CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &h_bits, NULL, 0));

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = CoverProc;
    wc.hInstance = hi;
    wc.lpszClassName = "ElementsNTCover";
    RegisterClassA(&wc);
    mon = h_shared->mon;
    cover = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, wc.lpszClassName, "", WS_POPUP,
                            mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                            h_shared->top, NULL, hi, NULL);
    if (!cover)
        return;
    h_shared->cover = cover;   /* from now on the game maps the cursor */
    /* not WS_VISIBLE: that would take rundll32's start-up show state */
    SetWindowPos(cover, NULL, mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    h_d3d = h_shared->mode != MODE_NATIVE && D3DInit(cover, h_shared);
    /* every 15 ms, about once per frame at 60 Hz: new drawing, cursor, stage gone */
    SetTimer(cover, 1, 15, NULL);
    InterlockedExchange((LONG *)&h_shared->dirty, 1);   /* draw the first picture */
    while (GetMessageA(&msg, NULL, 0, 0) > 0)
        DispatchMessageA(&msg);
}
