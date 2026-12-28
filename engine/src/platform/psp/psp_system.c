#include <pspkernel.h>
#include <pspthreadman.h>
#include <pspsysmem.h>
#include <psprtc.h>
#include <pspdisplay.h>

#include <malloc.h>
#include <stdio.h>

#include "tactica/memory.h"
#include "tactica/version.h"
#include "../include/tactica/platform.h"

static volatile int g_running = 1;

static int exit_callback(int arg1, int arg2, void *common)
{
    (void)arg1;
    (void)arg2;
    (void)common;
    g_running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    int callback_id;

    (void)args;
    (void)argp;
    callback_id = sceKernelCreateCallback("TacticaExitCallback", exit_callback, NULL);
    if (callback_id >= 0) {
        sceKernelRegisterExitCallback(callback_id);
    }
    sceKernelSleepThreadCB();
    return 0;
}

int tac_psp_setup_callbacks(void)
{
    int thread_id = sceKernelCreateThread("TacticaExitThread", callback_thread,
                                          0x11, 0xFA0, 0, NULL);

    if (thread_id < 0) {
        return thread_id;
    }
    return sceKernelStartThread(thread_id, 0, NULL);
}

int tac_platform_running(void)
{
    return g_running != 0;
}

void tac_platform_request_exit(void)
{
    g_running = 0;
}

uint64_t tac_platform_now_us(void)
{
    u64 tick = 0;
    uint64_t resolution;

    if (sceRtcGetCurrentTick(&tick) < 0) {
        return 0u;
    }
    resolution = (uint64_t)sceRtcGetTickResolution();
    if (resolution == 0u) {
        return 0u;
    }
    /* Split seconds and sub-second ticks so the multiply cannot overflow. */
    return ((uint64_t)tick / resolution) * 1000000ull +
           (((uint64_t)tick % resolution) * 1000000ull) / resolution;
}

uint32_t tac_platform_vcount(void)
{
    return (uint32_t)sceDisplayGetVcount();
}

void tac_platform_log_memory(void)
{
    struct mallinfo info = mallinfo();
    uint32_t capacity = tac_mem_total_capacity();
    uint32_t heap_free = (uint32_t)info.fordblks;
    int id;

    printf("[boot] Project Tactica %s (PSP-1000 baseline, 480x272, 5650 double buffer)\n",
           tactica_version_string());
    printf("[mem] kernel free outside newlib heap: total_free=%u max_free=%u (4096 KiB threshold reserve)\n",
           (unsigned)sceKernelTotalFreeMemSize(),
           (unsigned)sceKernelMaxFreeMemSize());
    printf("[mem] newlib sbrk region: size=%u free=%u\n",
           (unsigned)info.arena, (unsigned)heap_free);
    printf("[mem] fixed arenas reserved=%u bytes (%u KiB); 4096 KiB safety reserve is not allocated\n",
           (unsigned)capacity, (unsigned)(capacity / 1024u));
    for (id = 0; id < TAC_ARENA_COUNT; id++) {
        tac_arena *arena = tac_mem_arena((tac_arena_id)id);
        if (arena != NULL) {
            printf("[mem] arena %-12s capacity=%u used=%u\n",
                   arena->name != NULL ? arena->name : "?",
                   (unsigned)arena->capacity, (unsigned)arena->used);
        }
    }
}
