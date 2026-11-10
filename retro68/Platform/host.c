/* S4 PPC: the shell of the 32-bit Linux host build (tools/host_run.sh)
 * in place of sdl.c: no window, no input device, the log on stderr. A
 * debugging aid (gdb, fast turnaround); the Mac stays the reference.
 *
 * S4_ROOT          bundle folder (the virtual root of all paths)
 * S4_HOST_SECONDS  close the game window after this many seconds
 * S4_MCI_DUMP      file that receives the CD audio played (mci_cdaudio.c)
 * S4_HOST_SHOT     BMP of the primary surface, written when the window
 *                    is closed after S4_HOST_SECONDS, or at
 * S4_HOST_SHOT_AT  this many seconds
 * S4_HOST_ESCAPE_AT  Escape is pressed (and released 0.2 s later)
 * S4_HOST_SCRIPT   input script, one command per line ('#' comments):
 *                    wait <ms>, move <x> <y>, click <x> <y> (game picture
 *                    coordinates), key <Escape|Return|Space|letter>,
 *                    shot <file.bmp> [pointer], camera <x> <y> (the tile
 *                    to the screen's middle), tile <x> <y> [right] (a
 *                    click on the tile); the window closes at its end
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "s4_trace.h"
#include "win32.h"
#include "ddraw.h"
#include "s4_platform.h"

static DWORD gStartTick;
static DWORD gRunMilliseconds;
static int gCloseSent;

static void WriteLog(const char *format, va_list arguments)
{
    fprintf(stderr, "%7lu ", (unsigned long)(GetTickCount() - gStartTick));
    vfprintf(stderr, format, arguments);
    fputc('\n', stderr);
}

void S4Log(const char *format, ...)
{
#if defined(S4_DEBUG_BUILD)
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
#else
    (void)format;
#endif
}

void S4LogAlways(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
}

static LONG gMouseX, gMouseY;

/* The primary surface as a 24-bit BMP (RGB565 expanded), with the
   software mouse pointer if asked. */
