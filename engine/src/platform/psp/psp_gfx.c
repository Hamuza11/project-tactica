#include <pspgu.h>
#include <pspdisplay.h>
#include <pspkernel.h>

#include <stddef.h>
#include <string.h>

#include "tactica/graphics.h"
#include "tactica/memory.h"
#include "../include/tactica/platform.h"

#define TAC_FB_WIDTH 512
#define TAC_DISPLAY_WIDTH 480
#define TAC_DISPLAY_HEIGHT 272
#define TAC_VRAM_PHYS_BASE 0x04000000u

/* VRAM layout: 2,048 KiB total, matching docs/02-psp-graphics-and-memory.md. */
#define TAC_FB0_OFFSET 0x00000000u
#define TAC_FB1_OFFSET 0x00044000u
#define TAC_PINNED_TEX_BASE 0x00088000u
#define TAC_PINNED_TEX_SIZE (128u * 1024u)
#define TAC_SCENE_TEX_BASE 0x000A8000u
#define TAC_SCENE_TEX_SIZE (1024u * 1024u)
#define TAC_CLUT_ARENA_BASE 0x001A8000u
#define TAC_PINNED_CLUT_SIZE (8u * 1024u)
#define TAC_SCENE_CLUT_BASE (TAC_CLUT_ARENA_BASE + TAC_PINNED_CLUT_SIZE)
#define TAC_SCENE_CLUT_SIZE (56u * 1024u)
#define TAC_VRAM_MARGIN (288u * 1024u)
#define TAC_VRAM_TOTAL (2048u * 1024u)

static uint32_t *g_display_list;
static int g_ready;
static uint32_t g_pinned_tex_used;
static uint32_t g_scene_tex_used;
static uint32_t g_pinned_clut_used;
static uint32_t g_scene_clut_used;
static int g_blend_state;
static int g_texture_enabled;
static const tac_backend_texture *g_bound_texture;
static uint64_t g_frame_begin_us;

static int bump_alloc(uint32_t base, uint32_t capacity, uint32_t *used,
                      uint32_t bytes, uint32_t align, uint32_t *out_offset)
{
    uint32_t offset;

    if (used == NULL || out_offset == NULL || bytes == 0u) {
        return -1;
    }
    if (align < 16u) {
        align = 16u;
    }
    offset = (*used + (align - 1u)) & ~(align - 1u);
    if (offset < *used || offset > capacity || bytes > capacity - offset) {
        return -1;
    }
    *used = offset + bytes;
    *out_offset = base + offset;
    return 0;
}

int tac_backend_vram_alloc(tac_vram_pool pool, uint32_t bytes, uint32_t align,
                           uint32_t *out_offset)
{
    if (pool == TAC_VRAM_PINNED) {
        return bump_alloc(TAC_PINNED_TEX_BASE, TAC_PINNED_TEX_SIZE,
                          &g_pinned_tex_used, bytes, align, out_offset);
    }
    if (pool == TAC_VRAM_SCENE) {
        return bump_alloc(TAC_SCENE_TEX_BASE, TAC_SCENE_TEX_SIZE,
                          &g_scene_tex_used, bytes, align, out_offset);
    }
    return -1;
}

int tac_backend_clut_alloc(tac_vram_pool pool, uint32_t bytes, uint32_t align,
                           uint32_t *out_offset)
{
    if (pool == TAC_VRAM_PINNED) {
        return bump_alloc(TAC_CLUT_ARENA_BASE, TAC_PINNED_CLUT_SIZE,
                          &g_pinned_clut_used, bytes, align, out_offset);
    }
    if (pool == TAC_VRAM_SCENE) {
        return bump_alloc(TAC_SCENE_CLUT_BASE, TAC_SCENE_CLUT_SIZE,
                          &g_scene_clut_used, bytes, align, out_offset);
    }
    return -1;
}

int tac_backend_vram_upload(uint32_t offset, const void *data, uint32_t bytes)
{
    if (data == NULL || bytes == 0u || offset > TAC_VRAM_TOTAL ||
        bytes > TAC_VRAM_TOTAL - offset) {
        return -1;
    }
    memcpy((void *)(uintptr_t)(TAC_VRAM_PHYS_BASE + offset), data, bytes);
    sceKernelDcacheWritebackAll();
    return 0;
}

