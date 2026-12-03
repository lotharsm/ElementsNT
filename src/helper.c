/*
 * The helper process of "smooth", "crt" and "native", started by scale.c as
 *   rundll32.exe "<this file>",ElementsNTHelper <mapping name>
 * It stays in true colour and shows a monitor-sized window over the game:
 * whenever the game drew to the stage it copies the stage and shows it
 * scaled, with Direct3D (render.c) or GDI. It shows Director's cursor and
 * posts mouse input to the stage. It ends when the stage is gone.
 */
#include "elementsnt.h"
#include "scale.h"

static XSHARED *h_x;
static HDC h_copyDC;            /* the stage copy, 32-bit DIB section */
static void *h_bits;            /* ... its pixels, top-down */
static BOOL h_d3d;              /* Direct3D is up */
static HCURSOR h_cursor;        /* the cursor h_x had at the last timer tick */

static void Present(HDC dc)
{
    RECT r;
    HDC src = GetDC(h_x->stage);
    if (src) {
        BitBlt(h_copyDC, 0, 0, h_x->sw, h_x->sh, src, 0, 0, SRCCOPY);
        ReleaseDC(h_x->stage, src);
    }
    if (h_d3d) {
        GdiFlush();   /* the copy into h_bits is complete */
        if (D3DPresent(h_bits))
            return;
        D3DRelease();   /* device gone: carry on with GDI */
        h_d3d = FALSE;
    }
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, h_x->dest.left, h_x->dest.top, h_x->dest.right - h_x->dest.left,
               h_x->dest.bottom - h_x->dest.top, h_copyDC, 0, 0, h_x->sw, h_x->sh, SRCCOPY);
    /* black bars around it */
    GetClientRect(h_x->cover, &r);
    ExcludeClipRect(dc, h_x->dest.left, h_x->dest.top, h_x->dest.right, h_x->dest.bottom);
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
}

static void ShowDirectorCursor(void)
{
    SetCursor(h_x->cursor ? h_x->cursor : LoadCursor(NULL, IDC_ARROW));
}

static LRESULT CALLBACK CoverProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        Present(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_TIMER:
        if (!IsWindow(h_x->stage)) {   /* the game ended, or made a new stage */
            DestroyWindow(h);
            return 0;
        }
        if (InterlockedExchange((LONG *)&h_x->dirty, 0)) {
            HDC dc = GetDC(h);
            Present(dc);
            ReleaseDC(h, dc);
        }
        if (h_x->cursor != h_cursor) {
            POINT p;
            h_cursor = h_x->cursor;
            if (GetCursorPos(&p) && WindowFromPoint(p) == h)
                ShowDirectorCursor();
        }
        return 0;
    case WM_MOUSEACTIVATE:
        SetForegroundWindow(h_x->top);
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
        p.x = (short)LOWORD(l) + h_x->org.x;
        p.y = (short)HIWORD(l) + h_x->org.y;
        /* the stage, or the window behind it outside the stage */
        to = PhysToStage(h_x, p, &s) ? h_x->stage : GetParent(h_x->stage);
        if (to) {
            /* post in the projector's DPI-unaware space */
            DPICTX old = p_SetThreadDpiAwarenessContext(DPI_CTX_UNAWARE);
            MapWindowPoints(h_x->stage, to, &s, 1);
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
    MSG msg;
    (void)hw; (void)show;
    while (*cmd == ' ')
        cmd++;
    map = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, cmd);
    h_x = map ? (XSHARED *)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(XSHARED)) : NULL;
    if (!h_x || !ResolveDpiApis())
        return;
    p_SetThreadDpiAwarenessContext(DPI_CTX_PER_MONITOR_V2);

    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = h_x->sw;
    bi.bmiHeader.biHeight = -h_x->sh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    h_copyDC = CreateCompatibleDC(NULL);
    SelectObject(h_copyDC, CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &h_bits, NULL, 0));

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = CoverProc;
    wc.hInstance = hi;
    wc.lpszClassName = "ElementsNTCover";
    RegisterClassA(&wc);
    cover = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, wc.lpszClassName, "",
                            WS_POPUP, h_x->org.x, h_x->org.y, h_x->mw, h_x->mh,
                            h_x->top, NULL, hi, NULL);
    if (!cover)
        return;
    h_x->cover = cover;   /* from now on the game maps the cursor */
    /* not WS_VISIBLE: that would take rundll32's start-up show state */
    SetWindowPos(cover, NULL, h_x->org.x, h_x->org.y, h_x->mw, h_x->mh,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    h_d3d = h_x->mode != MODE_NATIVE && D3DInit(cover, h_x);
    SetTimer(cover, 1, 15, NULL);
    InterlockedExchange((LONG *)&h_x->dirty, 1);
    while (GetMessageA(&msg, NULL, 0, 0) > 0)
        DispatchMessageA(&msg);
}
