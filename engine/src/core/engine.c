#include "tactica/core.h"

#include <stdio.h>
#include <string.h>

#include "tactica/graphics.h"
#include "../platform/include/tactica/platform.h"

#define TAC_PERF_WINDOW_FRAMES 300u /* 5 seconds at 60 Hz */

void tac_core_log_memory(void)
{
    tac_platform_log_memory();
}

int tac_engine_run(const tac_app *app, void *user)
{
    tac_input input;
    uint32_t frame_index;
    uint32_t last_tick_ms;
    uint32_t window_frames;
    uint64_t window_start_us;
    uint64_t sum_logic_us;
    uint64_t sum_render_us;
    uint64_t sum_gpu_us;
    uint64_t sum_swap_us;
    uint64_t sum_dropped;

    if (app == NULL || app->update == NULL || app->draw == NULL) {
        return -1;
    }

    tac_input_reset(&input);
    frame_index = 0u;
    last_tick_ms = 0u;
    window_frames = 0u;
    window_start_us = tac_platform_now_us();
    sum_logic_us = 0u;
    sum_render_us = 0u;
    sum_gpu_us = 0u;
    sum_swap_us = 0u;
    sum_dropped = 0u;

    while (tac_platform_running()) {
        uint32_t tick_ms = (uint32_t)(((uint64_t)frame_index * 1000u) / 60u);
        uint32_t dt_ms = tick_ms - last_tick_ms;
        uint64_t logic_start;
        uint64_t logic_end;
        tac_frame_timing timing;

        if (dt_ms == 0u) {
            dt_ms = 16u;
        }

        logic_start = tac_platform_now_us();
        tac_input_poll(&input, dt_ms);
        app->update(user, &input, tick_ms);
        logic_end = tac_platform_now_us();

        memset(&timing, 0, sizeof(timing));
        tac_gfx_begin_frame();
        app->draw(user);
        tac_gfx_end_frame(&timing);

        sum_logic_us += (uint32_t)(logic_end - logic_start);
        sum_render_us += timing.render_cpu_us;
        sum_gpu_us += timing.gpu_sync_us;
        sum_swap_us += timing.swap_wait_us;
        sum_dropped += timing.dropped_vblanks;
        window_frames++;
        frame_index++;
        last_tick_ms = tick_ms;

        if (window_frames >= TAC_PERF_WINDOW_FRAMES) {
            uint64_t now_us = tac_platform_now_us();
            uint64_t elapsed_us = now_us - window_start_us;
            uint32_t logic_avg = (uint32_t)(sum_logic_us / window_frames);
            uint32_t render_avg = (uint32_t)(sum_render_us / window_frames);
            uint32_t gpu_avg = (uint32_t)(sum_gpu_us / window_frames);
            uint32_t swap_avg = (uint32_t)(sum_swap_us / window_frames);
            uint32_t cpu_avg = logic_avg + render_avg + gpu_avg;
            uint32_t fps10;

            if (elapsed_us == 0u) {
                elapsed_us = 1u;
            }
            fps10 = (uint32_t)(((uint64_t)window_frames * 10u * 1000000u) /
                               elapsed_us);

            printf("[perf] frames=%u emu_fps=%u.%u logic_us=%u render_us=%u "
                   "gpu_us=%u swap_vblank_us=%u cpu_frame_us=%u "
                   "dropped_vblanks=%u window_us=%u\n",
                   (unsigned)window_frames, (unsigned)(fps10 / 10u),
                   (unsigned)(fps10 % 10u), (unsigned)logic_avg,
                   (unsigned)render_avg, (unsigned)gpu_avg, (unsigned)swap_avg,
                   (unsigned)cpu_avg, (unsigned)sum_dropped,
                   (unsigned)elapsed_us);
            fflush(stdout);

            window_frames = 0u;
            window_start_us = tac_platform_now_us();
            sum_logic_us = 0u;
            sum_render_us = 0u;
            sum_gpu_us = 0u;
            sum_swap_us = 0u;
            sum_dropped = 0u;
        }
    }

    printf("[core] exit after %u frames\n", (unsigned)frame_index);
    fflush(stdout);
    return 0;
}
