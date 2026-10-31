/* S4 PPC: SIZE resource of the application (memory partition, Apple
   Events: without isHighLevelEventAware AESend fails with -903). */
#include "Types.r"
#include "Processes.r"

resource 'SIZE' (-1) {
    reserved,
    acceptSuspendResumeEvents,
    reserved,
    canBackground,
    doesActivateOnFGSwitch,
    backgroundAndForeground,
    dontGetFrontClicks,
    ignoreChildDiedEvents,
    is32BitCompatible,
    isHighLevelEventAware,   /* Apple Events: SDL's handlers; ShellExecuteA sends 'odoc' */
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    /* preferred / minimum partition; Phase 2 measures the gfx cache */
    128 * 1024 * 1024,
    96 * 1024 * 1024
};
