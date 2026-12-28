#ifndef TACTICA_GRAPHICS_H
#define TACTICA_GRAPHICS_H

#include <stdint.h>

#define TAC_SCREEN_WIDTH 480
#define TAC_SCREEN_HEIGHT 272

typedef enum {
    TAC_TEX_RGBA8888 = 0,
    TAC_TEX_RGBA5551,
    TAC_TEX_RGBA4444,
    TAC_TEX_T4,
    TAC_TEX_T8
} tac_tex_format;

typedef enum {
    TAC_VRAM_NONE = 0,
    TAC_VRAM_PINNED,
    TAC_VRAM_SCENE
} tac_vram_pool;

typedef enum {
    TAC_ALPHA_NONE = 0,
    TAC_ALPHA_BINARY,
    TAC_ALPHA_FULL
} tac_alpha_mode;

typedef struct {
    tac_tex_format format;
    tac_vram_pool pool;
    tac_alpha_mode alpha;
    uint16_t width;
    uint16_t height;
    uint16_t storage_width;
    uint16_t storage_height;
} tac_texture_desc;

typedef uint16_t tac_texture;
#define TAC_TEXTURE_INVALID 0u
#define TAC_MAX_TEXTURES 32

typedef enum {
    TAC_TEXTURE_OK = 0,
    TAC_TEXTURE_ERR_FORMAT,
    TAC_TEXTURE_ERR_SIZE,
    TAC_TEXTURE_ERR_STORAGE,
    TAC_TEXTURE_ERR_DATA,
    TAC_TEXTURE_ERR_NO_HANDLE,
    TAC_TEXTURE_ERR_VRAM
} tac_texture_error;

typedef struct {
    int16_t src_x;
    int16_t src_y;
    int16_t w;
    int16_t h;
    int16_t dst_x;
    int16_t dst_y;
} tac_sprite;

typedef struct {
    tac_texture texture;
    uint8_t columns;
    uint8_t cell_width;
    uint8_t cell_height;
    uint8_t advance;
    uint8_t line_height;
    uint16_t first_codepoint;
    uint16_t glyph_count;
} tac_font;

typedef struct {
    uint32_t render_cpu_us;   /* begin frame through draw submission */
    uint32_t gpu_sync_us;     /* sceGuFinish + sceGuSync */
    uint32_t swap_wait_us;    /* swap buffers + vblank wait */
    uint32_t dropped_vblanks;
} tac_frame_timing;

typedef struct {
    uint32_t pinned_tex_used;
    uint32_t pinned_tex_budget;
    uint32_t scene_tex_used;
    uint32_t scene_tex_budget;
    uint32_t pinned_clut_used;
    uint32_t pinned_clut_budget;
    uint32_t scene_clut_used;
    uint32_t scene_clut_budget;
    uint32_t margin_bytes;
} tac_vram_stats;

/* Pack 8-bit channels into GU A4B4G4R4 vertex color. Alpha 255 is opaque. */
uint16_t tac_gfx_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a);

int tac_gfx_init(void);
void tac_gfx_shutdown(void);

tac_texture tac_gfx_create_texture(const tac_texture_desc *desc,
                                   const void *texels, const void *palette,
                                   tac_texture_error *error);
void tac_gfx_scene_reset(void);
const char *tac_gfx_texture_error_string(tac_texture_error error);
void tac_gfx_get_vram_stats(tac_vram_stats *stats);

void tac_gfx_begin_frame(void);
void tac_gfx_end_frame(tac_frame_timing *timing);
void tac_gfx_set_scissor(int x, int y, int w, int h);
void tac_gfx_reset_scissor(void);
void tac_gfx_draw_rect(int x, int y, int w, int h, uint16_t color);
void tac_gfx_draw_sprites(tac_texture texture, const tac_sprite *sprites,
                          int count, uint16_t tint);
void tac_gfx_draw_sprite(tac_texture texture, int src_x, int src_y, int w, int h,
                         int dst_x, int dst_y, uint16_t tint);

void tac_gfx_font_setup(tac_font *font, tac_texture texture, uint8_t columns,
                        uint8_t cell_width, uint8_t cell_height, uint8_t advance,
                        uint8_t line_height);
int tac_gfx_draw_text(const tac_font *font, int x, int y, const char *text,
                      uint16_t color);
int tac_gfx_text_width(const tac_font *font, const char *text);

#endif
