/* s4trace OUTFILE [SECONDS]: follows the original's trace ring in the running
 * S4_Main.exe and writes every entry as a line of text. The ring: pointer
 * 0x0065D588 -> { int index (next slot, & 0x7FF; < 0 is off), int ?, 0x800
 * entries of 0x18 bytes: format, 5 arguments }. A negative index is set to 0,
 * so the ring runs; start it before the game starts, for CGameRun::Init's lines.
 * It polls without pause (one busy core): Init writes faster than a 1 ms sleep.
 * Build: i686-w64-mingw32-gcc -O2 s4trace.c -o s4trace.exe */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RING_PTR 0x0065D588
#define ENTRIES 0x800
#define HOLD 0x40000

static HANDLE proc;

static void read_string(DWORD address, char *out, int size)
{
    SIZE_T got = 0;
    out[0] = 0;
    if (address != 0 && ReadProcessMemory(proc, (void *)address, out, size - 1, &got))
        out[got] = 0;
    out[size - 1] = 0;
}

/* The formats are constant strings of the exe: read each once. */
static void read_format(DWORD address, char *out)
{
    static struct { DWORD address; char text[256]; } cache[512];
    unsigned slot = (address * 2654435761u) >> 23;
    while (cache[slot].address != 0 && cache[slot].address != address)
        slot = (slot + 1) & 511;
    if (cache[slot].address == 0) {
        cache[slot].address = address;
        read_string(address, cache[slot].text, 256);
    }
    strcpy(out, cache[slot].text);
}

/* The format with the entry's arguments: %s reads the string from the
 * process, %f takes two dwords, everything else one. */
static void write_entry(FILE *f, const DWORD *e)
{
    char fmt[256], one[32], text[256];
    const char *p;
    int arg = 1;
    read_format(e[0], fmt);
    for (p = fmt; *p; ++p) {
        int n = 0;
        if (*p != '%') {
            fputc(*p == '\n' || *p == '\r' ? ' ' : *p, f);
            continue;
        }
        one[n++] = *p++;
        while (*p && strchr("-+ #0123456789.lh", *p) && n < 28)
            one[n++] = *p++;
        if (!*p)
            break;
        one[n++] = *p;
        one[n] = 0;
        if (*p == '%')
            fputc('%', f);
        else if (arg > 5)
            fputs("?", f);
        else if (*p == 's') {
            read_string(e[arg++], text, sizeof text);
            fprintf(f, one, text);
        } else if (*p == 'f' || *p == 'g' || *p == 'e') {
            double d = 0;
            if (arg <= 4)
                memcpy(&d, &e[arg], 8);
            arg += 2;
            fprintf(f, one, d);
        } else
            fprintf(f, one, e[arg++]);
    }
    fputc('\n', f);
}

int main(int argc, char **argv)
{
    DWORD pid = 0, base = 0;
    static DWORD hold[HOLD * 6];
    int held = 0;
    int last = -1;
    DWORD end, seconds = argc > 2 ? atoi(argv[2]) : 600;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe;
    FILE *out;
    SIZE_T got;

    pe.dwSize = sizeof pe;
    for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe))
        if (_stricmp(pe.szExeFile, "S4_Main.exe") == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    if (pid == 0) {
        fprintf(stderr, "not running\n");
        return 1;
    }
    proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION
                       | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!ReadProcessMemory(proc, (void *)RING_PTR, &base, 4, &got) || base == 0) {
        fprintf(stderr, "no ring\n");
        return 1;
    }
    out = fopen(argv[1], "w");
    end = GetTickCount() + seconds * 1000;
    while (GetTickCount() < end) {
        int index = 0;
        if (!ReadProcessMemory(proc, (void *)base, &index, 4, &got))
            break;
        if (index < 0) {
            int zero = 0;
            fprintf(out, "# ring was off (%d), switched on\n", index);
            WriteProcessMemory(proc, (void *)base, &zero, 4, &got);
            index = 0;
        }
        if (last < 0)
            last = index;
        if (index != last) {
            /* Only the new entries, kept raw: formatting is too slow for
             * CGameRun::Init's burst of thousands of lines. */
            int n = (index - last) & (ENTRIES - 1), i;
            int first = last & (ENTRIES - 1), part = first + n > ENTRIES ? ENTRIES - first : n;
            if (held + n > HOLD) {
                for (i = 0; i < held; ++i)
                    write_entry(out, &hold[i * 6]);
                fflush(out);
                held = 0;
            }
            if (!ReadProcessMemory(proc, (void *)(base + 8 + first * 0x18), &hold[held * 6], part * 0x18, &got))
                break;
            if (part < n
                && !ReadProcessMemory(proc, (void *)(base + 8), &hold[(held + part) * 6], (n - part) * 0x18, &got))
                break;
            held += n;
            last = index;
        } else if (held > 0) {
            for (int i = 0; i < held; ++i)
                write_entry(out, &hold[i * 6]);
            fflush(out);
            held = 0;
        }
    }
    for (int i = 0; i < held; ++i)
        write_entry(out, &hold[i * 6]);
    fclose(out);
    return 0;
}
