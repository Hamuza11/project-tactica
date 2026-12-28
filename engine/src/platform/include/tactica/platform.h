#ifndef TACTICA_PLATFORM_H
#define TACTICA_PLATFORM_H

#include <stdint.h>

#include "tactica/graphics.h"
#include "tactica/memory.h"

/*
 * Internal platform boundary. Only engine graphics/core and platform/psp/
 * include this header. No PSPSDK type appears here.
 */

typedef struct {
    uint32_t data_offset;       /* VRAM offset from 0x04000000 */
    uint32_t palette_offset;    /* VRAM offset, valid when indexed */
    uint16_t storage_width;
    uint16_t storage_height;
    uint16_t palette_entries;   /* 0, 16 or 256 */
    uint8_t format;             /* tac_tex_format value */
    uint8_t indexed;
} tac_backend_texture;

typedef struct {
    uint16_t u;
    uint16_t v;
    uint16_t color;             /* GU A4B4G4R4 */
    int16_t x;
    int16_t y;
    int16_t z;
} tac_vertex;

/* GU backend */
int tac_backend_init(void);
void tac_backend_shutdown(void);
void tac_backend_begin_frame(uint32_t clear_abgr);
void tac_backend_end_frame(tac_frame_timing *timing);
void tac_backend_set_scissor(int x, int y, int w, int h);
void tac_backend_set_blend(int enabled);
void tac_backend_use_texture(int enabled);
void tac_backend_bind_texture(const tac_backend_texture *texture);
void tac_backend_draw_sprites(const tac_vertex *vertices, int sprite_count);

int tac_backend_vram_alloc(tac_vram_pool pool, uint32_t bytes, uint32_t align,
                           uint32_t *out_offset);
int tac_backend_clut_alloc(tac_vram_pool pool, uint32_t bytes, uint32_t align,
                           uint32_t *out_offset);
int tac_backend_vram_upload(uint32_t offset, const void *data, uint32_t bytes);
void tac_backend_scene_reset(void);
void tac_backend_get_vram_stats(tac_vram_stats *stats);

/* System services */
int tac_psp_setup_callbacks(void);
int tac_platform_running(void);
void tac_platform_request_exit(void);
uint64_t tac_platform_now_us(void);
uint32_t tac_platform_vcount(void);
void tac_platform_log_memory(void);

#endif
