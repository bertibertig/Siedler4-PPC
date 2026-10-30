#ifndef S4_MMIO_H
#define S4_MMIO_H

/* S4 PPC: WINMM's RIFF file I/O (mmio*) as the game's WAV loader uses
 * it (mmio.c): files opened by Windows path or memory files (FOURCC_MEM
 * with a caller's buffer), chunk descend/ascend, read and seek. All RIFF
 * fields are little-endian and read byte by byte. */

#include "win32.h"

typedef DWORD FOURCC;
typedef void *HMMIO;
typedef char *HPSTR;
typedef LONG (CALLBACK *LPMMIOPROC)(LPSTR info, UINT message, LPARAM param1, LPARAM param2);

#define mmioFOURCC(a, b, c, d) ((DWORD)(BYTE)(a) | ((DWORD)(BYTE)(b) << 8) | ((DWORD)(BYTE)(c) << 16) | ((DWORD)(BYTE)(d) << 24))
#define FOURCC_RIFF mmioFOURCC('R', 'I', 'F', 'F')
#define FOURCC_LIST mmioFOURCC('L', 'I', 'S', 'T')
#define FOURCC_MEM mmioFOURCC('M', 'E', 'M', ' ')

#define MMIO_READ 0x00000000
#define MMIO_WRITE 0x00000001
#define MMIO_READWRITE 0x00000002
#define MMIO_ALLOCBUF 0x00010000
#define MMIO_FINDCHUNK 0x0010
#define MMIO_FINDRIFF 0x0020
#define MMIO_FINDLIST 0x0040
#define MMIOERR_CHUNKNOTFOUND 265
#define MMIOERR_CANNOTREAD 261
#define SEEK_SET_MMIO 0

/* 0x48 bytes, as the game builds it. */
typedef struct {
    DWORD dwFlags;
    FOURCC fccIOProc;
    LPMMIOPROC pIOProc;
    UINT wErrorRet;
    HANDLE htask;
    LONG cchBuffer;
    HPSTR pchBuffer;
    HPSTR pchNext;
    HPSTR pchEndRead;
    HPSTR pchEndWrite;
    LONG lBufOffset;
    LONG lDiskOffset;
    DWORD adwInfo[3];
    DWORD dwReserved1;
    DWORD dwReserved2;
    HMMIO hmmio;
} MMIOINFO, *LPMMIOINFO;

typedef struct {
    FOURCC ckid;
    DWORD cksize;
    FOURCC fccType;
    DWORD dwDataOffset;
    DWORD dwFlags;
} MMCKINFO, *LPMMCKINFO;

typedef struct {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
} WAVEFORMATEX, *LPWAVEFORMATEX;
#define WAVE_FORMAT_PCM 1

#ifdef __cplusplus
extern "C" {
#endif

HMMIO mmioOpenA(LPSTR fileName, LPMMIOINFO info, DWORD flags);
MMRESULT mmioClose(HMMIO handle, UINT flags);
LONG mmioRead(HMMIO handle, HPSTR buffer, LONG count);
LONG mmioSeek(HMMIO handle, LONG offset, int origin);
MMRESULT mmioDescend(HMMIO handle, LPMMCKINFO chunk, const MMCKINFO *parent, UINT flags);
MMRESULT mmioAscend(HMMIO handle, LPMMCKINFO chunk, UINT flags);

/* Movable memory (the game's WAV images): handles are the pointers. */
typedef void *HGLOBAL;
#define GMEM_FIXED 0x0000
#define GMEM_MOVEABLE 0x0002
#define GMEM_ZEROINIT 0x0040
HGLOBAL GlobalAlloc(UINT flags, DWORD bytes);
LPVOID GlobalLock(HGLOBAL memory);
BOOL GlobalUnlock(HGLOBAL memory);
HGLOBAL GlobalFree(HGLOBAL memory);
HGLOBAL GlobalHandle(const void *memory);
BOOL FreeResource(HGLOBAL resource);

#ifdef __cplusplus
}
#endif

#endif