void tac_backend_scene_reset(void)
{
    g_scene_tex_used = 0u;
    g_scene_clut_used = 0u;
    /* A new scene texture can reuse a slot address; force a fresh GU bind. */
    g_bound_texture = NULL;
}

void tac_backend_get_vram_stats(tac_vram_stats *stats)
{
    if (stats == NULL) {
        return;
    }
    stats->pinned_tex_used = g_pinned_tex_used;
    stats->pinned_tex_budget = TAC_PINNED_TEX_SIZE;
    stats->scene_tex_used = g_scene_tex_used;
    stats->scene_tex_budget = TAC_SCENE_TEX_SIZE;
    stats->pinned_clut_used = g_pinned_clut_used;
    stats->pinned_clut_budget = TAC_PINNED_CLUT_SIZE;
    stats->scene_clut_used = g_scene_clut_used;
    stats->scene_clut_budget = TAC_SCENE_CLUT_SIZE;
    stats->margin_bytes = TAC_VRAM_MARGIN;
}

static int psm_for_format(uint8_t format)
{
    switch ((tac_tex_format)format) {
    case TAC_TEX_RGBA8888:
        return GU_PSM_8888;
    case TAC_TEX_RGBA5551:
        return GU_PSM_5551;
    case TAC_TEX_RGBA4444:
        return GU_PSM_4444;
    case TAC_TEX_T4:
        return GU_PSM_T4;
    case TAC_TEX_T8:
        return GU_PSM_T8;
    default:
        return -1;
    }
}

int tac_backend_init(void)
{
    tac_arena *display_arena;

    if (g_ready) {
        return 0;
    }
    display_arena = tac_mem_arena(TAC_ARENA_DISPLAY);
    if (display_arena == NULL || display_arena->base == NULL ||
        display_arena->used < display_arena->capacity ||
        (((uintptr_t)display_arena->base) & 15u) != 0u) {
        return -1;
    }

    g_display_list = (uint32_t *)display_arena->base;
    g_pinned_tex_used = 0u;
    g_scene_tex_used = 0u;
    g_pinned_clut_used = 0u;
    g_scene_clut_used = 0u;
    g_blend_state = -1;
    g_texture_enabled = -1;
    g_bound_texture = NULL;

    sceGuInit();
    sceGuStart(GU_DIRECT, g_display_list);
    sceGuDrawBuffer(GU_PSM_5650, (void *)TAC_FB0_OFFSET, TAC_FB_WIDTH);
    sceGuDispBuffer(TAC_DISPLAY_WIDTH, TAC_DISPLAY_HEIGHT,
                    (void *)TAC_FB1_OFFSET, TAC_FB_WIDTH);
    sceGuOffset(2048 - (TAC_DISPLAY_WIDTH / 2), 2048 - (TAC_DISPLAY_HEIGHT / 2));
    sceGuViewport(2048, 2048, TAC_DISPLAY_WIDTH, TAC_DISPLAY_HEIGHT);
    sceGuScissor(0, 0, TAC_DISPLAY_WIDTH, TAC_DISPLAY_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_FOG);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuFrontFace(GU_CW);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuClearColor(0xFF181210u);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);

    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    g_ready = 1;
    return 0;
}

void tac_backend_shutdown(void)
{
    if (!g_ready) {
        return;
    }
    sceGuDisplay(GU_FALSE);
    sceGuTerm();
    g_display_list = NULL;
    g_bound_texture = NULL;
    g_ready = 0;
}

