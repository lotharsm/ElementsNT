/*
 * Recognise the projector (projectors.h) and lift its Windows NT check, so
 * it opens XObjects as on Windows 95.
 */
#include "elementsnt.h"
#include "projectors.h"

static const PROJECTOR *g_projector;   /* this process's projector */

/* CRC32 as zip and 7-Zip compute it */
static DWORD Crc32(const BYTE *p, DWORD n)
{
    DWORD table[256], c;
    int i, k;
    for (i = 0; i < 256; i++) {
        for (c = i, k = 0; k < 8; k++)
            c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : c >> 1;
        table[i] = c;
    }
    for (c = 0xFFFFFFFF; n--; p++)
        c = table[(c ^ *p) & 0xFF] ^ (c >> 8);
    return ~c;
}

/* CRC32 of this process's EXE file, 0 if it can't be read */
static DWORD ExeCrc32(void)
{
    char path[MAX_PATH];
    HANDLE file, map;
    const BYTE *view;
    DWORD crc = 0;
    if (!GetModuleFileNameA(NULL, path, MAX_PATH))
        return 0;
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    map = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
    view = map ? MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0) : NULL;
    if (view) {
        crc = Crc32(view, GetFileSize(file, NULL));
        UnmapViewOfFile(view);
    }
    if (map)
        CloseHandle(map);
    CloseHandle(file);
    return crc;
}

BOOL FindProjector(void)
{
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
    DWORD crc = 0;
    int i;
    for (i = 0; i < sizeof(g_projectors) / sizeof(g_projectors[0]); i++) {
        if (g_projectors[i].stamp != nt->FileHeader.TimeDateStamp)
            continue;
        if (!crc)
            crc = ExeCrc32();   /* read the file only for a known timestamp */
        if (g_projectors[i].crc == crc) {
            g_projector = &g_projectors[i];
            return TRUE;
        }
    }
    return FALSE;
}

/* The 5-byte call to IsWindowsNT() becomes "xor eax,eax" and three nops:
 * not NT. FALSE if the bytes there are not the expected ones, e.g. already
 * patched. */
BOOL PatchNtGate(void)
{
    BYTE *p = (BYTE *)GetModuleHandleA(NULL) + g_projector->gate;
    DWORD old;
    int i;
    for (i = 0; i < 5; i++)
        if (p[i] != g_projector->call[i])
            return FALSE;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old))
        return FALSE;
    p[0] = 0x33;                  /* xor eax,eax */
    p[1] = 0xC0;
    p[2] = p[3] = p[4] = 0x90;    /* nop */
    VirtualProtect(p, 5, old, &old);
    return TRUE;
}
