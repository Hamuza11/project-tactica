/*
 * Project Tactica PSP bootstrap (Milestone 1).
 *
 * This is the only game file with PSPSDK-dependent startup. Engine and demo
 * logic live behind tactica/ public headers and in demo_app.c.
 */
#include <pspkernel.h>
#include <stdio.h>

#include "demo_app.h"
#include "tactica/version.h"
#include "../../engine/src/platform/include/tactica/platform.h"

PSP_MODULE_INFO("ProjectTactica", 0, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-1);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

int main(int argc, char **argv)
{
    int result;

    (void)argc;
    (void)argv;

    printf("[boot] Project Tactica %s starting\n", tactica_version_string());
    fflush(stdout);

    if (tac_psp_setup_callbacks() < 0) {
        printf("[boot] ERROR: exit callback setup failed\n");
        fflush(stdout);
    }

    result = demo_app_run();
    if (result != 0) {
        printf("[boot] demo exited with error %d\n", result);
    } else {
        printf("[boot] clean exit\n");
    }
    fflush(stdout);

    sceKernelExitGame();
    return 0;
}
