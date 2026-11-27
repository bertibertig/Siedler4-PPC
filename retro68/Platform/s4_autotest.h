#ifndef S4_AUTOTEST_H
#define S4_AUTOTEST_H

/* PPC-only scripted input for unattended tests on the real Mac and in
   emulators, taken over from JA2 PPC (ja2_autotest.c). There is no
   original counterpart. When options.cfg names a script (autotest=<file>),
   the shell runs it from its event pump: it pushes SDL input events,
   saves the game picture as BMP files and logs results to
   S4AUTOTEST.log beside the app (tools/machw.py autotest collects them).
   Without a script every entry point returns at once. */

#ifdef __cplusplus
extern "C" {
#endif

void S4AutotestInit(const char *script);
/* From the shell's event pump, before it takes the SDL events. */
void S4AutotestStep(void);
/* After every picture shown (counts frames, takes pending shots). */
void S4AutotestPresented(void);
/* The pending shot wants the mouse pointer in it ("shot <name> pointer"). */
int S4AutotestWantsPointer(void);
void S4AutotestShutdown(void);
int S4AutotestActive(void);
int S4AutotestShouldQuit(void);
/* Playtests (options.cfg record_input=1): the player's input to
   S4INPUT.txt as an autotest script; after S4AutotestInit, does nothing
   while a script plays. Positions in game picture coordinates. */
void S4RecordInit(void);
void S4RecordButton(int down, int x, int y, int right);
void S4RecordKey(int key);


#ifdef __cplusplus
}
#endif

#endif
