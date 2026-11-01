/* peekm LISTFILE: lines "ADDRESS SIZE OUT"; also "deref ADDRESS OFFSET SIZE OUT" reads *(u32*)ADDRESS + OFFSET. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    DWORD pid = 0; HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 e; e.dwSize = sizeof(e);
    for (BOOL ok = Process32First(snap, &e); ok; ok = Process32Next(snap, &e))
        if (_stricmp(e.szExeFile, "S4_Main.exe") == 0) pid = e.th32ProcessID;
    CloseHandle(snap);
    if (!pid) { fprintf(stderr, "not running\n"); return 1; }
    HANDLE p = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    FILE *list = fopen(argv[1], "r"); char line[1024];
    while (fgets(line, sizeof line, list)) {
        char out[800]; unsigned long a, n, off = 0; SIZE_T got = 0;
        if (sscanf(line, "deref %li %li %li %799s", &a, &off, &n, out) == 4) {
            DWORD v = 0; ReadProcessMemory(p, (void *)a, &v, 4, &got); a = v + off;
        } else if (sscanf(line, "%li %li %799s", &a, &n, out) != 3) continue;
        unsigned char *buf = calloc(1, n);
        ReadProcessMemory(p, (void *)a, buf, n, &got);
        FILE *f = fopen(out, "wb"); fwrite(buf, 1, n, f); fclose(f); free(buf);
    }
    return 0;
}
