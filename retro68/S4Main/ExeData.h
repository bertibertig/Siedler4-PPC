// Port helper: tables the original keeps inside S4_Main.exe, read from
// S4ExeData.dat, which tools/make_exedata.py extracts from the user's own
// executable at bundle time (the data never enters the repository).
#ifndef S4MAIN_EXEDATA_H
#define S4MAIN_EXEDATA_H

// The table's bytes as in the exe (little-endian), NULL when missing.
const unsigned char *GetExeTable(const char *name, unsigned int *size);

#endif
