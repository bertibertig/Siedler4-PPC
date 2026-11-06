/* s4bpwatch OUTFILE ADDRESS [HITS [DUMP]]: attaches to S4_Main.exe as a debugger, sets
 * a breakpoint on the entry of the function at ADDRESS (hex) and writes one
 * line per call: count, the 4 dwords at esp (return address, 3 arguments),
 * ecx, the dword at ecx + 8 (an entity's id), and the next 12 dwords of the stack that point into .text (the
 * callers). Detaches after HITS calls (default 100). With DUMP each call also
 * appends the memory at its first argument, the second argument's bytes, to
 * the file DUMP. DUMP "@ecx,LEN" or "@HEXADDR,LEN" instead prints LEN bytes at ecx or at
 * the address on the call's line. Each line also has the logic tick (0x00A32A04 +0x20).
 * Start it at the menu.
 * Build: i686-w64-mingw32-gcc -O2 s4bpwatch.c -o s4bpwatch.exe */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HANDLE proc;

static DWORD read_dword(DWORD address)
{
    DWORD value = 0;
    SIZE_T got;
    ReadProcessMemory(proc, (void *)address, &value, 4, &got);
    return value;
}

int main(int argc, char **argv)
{
    DWORD pid = 0, address = argc > 2 ? strtoul(argv[2], NULL, 16) : 0;
    int limit = argc > 3 ? atoi(argv[3]) : 100, hits = 0, rearm = 0;
    unsigned char int3 = 0xCC, saved = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe;
    FILE *out;
    SIZE_T got;
    DEBUG_EVENT ev;

    pe.dwSize = sizeof pe;
    for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe))
        if (_stricmp(pe.szExeFile, "S4_Main.exe") == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    if (pid == 0 || address == 0 || !DebugActiveProcess(pid)) {
        fprintf(stderr, "cannot attach (pid %lu, error %lu)\n", pid, GetLastError());
        return 1;
    }
    DebugSetProcessKillOnExit(FALSE);
    out = fopen(argv[1], "w");
    while (hits < limit && WaitForDebugEvent(&ev, 600000)) {
        DWORD status = DBG_CONTINUE;
        if (ev.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) {
            proc = ev.u.CreateProcessInfo.hProcess;
            ReadProcessMemory(proc, (void *)address, &saved, 1, &got);
            WriteProcessMemory(proc, (void *)address, &int3, 1, &got);
            FlushInstructionCache(proc, (void *)address, 1);
            fprintf(out, "# attached\n");
            fflush(out);
        } else if (ev.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) {
            break;
        } else if (ev.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            DWORD code = ev.u.Exception.ExceptionRecord.ExceptionCode;
            DWORD at = (DWORD)ev.u.Exception.ExceptionRecord.ExceptionAddress;
            HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, ev.dwThreadId);
            CONTEXT c;
            c.ContextFlags = CONTEXT_FULL;
            if (code == EXCEPTION_BREAKPOINT && at == address) {
                GetThreadContext(thread, &c);
                ++hits;
                fprintf(out, "%d ret %08lx args %ld %ld %ld ecx %08lx [ecx+8] %08lx stack", hits, read_dword(c.Esp),
                        read_dword(c.Esp + 4), read_dword(c.Esp + 8), read_dword(c.Esp + 12), c.Ecx,
                        read_dword(c.Ecx + 8));
                for (int i = 4, found = 0; i < 200 && found < 12; ++i) {
                    DWORD value = read_dword(c.Esp + i * 4);
                    if (value >= 0x401000 && value < 0x5C0000) {
                        fprintf(out, " %08lx", value);
                        ++found;
                    }
                }
                fprintf(out, " tick %lu", read_dword(0x00A32A04) ? read_dword(read_dword(0x00A32A04) + 0x20) : 0);
                if (argc > 4 && argv[4][0] == '@') {
                    char *comma = strchr(argv[4], ',');
                    DWORD from = strncmp(argv[4] + 1, "ecx", 3) == 0 ? c.Ecx : strtoul(argv[4] + 1, NULL, 16);
                    DWORD size = comma ? strtoul(comma + 1, NULL, 0) : 0x40;
                    unsigned char bytes[0x1000];
                    if (size > sizeof bytes)
                        size = sizeof bytes;
                    ReadProcessMemory(proc, (void *)from, bytes, size, &got);
                    fprintf(out, " mem");
                    for (DWORD i = 0; i < size; ++i)
                        fprintf(out, " %02x", bytes[i]);
                }
                fprintf(out, "\n");
                fflush(out);
                if (argc > 4 && argv[4][0] != '@') {
                    DWORD size = read_dword(c.Esp + 8);
                    if (size < 0x1000000) {
                        char *copy = malloc(size);
                        FILE *dump = fopen(argv[4], "ab");
                        ReadProcessMemory(proc, (void *)read_dword(c.Esp + 4), copy, size, &got);
                        fwrite(copy, 1, got, dump);
                        fclose(dump);
                        free(copy);
                    }
                }
                /* step over the original byte, then set the breakpoint again */
                WriteProcessMemory(proc, (void *)address, &saved, 1, &got);
                FlushInstructionCache(proc, (void *)address, 1);
                c.Eip = address;
                c.EFlags |= 0x100;
                SetThreadContext(thread, &c);
                rearm = 1;
            } else if (code == EXCEPTION_SINGLE_STEP && rearm) {
                WriteProcessMemory(proc, (void *)address, &int3, 1, &got);
                FlushInstructionCache(proc, (void *)address, 1);
                rearm = 0;
            } else if (code != EXCEPTION_BREAKPOINT)
                status = DBG_EXCEPTION_NOT_HANDLED;
            if (thread)
                CloseHandle(thread);
        }
        ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, status);
    }
    fclose(out);
    WriteProcessMemory(proc, (void *)address, &saved, 1, &got);
    FlushInstructionCache(proc, (void *)address, 1);
    DebugActiveProcessStop(pid);
    return 0;
}
