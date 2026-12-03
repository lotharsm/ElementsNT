/*
 * The projectors ElementsNT works with. A projector counts only if both its
 * build timestamp (PE header) and the CRC32 of the whole EXE file match.
 *
 * gate is the RVA where the projector calls its Windows NT check before it
 * opens XObjects; call holds the instruction there, e.g. for USA:
 *   0049C491: E8 2C 27 F7 FF   call 0040EBC2   ; IsWindowsNT()
 *   0049C496: 85 C0 75 44      test eax,eax / jne fail
 * The builds 348E50xx share their code; their EXEs differ in resources and
 * in the movie appended to them.
 */
typedef struct {
    DWORD stamp;     /* PE header TimeDateStamp */
    DWORD crc;       /* CRC32 of the EXE file */
    DWORD gate;      /* RVA of the call to IsWindowsNT() */
    BYTE call[5];    /* the call instruction there */
} PROJECTOR;

static const PROJECTOR g_projectors[] = {
    /* USA: MVM\MVM.EXE */
    { 0x348E5009, 0xC766DEF7, 0x9C491, { 0xE8, 0x2C, 0x27, 0xF7, 0xFF } },
    /* Germany, 1999-01-26 and 1999-05-10: MVM\MVM.EXE */
    { 0x348E5009, 0x0CF11643, 0x9C491, { 0xE8, 0x2C, 0x27, 0xF7, 0xFF } },
    /* Italy: MVM\MVM.EXE */
    { 0x348E5009, 0x77D66212, 0x9C491, { 0xE8, 0x2C, 0x27, 0xF7, 0xFF } },
    /* France: MdE\mde.exe */
    { 0x348E5025, 0xFDED7930, 0x9C491, { 0xE8, 0x2C, 0x27, 0xF7, 0xFF } },
    /* Japan: MVM.EXE */
    { 0x348E5056, 0x9E6F01FD, 0x9C491, { 0xE8, 0x2C, 0x27, 0xF7, 0xFF } },
    /* Belgium, Netherlands: MvM\MvM.exe */
    { 0x33FDFB58, 0xF48002C6, 0x9C2E0, { 0xE8, 0x21, 0x29, 0xF7, 0xFF } },
};
