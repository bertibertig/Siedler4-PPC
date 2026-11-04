/* S4 PPC: the logic trace (s4_trace.h). */

#include "s4_trace.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int g_nS4Trace;
unsigned int g_nS4LogicTick;
static FILE *gTraceFile;
static char gTraceLast[256];
static unsigned int gTraceLines;

static void TraceWriteLast(void)
{
    if (gTraceLast[0] != 0)
        fputs(gTraceLast, gTraceFile);
    gTraceLast[0] = 0;
}

void S4TracePrint(const char *format, ...)
{
    va_list args;

    if (gTraceFile == NULL)
        return;
    TraceWriteLast();
    va_start(args, format);
    vsnprintf(gTraceLast, sizeof(gTraceLast) - 1, format, args);
    va_end(args);
    strcat(gTraceLast, "\n");
    ++gTraceLines;
}

void S4TraceDropLast(void)
{
    gTraceLast[0] = 0;
}

unsigned int S4TraceLines(void)
{
    return gTraceLines;
}

void S4TraceFlush(void)
{
    if (gTraceFile != NULL) {
        TraceWriteLast();
        fflush(gTraceFile);
    }
}

void S4TraceOpen(void)
{
    if (gTraceFile == NULL)
        gTraceFile = fopen("S4TRACE.txt", "w");
    g_nS4Trace = gTraceFile != NULL;
}
