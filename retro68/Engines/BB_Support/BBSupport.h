// BB_Support.dll (Blue Byte support library, V0x146): trace files, error
// handling, module information. Reconstructed: the trace file functions
// S4_Main uses at start-up; the exception/crash-report side has no
// counterpart on Mac OS 9 and is a set of no-ops (see BBSupport.cpp).
#ifndef BBSUPPORT_H
#define BBSUPPORT_H

void BBSupportSetErrorHandlingMode(int mode);
void BBSupportOpenTraceFile(int mode, const char *path);
void BBSupportSmartOpenTraceFile(const char *directory, const char *name);
void BBSupportCloseTraceFile();
void BBSupportTracePrint(unsigned int level, const char *text);
void BBSupportTracePrintF(unsigned int level, const char *format, ...);
void BBSupportEnableTraceLevel(unsigned int level);
void BBSupportDisableTraceLevel(unsigned int level);
void BBSupportTraceDumpModules();
unsigned int BBSupportDllVersion();
const char *BBSupportDllVersionString();
bool BBSupportIsDevelopmentMachine();
unsigned int BBSupportDevelopmentMachineId();
unsigned int BBSupportGetModuleTimeDateStamp(void *module);
int BBSupportLoadDbgHelpDll(int load);
void BBSupportActivateUnhandledExceptionFilter();
void BBSupportActivateNewHandler();
void BBSupportActivateDbgReportHook();

#endif
