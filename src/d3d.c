/*
 * "smooth" and "crt" in the helper process: Direct3D 9Ex draws the stage
 * copy as a texture through a pixel shader, bicubic.hlsl or crt.hlsl,
 * compiled for ps_2_0 by build.bat and stored as resources. The CRT shader
 * falls back to bicubic, bicubic to plain bilinear filtering.
 */
#include "elementsnt.h"
#include "scale.h"
#include <d3d9.h>

static const SHARED *r_shared;
static IDirect3DDevice9Ex *r_dev;
static IDirect3DTexture9 *r_tex;
static IDirect3DPixelShader9 *r_ps;

static IDirect3DPixelShader9 *LoadShader(const char *name)
{
    HRSRC res = FindResourceA(g_self, name, RT_RCDATA);
    IDirect3DPixelShader9 *ps = NULL;
    const DWORD *code = res ? LockResource(LoadResource(g_self, res)) : NULL;
    if (code && FAILED(IDirect3DDevice9Ex_CreatePixelShader(r_dev, code, &ps)))
        ps = NULL;
    return ps;
}

void D3DRelease(void)
{
    if (r_ps) IDirect3DPixelShader9_Release(r_ps);
    if (r_tex) IDirect3DTexture9_Release(r_tex);
    if (r_dev) IDirect3DDevice9Ex_Release(r_dev);
    r_ps = NULL;
    r_tex = NULL;
    r_dev = NULL;
}

BOOL D3DInit(HWND cover, const SHARED *shared)
{
    HRESULT (WINAPI *create)(UINT, IDirect3D9Ex **);
    HMODULE m = LoadLibraryA("d3d9.dll");
    IDirect3D9Ex *d3d;
    D3DPRESENT_PARAMETERS pp;
    HMONITOR mon = MonitorFromWindow(cover, MONITOR_DEFAULTTONEAREST);
    UINT a, n, adapter = D3DADAPTER_DEFAULT;
    HRESULT hr;
    r_shared = shared;
    create = m ? (void *)GetProcAddress(m, "Direct3DCreate9Ex") : NULL;
    if (!create || FAILED(create(D3D_SDK_VERSION, &d3d)))
        return FALSE;
    n = IDirect3D9Ex_GetAdapterCount(d3d);   /* the one for the cover's monitor */
    for (a = 0; a < n; a++)
        if (IDirect3D9Ex_GetAdapterMonitor(d3d, a) == mon)
            adapter = a;
    /* zero back buffer width and height: the window's client size; zero
     * count: one back buffer */
    ZeroMemory(&pp, sizeof(pp));
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.hDeviceWindow = cover;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    hr = IDirect3D9Ex_CreateDeviceEx(d3d, adapter, D3DDEVTYPE_HAL, cover,
                                     D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_NOWINDOWCHANGES,
                                     &pp, NULL, &r_dev);
    IDirect3D9Ex_Release(d3d);
    if (FAILED(hr)) {
        r_dev = NULL;
        return FALSE;
    }
    if (FAILED(IDirect3DDevice9Ex_CreateTexture(r_dev, shared->sw, shared->sh, 1, D3DUSAGE_DYNAMIC,
                                                D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &r_tex, NULL))) {
        D3DRelease();
        return FALSE;
    }
    if (shared->mode == MODE_CRT)
        r_ps = LoadShader("CRT");
    if (!r_ps)
        r_ps = LoadShader("BICUBIC");
    return TRUE;
}

/* bits: the stage, 32-bit top-down */
BOOL D3DPresent(const void *bits)
{
    typedef struct { float x, y, z, rhw, u, v; } VERTEX;
    VERTEX q[4];
    D3DLOCKED_RECT lr;
    LONG x, y;
    int i;
    /* -0.5: pixel centres on texel centres */
    float l = (float)r_shared->dest.left - 0.5f, t = (float)r_shared->dest.top - 0.5f;
    float r = (float)r_shared->dest.right - 0.5f, b = (float)r_shared->dest.bottom - 0.5f;
    if (FAILED(IDirect3DTexture9_LockRect(r_tex, 0, &lr, NULL, D3DLOCK_DISCARD)))
        return FALSE;
    for (y = 0; y < r_shared->sh; y++) {
        const DWORD *s = (const DWORD *)bits + y * r_shared->sw;
        DWORD *d = (DWORD *)((BYTE *)lr.pBits + y * lr.Pitch);
        for (x = 0; x < r_shared->sw; x++)
            d[x] = s[x];
    }
    IDirect3DTexture9_UnlockRect(r_tex, 0);
    ZeroMemory(q, sizeof(q));
    q[0].x = l; q[0].y = t;
    q[1].x = r; q[1].y = t; q[1].u = 1.0f;
    q[2].x = l; q[2].y = b; q[2].v = 1.0f;
    q[3].x = r; q[3].y = b; q[3].u = 1.0f; q[3].v = 1.0f;
    for (i = 0; i < 4; i++)
        q[i].rhw = 1.0f;
    IDirect3DDevice9Ex_Clear(r_dev, 0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    if (SUCCEEDED(IDirect3DDevice9Ex_BeginScene(r_dev))) {
        IDirect3DDevice9Ex_SetTexture(r_dev, 0, (IDirect3DBaseTexture9 *)r_tex);
        IDirect3DDevice9Ex_SetSamplerState(r_dev, 0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        IDirect3DDevice9Ex_SetSamplerState(r_dev, 0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        IDirect3DDevice9Ex_SetSamplerState(r_dev, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        IDirect3DDevice9Ex_SetSamplerState(r_dev, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        IDirect3DDevice9Ex_SetFVF(r_dev, D3DFVF_XYZRHW | D3DFVF_TEX1);
        if (r_ps) {
            /* c0: 1/w, 1/h, w, h of the stage; c1: picture size on screen */
            float c[8];
            c[0] = 1.0f / (float)r_shared->sw;
            c[1] = 1.0f / (float)r_shared->sh;
            c[2] = (float)r_shared->sw;
            c[3] = (float)r_shared->sh;
            c[4] = (float)(r_shared->dest.right - r_shared->dest.left);
            c[5] = (float)(r_shared->dest.bottom - r_shared->dest.top);
            c[6] = c[7] = 0.0f;
            IDirect3DDevice9Ex_SetPixelShader(r_dev, r_ps);
            IDirect3DDevice9Ex_SetPixelShaderConstantF(r_dev, 0, c, 2);
        }
        IDirect3DDevice9Ex_DrawPrimitiveUP(r_dev, D3DPT_TRIANGLESTRIP, 2, q, sizeof(q[0]));
        IDirect3DDevice9Ex_EndScene(r_dev);
    }
    return SUCCEEDED(IDirect3DDevice9Ex_PresentEx(r_dev, NULL, NULL, NULL, NULL, 0));
}
