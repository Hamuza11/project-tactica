/*
 * Milestone 0 build smoke.
 *
 * This is not the game. It proves that the PSP build path produces a native
 * EBOOT that links the shared engine core. Milestone 1 replaces this file
 * with the real game loop.
 */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspthreadman.h>

#include "tactica/version.h"

PSP_MODULE_INFO("ProjectTactica", 0, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(-1);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    pspDebugScreenInit();
    pspDebugScreenPrintf("Project Tactica\n");
    pspDebugScreenPrintf("Milestone 0 build smoke\n");
    pspDebugScreenPrintf("Engine %s\n", tactica_version_string());
    pspDebugScreenPrintf("Display 480x272, PSP-1000 baseline\n");
    pspDebugScreenPrintf("This EBOOT has no gameplay.\n");

    sceDisplayWaitVblankStart();
    sceKernelSleepThread();

    return 0;
}
