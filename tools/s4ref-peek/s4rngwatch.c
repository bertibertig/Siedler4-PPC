/* s4rngwatch OUTFILE [WRITES]: attaches to S4_Main.exe as a debugger. At
 * CGameRun::Init (0x004E4710) it sets a hardware watchpoint on the logic RNG's
 * seed (*0x00A32A04 + 0x4C) and writes one line per write: count, the writing
 * code's address, the new seed, the counter (+0x50), the tick (+0x20). Start
 * it before the game starts; it detaches after WRITES writes (default 2000).
 * With a third argument "now" it attaches to a running game instead and
 * arms the watchpoint on the main thread at once (the debugger slows the
 * game, so a late start keeps the scripted inputs on their ticks).
 * Build: i686-w64-mingw32-gcc -O2 s4rngwatch.c -o s4rngwatch.exe */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INIT_ADDRESS 0x004E4710
#define STATE_POINTER 0x00A32A04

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
    DWORD pid = 0, state = 0;
    int limit = argc > 2 ? atoi(argv[2]) : 2000, writes = 0, armed = 0;
    int now = argc > 3 && strcmp(argv[3], "now") == 0;
    unsigned char int3 = 0xCC, saved = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    HANDLE threads[256] = {0};
    PROCESSENTRY32 pe;
    FILE *out;
    SIZE_T got;
    DEBUG_EVENT ev;

    pe.dwSize = sizeof pe;
    for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe))
        if (_stricmp(pe.szExeFile, "S4_Main.exe") == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    if (pid == 0 || !DebugActiveProcess(pid)) {
        fprintf(stderr, "cannot attach (pid %lu, error %lu)\n", pid, GetLastError());
        return 1;
    }
    DebugSetProcessKillOnExit(FALSE);
    out = fopen(argv[1], "w");
    while (writes < limit && WaitForDebugEvent(&ev, 600000)) {
        DWORD status = DBG_CONTINUE;
        if (ev.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) {
            proc = ev.u.CreateProcessInfo.hProcess;
            if (now && (state = read_dword(STATE_POINTER)) != 0) {
                CONTEXT c;
                HANDLE thread = ev.u.CreateProcessInfo.hThread;
                c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
                GetThreadContext(thread, &c);
                c.Dr0 = state + 0x4C;
                c.Dr7 = 0xD0001;
                SetThreadContext(thread, &c);
                armed = 1;
                fprintf(out, "# attached late: state 0x%08lx seed 0x%08lx counter %lu tick %lu\n", state,
                        read_dword(state + 0x4C), read_dword(state + 0x50), read_dword(state + 0x20));
                fflush(out);
                ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, DBG_CONTINUE);
                continue;
            }
            ReadProcessMemory(proc, (void *)INIT_ADDRESS, &saved, 1, &got);
            WriteProcessMemory(proc, (void *)INIT_ADDRESS, &int3, 1, &got);
            FlushInstructionCache(proc, (void *)INIT_ADDRESS, 1);
            fprintf(out, "# attached\n");
        } else if (ev.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) {
            break;
        } else if (ev.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            DWORD code = ev.u.Exception.ExceptionRecord.ExceptionCode;
            DWORD at = (DWORD)ev.u.Exception.ExceptionRecord.ExceptionAddress;
            HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, ev.dwThreadId);
            CONTEXT c;
            c.ContextFlags = CONTEXT_FULL | CONTEXT_DEBUG_REGISTERS;
            if (code == EXCEPTION_BREAKPOINT && at == INIT_ADDRESS && !armed) {
                GetThreadContext(thread, &c);
                WriteProcessMemory(proc, (void *)INIT_ADDRESS, &saved, 1, &got);
                FlushInstructionCache(proc, (void *)INIT_ADDRESS, 1);
                c.Eip = INIT_ADDRESS;
                state = read_dword(STATE_POINTER);
                c.Dr0 = state + 0x4C;
                c.Dr7 = 0xD0001;  /* DR0: 4 byte writes, local */
                SetThreadContext(thread, &c);
                armed = 1;
                fprintf(out, "# init: state 0x%08lx seed 0x%08lx counter %lu\n", state,
                        read_dword(state + 0x4C), read_dword(state + 0x50));
                fflush(out);
            } else if (code == EXCEPTION_SINGLE_STEP && armed) {
                GetThreadContext(thread, &c);
                if (c.Dr6 & 1) {
                    ++writes;
                    fprintf(out, "%d %08lx seed %08lx counter %lu tick %lu\n", writes, c.Eip,
                            read_dword(state + 0x4C), read_dword(state + 0x50),
                            read_dword(state + 0x20));
                    c.Dr6 = 0;
                    SetThreadContext(thread, &c);
                } else
                    status = DBG_EXCEPTION_NOT_HANDLED;
            } else if (code != EXCEPTION_BREAKPOINT)
                status = DBG_EXCEPTION_NOT_HANDLED;
            if (thread)
                CloseHandle(thread);
        }
        ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, status);
    }
    fclose(out);
    DebugActiveProcessStop(pid);
    (void)threads;
    return 0;
}
