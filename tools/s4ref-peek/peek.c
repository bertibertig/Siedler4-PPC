/* Reads memory of the running reference S4_Main.exe (inside the s4ref
   Proton prefix) into a file: peek ADDRESS SIZE OUT. Analysis aid only:
   the output is the original's memory and stays outside the repository.
   Build: i686-w64-mingw32-gcc -O2 -o peek.exe peek.c */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "peek ADDRESS SIZE OUT\n");
        return 2;
    }
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32First(snap, &entry); ok; ok = Process32Next(snap, &entry))
        if (_stricmp(entry.szExeFile, "S4_Main.exe") == 0)
            pid = entry.th32ProcessID;
    CloseHandle(snap);
    if (!pid) {
        fprintf(stderr, "S4_Main.exe not running\n");
        return 1;
    }
    HANDLE process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    unsigned long address = strtoul(argv[1], NULL, 0), size = strtoul(argv[2], NULL, 0);
    unsigned char *buffer = malloc(size);
    SIZE_T got = 0;
    if (!process || !ReadProcessMemory(process, (LPCVOID)address, buffer, size, &got)) {
        fprintf(stderr, "read failed (%lu)\n", GetLastError());
        return 1;
    }
    FILE *out = fopen(argv[3], "wb");
    fwrite(buffer, 1, got, out);
    fclose(out);
    printf("%lu bytes\n", (unsigned long)got);
    return 0;
}