void tac_backend_begin_frame(uint32_t clear_abgr)
{
    if (!g_ready) {
        return;
    }
    g_frame_begin_us = tac_platform_now_us();
    g_blend_state = -1;
    g_texture_enabled = -1;
    g_bound_texture = NULL;

    sceGuStart(GU_DIRECT, g_display_list);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuScissor(0, 0, TAC_DISPLAY_WIDTH, TAC_DISPLAY_HEIGHT);
    sceGuDisable(GU_BLEND);
    g_blend_state = 0;
    sceGuEnable(GU_TEXTURE_2D);
    g_texture_enabled = 1;
    sceGuClearColor(clear_abgr);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

void tac_backend_end_frame(tac_frame_timing *timing)
{
    uint64_t draw_start;
    uint64_t sync_done;
    uint64_t vblank_done;
    uint32_t vcount_before;
    uint32_t vcount_after;

    if (timing != NULL) {
        memset(timing, 0, sizeof(*timing));
    }
    if (!g_ready) {
        return;
    }

    draw_start = tac_platform_now_us();
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    sync_done = tac_platform_now_us();

    sceGuSwapBuffers();
    vcount_before = tac_platform_vcount();
    sceDisplayWaitVblankStart();
    vcount_after = tac_platform_vcount();
    vblank_done = tac_platform_now_us();

    if (timing != NULL) {
        timing->render_cpu_us = (uint32_t)(draw_start - g_frame_begin_us);
        timing->gpu_sync_us = (uint32_t)(sync_done - draw_start);
        timing->swap_wait_us = (uint32_t)(vblank_done - sync_done);
        timing->dropped_vblanks =
            (vcount_after > vcount_before + 1u) ? (vcount_after - vcount_before - 1u) : 0u;
    }
}

void tac_backend_set_scissor(int x, int y, int w, int h)
{
    if (g_ready) {
        sceGuScissor(x, y, w, h);
    }
}

void tac_backend_set_blend(int enabled)
{
    if (!g_ready) {
        return;
    }
    enabled = enabled ? 1 : 0;
    if (g_blend_state == enabled) {
        return;
    }
    if (enabled) {
        sceGuEnable(GU_BLEND);
    } else {
        sceGuDisable(GU_BLEND);
    }
    g_blend_state = enabled;
}

void tac_backend_use_texture(int enabled)
{
    if (!g_ready) {
        return;
    }
    enabled = enabled ? 1 : 0;
    if (g_texture_enabled == enabled) {
        return;
    }
    if (enabled) {
        sceGuEnable(GU_TEXTURE_2D);
    } else {
        sceGuDisable(GU_TEXTURE_2D);
    }
    g_texture_enabled = enabled;
    g_bound_texture = NULL;
}

void tac_backend_bind_texture(const tac_backend_texture *texture)
{
    int psm;
    const void *texture_pointer;

    if (!g_ready || texture == NULL) {
        return;
    }
    tac_backend_use_texture(1);
    if (g_bound_texture == texture) {
        return;
    }
    psm = psm_for_format(texture->format);
    if (psm < 0) {
        return;
    }
    g_bound_texture = texture;

    texture_pointer =
        (const void *)(uintptr_t)(TAC_VRAM_PHYS_BASE + texture->data_offset);
    sceGuTexMode(psm, 0, 0, 0);
    sceGuTexImage(0, texture->storage_width, texture->storage_height,
                  texture->storage_width, texture_pointer);
    if (texture->indexed) {
        const void *palette_pointer =
            (const void *)(uintptr_t)(TAC_VRAM_PHYS_BASE + texture->palette_offset);
        unsigned int mask = (texture->palette_entries == 16u) ? 0x0Fu : 0xFFu;

        sceGuClutMode(GU_PSM_8888, 0, mask, 0);
        sceGuClutLoad((int)(texture->palette_entries / 8u), palette_pointer);
    }
}

void tac_backend_draw_sprites(const tac_vertex *vertices, int sprite_count)
{
    tac_vertex *out;
    int vertex_count;
    int bytes;

    if (!g_ready || vertices == NULL || sprite_count <= 0) {
        return;
    }
    vertex_count = sprite_count * 2;
    bytes = vertex_count * (int)sizeof(tac_vertex);
    out = (tac_vertex *)sceGuGetMemory(bytes);
    if (out == NULL) {
        return;
    }
    memcpy(out, vertices, (size_t)bytes);
    sceGuDrawArray(GU_SPRITES,
                   GU_TEXTURE_16BIT | GU_COLOR_4444 | GU_VERTEX_16BIT |
                       GU_TRANSFORM_2D,
                   vertex_count, NULL, out);
}