static void WriteShot(const char *path, int pointer)
{
    unsigned int width, height, pitch, x, y;
    const unsigned short *pixels = S4DDrawPrimary(&width, &height, &pitch);
    unsigned char header[54] = {'B', 'M'};
    unsigned int row = (width * 3 + 3) & ~3u, size = 54 + row * height;
    unsigned char *line;
    FILE *file;

    RECT drawn;

    if (pixels == NULL || (file = fopen(path, "wb")) == NULL)
        return;
    if (pointer)
        S4CursorDraw((unsigned short *)pixels, pitch, (int)width, (int)height, (int)gMouseX, (int)gMouseY, &drawn);
    S4WriteLE32(header + 2, size);
    S4WriteLE32(header + 10, 54);
    S4WriteLE32(header + 14, 40);
    S4WriteLE32(header + 18, width);
    S4WriteLE32(header + 22, height);
    S4WriteLE16(header + 26, 1);
    S4WriteLE16(header + 28, 24);
    fwrite(header, 1, sizeof(header), file);
    line = (unsigned char *)calloc(row, 1);
    for (y = height; y-- > 0;) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels + y * pitch);
        for (x = 0; x < width; ++x) {
            unsigned p = from[x], r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
            line[x * 3] = (unsigned char)((b << 3) | (b >> 2));
            line[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            line[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        fwrite(line, 1, row, file);
    }
    free(line);
    fclose(file);
    if (pointer)
        S4CursorUndraw((unsigned short *)pixels, pitch);
    S4Log("host: primary surface %ux%u written to %s", width, height, path);
}

/* S4_HOST_SCRIPT: the subset of the autotest commands (s4_autotest.c)
   the host needs to walk through the menus. */
static FILE *gScript;
static DWORD gScriptWait;
static UINT gKeyUp;
static DWORD gKeyUpAt;

static void CursorPos(LONG *x, LONG *y)
{
    *x = gMouseX;
    *y = gMouseY;
}

static void SetPointerPos(int x, int y)
{
    gMouseX = x;
    gMouseY = y;
}

static LPARAM MouseLParam(void)
{
    return (LPARAM)((gMouseY << 16) | (gMouseX & 0xffff));
}

static unsigned int gScriptTick;

static void ScriptStep(void)
{
    char line[160], command[16], argument[128];
    int x, y;

    if (gKeyUp && GetTickCount() >= gKeyUpAt) {
        S4SetKeyState((int)gKeyUp, 0);
        S4PostInput(WM_KEYUP, gKeyUp, 0xC0000001);
        gKeyUp = 0;
    }
    while (gScript != NULL && GetTickCount() >= gScriptWait && g_nS4LogicTick >= gScriptTick && S4MainWindow()) {
        gScriptTick = 0;               /* reached; the next game counts from 0 again */
        if (!fgets(line, sizeof(line), gScript)) {
            fclose(gScript);
            gScript = NULL;
            S4Log("host script: end, closing the window");
            PostMessageA(S4MainWindow(), WM_CLOSE, 0, 0);
            return;
        }
        if (line[0] == '#' || sscanf(line, "%15s %127[^\n]", command, argument) < 1)
            continue;
        S4Log("host script: %s", strtok(line, "\n"));
        if (strcmp(command, "trace") == 0) {
            S4TraceOpen();
        } else if (strcmp(command, "entities") == 0) {
            S4DumpEntities(argument);
        } else if (strcmp(command, "view") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            S4ViewEntity(x, y);
        } else if (strcmp(command, "camera") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            S4CameraTo(x, y);
        } else if (strcmp(command, "tile") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            int right = strstr(argument, "right") != NULL, sx, sy;

            if (!S4TileOnScreen(x, y, &sx, &sy)) {
                S4Log("host script: tile %d %d is not on the screen", x, y);
                continue;
            }
            gMouseX = sx;
            gMouseY = sy;
            S4PostInput(WM_MOUSEMOVE, 0, MouseLParam());
            if (right) {
                S4SetKeyState(VK_RBUTTON, 1);
                S4PostInput(WM_RBUTTONDOWN, 0, MouseLParam());
                S4SetKeyState(VK_RBUTTON, 0);
                S4PostInput(WM_RBUTTONUP, 0, MouseLParam());
            } else {
                S4PostInput(WM_LBUTTONDOWN, MK_LBUTTON, MouseLParam());
                S4PostInput(WM_LBUTTONUP, 0, MouseLParam());
            }
        } else if (strcmp(command, "net") == 0) {
            char *end;
            unsigned long message = strtoul(argument, &end, 0), wParam = strtoul(end, &end, 0);

            S4SendNetMessage((unsigned int)message, (unsigned int)wParam, (unsigned int)strtoul(end, NULL, 0));
        } else if (strcmp(command, "tick") == 0) {
            gScriptTick = (unsigned int)atoi(argument);
        } else if (strcmp(command, "wait") == 0) {
            gScriptWait = GetTickCount() + (DWORD)atoi(argument);
        } else if (strcmp(command, "move") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            gMouseX = x;
            gMouseY = y;
            S4PostInput(WM_MOUSEMOVE, 0, MouseLParam());
        } else if (strcmp(command, "click") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            gMouseX = x;
            gMouseY = y;
            S4PostInput(WM_MOUSEMOVE, 0, MouseLParam());
            S4PostInput(WM_LBUTTONDOWN, MK_LBUTTON, MouseLParam());
            S4PostInput(WM_LBUTTONUP, 0, MouseLParam());
        } else if ((strcmp(command, "down") == 0 || strcmp(command, "up") == 0) &&
                   sscanf(argument, "%d %d", &x, &y) == 2) {
            int right = strstr(argument, "right") != NULL, down = command[0] == 'd';

            gMouseX = x;
            gMouseY = y;
            S4SetKeyState(right ? VK_RBUTTON : VK_LBUTTON, down);
            S4PostInput(WM_MOUSEMOVE, 0, MouseLParam());
            S4PostInput(right ? (down ? WM_RBUTTONDOWN : WM_RBUTTONUP) : (down ? WM_LBUTTONDOWN : WM_LBUTTONUP),
                        0, MouseLParam());
        } else if (strcmp(command, "key") == 0) {
            UINT key = strcmp(argument, "Escape") == 0 ? VK_ESCAPE : strcmp(argument, "Return") == 0 ? VK_RETURN
                     : strcmp(argument, "Space") == 0 ? VK_SPACE : strcmp(argument, "Left") == 0 ? VK_LEFT
                     : strcmp(argument, "Right") == 0 ? VK_RIGHT : strcmp(argument, "Up") == 0 ? VK_UP
                     : strcmp(argument, "Down") == 0 ? VK_DOWN : strcmp(argument, "Backspace") == 0 ? VK_BACK
                     : strcmp(argument, "F12") == 0 ? VK_F12
                     : strncmp(argument, "Keypad ", 7) == 0 ? (UINT)(VK_NUMPAD0 + argument[7] - '0')
                     : (UINT)(unsigned char)argument[0];

            S4SetKeyState((int)key, 1);
            S4PostInput(WM_KEYDOWN, key, 0x00000001);
            gKeyUp = key;
            gKeyUpAt = GetTickCount() + 150;
        } else if (strcmp(command, "shot") == 0) {
            char *flag = strchr(argument, ' ');

            if (flag != NULL)
                *flag++ = 0;
            WriteShot(argument, flag != NULL && strcmp(flag, "pointer") == 0);
        } else {
            S4Log("host script: unknown command %s", command);
        }
    }
}

static double EnvSeconds(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? atof(value) : -1.0;
}

static void PumpEvents(BOOL wait)
{
    static int shotDone, escapeState;
    double now = (GetTickCount() - gStartTick) / 1000.0;
    double shotAt = EnvSeconds("S4_HOST_SHOT_AT"), escapeAt = EnvSeconds("S4_HOST_ESCAPE_AT");

    ScriptStep();
    if (shotAt >= 0 && !shotDone && now >= shotAt && getenv("S4_HOST_SHOT")) {
        WriteShot(getenv("S4_HOST_SHOT"), 0);
        shotDone = 1;
    }
    if (escapeAt >= 0 && escapeState == 0 && now >= escapeAt) {
        S4Log("host: Escape pressed");
        S4PostInput(WM_KEYDOWN, VK_ESCAPE, 0x00010001);
        escapeState = 1;
    } else if (escapeState == 1 && now >= escapeAt + 0.2) {
        S4PostInput(WM_KEYUP, VK_ESCAPE, 0xC0010001);
        escapeState = 2;
    }
    if (gRunMilliseconds && !gCloseSent && GetTickCount() - gStartTick >= gRunMilliseconds &&
        S4MainWindow()) {
        S4Log("host: %lu ms elapsed, closing the window", (unsigned long)gRunMilliseconds);
        if (getenv("S4_HOST_SHOT") && EnvSeconds("S4_HOST_SHOT_AT") < 0)
            WriteShot(getenv("S4_HOST_SHOT"), 0);
        PostMessageA(S4MainWindow(), WM_CLOSE, 0, 0);
        gCloseSent = 1;
    }
    if (wait) {
        /* GetMessage with an empty queue: let the clock move on. */
        struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
    }
}

int S4PlatformInitialize(void)
{
    const char *seconds = getenv("S4_HOST_SECONDS");

    gStartTick = GetTickCount();
    if (seconds && *seconds)
        gRunMilliseconds = (DWORD)(atof(seconds) * 1000.0);
    gpS4PumpEvents = PumpEvents;
    gpS4GetCursorPos = CursorPos;
    gpS4SetCursorPos = SetPointerPos;
    if (getenv("S4_HOST_SCRIPT") && (gScript = fopen(getenv("S4_HOST_SCRIPT"), "r")) == NULL)
        S4LogAlways("host: script %s not found", getenv("S4_HOST_SCRIPT"));
    S4Log("S4 host build startup (root %s)", getenv("S4_ROOT") ? getenv("S4_ROOT") : ".");
    return 1;
}

void S4PlatformShutdown(void)
{
}

int main(void)
{
    int result;

    if (!S4PlatformInitialize())
        return 1;
    result = WinMain((HINSTANCE)1, NULL, GetCommandLineA(), SW_SHOWNORMAL);
    S4Log("host: WinMain returned %d", result);
    S4PlatformShutdown();
    return result;
}
