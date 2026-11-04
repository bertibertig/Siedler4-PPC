/* s4entities OUTFILE: the entity table of the running S4_Main.exe as text, one
 * line per entity: id, kind (+0x0A), type (+0x0C), x, y (+0x18), flags (+0x14),
 * the update slot (+0x30). The port writes the same lines with the autotest
 * command "entities"; line 1 is the tick and the seed.
 * Build: i686-w64-mingw32-gcc -O2 s4entities.c -o s4entities.exe */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>

#define TABLE 0x00738A4C
#define SLOTS 0x10000
#define STATE_POINTER 0x00A32A04

int main(int argc, char **argv)
{
    DWORD pid = 0, state = 0, tick = 0, seed = 0, counter = 0;
    static DWORD table[SLOTS];
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0), proc;
    PROCESSENTRY32 pe;
    SIZE_T got;
    FILE *out;

    pe.dwSize = sizeof pe;
    for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe))
        if (_stricmp(pe.szExeFile, "S4_Main.exe") == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    if (pid == 0) {
        fprintf(stderr, "not running\n");
        return 1;
    }
    proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    ReadProcessMemory(proc, (void *)STATE_POINTER, &state, 4, &got);
    ReadProcessMemory(proc, (void *)(state + 0x20), &tick, 4, &got);
    ReadProcessMemory(proc, (void *)(state + 0x4C), &seed, 4, &got);
    ReadProcessMemory(proc, (void *)(state + 0x50), &counter, 4, &got);
    ReadProcessMemory(proc, (void *)TABLE, table, sizeof table, &got);
    out = fopen(argv[1], "w");
    fprintf(out, "tick %lu seed 0x%08lx counter %lu\n", tick, seed, counter);
    for (int id = 0; id < SLOTS; ++id) {
        unsigned char e[0x34];
        if (table[id] == 0 || !ReadProcessMemory(proc, (void *)table[id], e, sizeof e, &got))
            continue;
        fprintf(out, "%d kind %u type %u at %u %u flags %08lx slot %ld\n", id, e[0x0A], *(unsigned short *)(e + 0x0C),
                *(unsigned int *)(e + 0x18) & 0xFFFF, *(unsigned int *)(e + 0x18) >> 16,
                *(unsigned long *)(e + 0x14), *(long *)(e + 0x30));
    }
    fclose(out);
    return 0;
}
