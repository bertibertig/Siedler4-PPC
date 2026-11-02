/* GDI text metrics probe (S4 PPC, docs/findings.md "Windows Arial metrics").
 * Writes C:\S4FONTS.TXT: Arial at cell/em heights 10-30, weights 400/700,
 * ANTIALIASED_QUALITY: GetTextMetrics, the DrawText height of three lines
 * and the GetTextExtentPoint32 width of a sample string. No C runtime, so
 * it runs on Windows 95/98 as well:
 *
 *   i686-w64-mingw32-gcc -O1 -mwindows -nostdlib -e _Start@0 \
 *       -fno-stack-protector -o probe.exe tools/gdi_probe.c \
 *       -lgdi32 -luser32 -lkernel32
 *
 * Measured 2026-11-02 in a copy of a Windows 98 SE disk under qemu
 * (copied into the Autostart folder with mtools, result read back the
 * same way). */
#include <windows.h>

void __stdcall Start(void) {
    HANDLE f = CreateFileA("C:\\S4FONTS.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    HDC dc = CreateCompatibleDC(NULL);
    char line[256]; DWORD n; int h, w, s;
    for (w = 400; w <= 700; w += 300)
    for (s = -1; s <= 1; s += 2)
    for (h = 10; h <= 30; ++h) {
        HFONT font = CreateFontA(s * h, 0, 0, 0, w, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, 4, DEFAULT_PITCH, "Arial");
        HFONT old = (HFONT)SelectObject(dc, font);
        TEXTMETRICA tm; RECT r = {0, 0, 400, 0}; SIZE sz;
        GetTextMetricsA(dc, &tm);
        DrawTextA(dc, "Ag\nAg\nAg", -1, &r, DT_CALCRECT);
        GetTextExtentPoint32A(dc, "Wir sind als Forscher", 21, &sz);
        n = wsprintfA(line, "w=%d h=%d tmHeight=%d asc=%d desc=%d int=%d ext=%d ave=%d max=%d draw3=%d ext21=%d\r\n",
                w, s * h, (int)tm.tmHeight, (int)tm.tmAscent, (int)tm.tmDescent, (int)tm.tmInternalLeading,
                (int)tm.tmExternalLeading, (int)tm.tmAveCharWidth, (int)tm.tmMaxCharWidth, (int)r.bottom, (int)sz.cx);
        WriteFile(f, line, n, &n, NULL);
        SelectObject(dc, old); DeleteObject(font);
    }
    CloseHandle(f);
    ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE, 0);
    ExitProcess(0);
}
