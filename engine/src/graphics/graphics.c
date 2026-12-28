#include "tactica/graphics.h"

#include <stddef.h>
#include <string.h>

#include "../platform/include/tactica/platform.h"

#define TAC_CLEAR_ABGR 0xFF181210u /* R=16, G=18, B=24 */
#define TAC_SPRITE_BATCH 64

typedef struct {
    int used;
    int transparent;
    tac_texture_desc desc;
    tac_backend_texture backend;
} texture_slot;

static texture_slot g_textures[TAC_MAX_TEXTURES + 1];
static int g_gfx_ready;

static int is_power_of_two(uint32_t value)
{
    return value != 0u && (value & (value - 1u)) == 0u;
}

static int valid_storage_size(uint32_t value)
{
    return value >= 16u && value <= 512u && is_power_of_two(value);
}

static int format_is_indexed(tac_tex_format format)
{
    return format == TAC_TEX_T4 || format == TAC_TEX_T8;
}

static int palette_entries_for(tac_tex_format format)
{
    if (format == TAC_TEX_T4) {
        return 16;
    }
    if (format == TAC_TEX_T8) {
        return 256;
    }
    return 0;
}

static int row_bytes_for(tac_tex_format format, uint32_t storage_width,
                         uint32_t *row_bytes)
{
    switch (format) {
    case TAC_TEX_RGBA8888:
        *row_bytes = storage_width * 4u;
        return 0;
    case TAC_TEX_RGBA5551:
    case TAC_TEX_RGBA4444:
        *row_bytes = storage_width * 2u;
        return 0;
    case TAC_TEX_T8:
        *row_bytes = storage_width;
        return 0;
    case TAC_TEX_T4:
        if (storage_width < 32u) {
            return -1;
        }
        *row_bytes = storage_width / 2u;
        return 0;
    default:
        return -1;
    }
}

static texture_slot *slot_for(tac_texture texture)
{
    if (texture == TAC_TEXTURE_INVALID || texture > TAC_MAX_TEXTURES) {
        return NULL;
    }
    if (!g_textures[texture].used) {
        return NULL;
    }
    return &g_textures[texture];
}

uint16_t tac_gfx_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    uint32_t r4 = ((uint32_t)r * 15u + 127u) / 255u;
    uint32_t g4 = ((uint32_t)g * 15u + 127u) / 255u;
    uint32_t b4 = ((uint32_t)b * 15u + 127u) / 255u;
    uint32_t a4 = ((uint32_t)a * 15u + 127u) / 255u;

    return (uint16_t)((a4 << 12) | (b4 << 8) | (g4 << 4) | r4);
}

int tac_gfx_init(void)
{
    memset(g_textures, 0, sizeof(g_textures));
    g_gfx_ready = 0;
    if (tac_backend_init() != 0) {
        return -1;
    }
    g_gfx_ready = 1;
    return 0;
}

void tac_gfx_shutdown(void)
{
    if (g_gfx_ready) {
        tac_backend_shutdown();
    }
    memset(g_textures, 0, sizeof(g_textures));
    g_gfx_ready = 0;
}

tac_texture tac_gfx_create_texture(const tac_texture_desc *desc,
                                   const void *texels, const void *palette,
                                   tac_texture_error *error)
{
    tac_texture_error result;
    texture_slot *slot;
    tac_texture handle;
    int indexed;
    int entries;
    int row_bytes_int;
    uint32_t row_bytes;
    uint32_t data_bytes;
    uint32_t palette_bytes;
    uint32_t data_offset;
    uint32_t palette_offset;

    result = TAC_TEXTURE_OK;
    row_bytes = 0u;
    palette_bytes = 0u;
    entries = 0;
    indexed = 0;

    if (!g_gfx_ready) {
        result = TAC_TEXTURE_ERR_VRAM;
        goto fail_no_handle;
    }
    if (desc == NULL || texels == NULL) {
        result = TAC_TEXTURE_ERR_DATA;
        goto fail_no_handle;
    }
    if ((int)desc->format < 0 || desc->format > TAC_TEX_T8) {
        result = TAC_TEXTURE_ERR_FORMAT;
        goto fail_no_handle;
    }
    if ((int)desc->pool < TAC_VRAM_PINNED || desc->pool > TAC_VRAM_SCENE) {
        result = TAC_TEXTURE_ERR_FORMAT;
        goto fail_no_handle;
    }
    if ((int)desc->alpha < TAC_ALPHA_NONE || desc->alpha > TAC_ALPHA_FULL) {
        result = TAC_TEXTURE_ERR_FORMAT;
        goto fail_no_handle;
    }
    if (desc->width == 0u || desc->height == 0u || desc->width > 512u ||
        desc->height > 512u) {
        result = TAC_TEXTURE_ERR_SIZE;
        goto fail_no_handle;
    }
    if (!valid_storage_size(desc->storage_width) ||
        !valid_storage_size(desc->storage_height) ||
        desc->storage_width < desc->width ||
        desc->storage_height < desc->height ||
        (desc->format == TAC_TEX_T4 && desc->storage_width < 32u)) {
        result = TAC_TEXTURE_ERR_STORAGE;
        goto fail_no_handle;
    }

    row_bytes_int = row_bytes_for(desc->format, desc->storage_width, &row_bytes);
    if (row_bytes_int != 0 || row_bytes == 0u || (row_bytes % 16u) != 0u) {
        result = TAC_TEXTURE_ERR_STORAGE;
        goto fail_no_handle;
    }
    data_bytes = row_bytes * (uint32_t)desc->storage_height;

    indexed = format_is_indexed(desc->format);
    entries = palette_entries_for(desc->format);
    if (indexed) {
        if (palette == NULL) {
            result = TAC_TEXTURE_ERR_DATA;
            goto fail_no_handle;
        }
        palette_bytes = (uint32_t)entries * 4u;
    } else if (palette != NULL) {
        result = TAC_TEXTURE_ERR_DATA;
        goto fail_no_handle;
    }

    handle = TAC_TEXTURE_INVALID;
    for (int i = 1; i <= TAC_MAX_TEXTURES; i++) {
        if (!g_textures[i].used) {
            handle = (tac_texture)i;
            break;
        }
    }
    if (handle == TAC_TEXTURE_INVALID) {
        result = TAC_TEXTURE_ERR_NO_HANDLE;
        goto fail_no_handle;
    }

    data_offset = 0u;
    palette_offset = 0u;
    if (tac_backend_vram_alloc(desc->pool, data_bytes, 16u, &data_offset) != 0) {
        result = TAC_TEXTURE_ERR_VRAM;
        goto fail_no_handle;
    }
    if (indexed &&
        tac_backend_clut_alloc(desc->pool, palette_bytes, 16u, &palette_offset) != 0) {
        result = TAC_TEXTURE_ERR_VRAM;
        goto fail_no_handle;
    }
    if (tac_backend_vram_upload(data_offset, texels, data_bytes) != 0) {
        result = TAC_TEXTURE_ERR_VRAM;
        goto fail_no_handle;
    }
    if (indexed &&
        tac_backend_vram_upload(palette_offset, palette, palette_bytes) != 0) {
        result = TAC_TEXTURE_ERR_VRAM;
        goto fail_no_handle;
    }

    slot = &g_textures[handle];
    memset(slot, 0, sizeof(*slot));
    slot->used = 1;
    slot->transparent = desc->alpha != TAC_ALPHA_NONE;
    slot->desc = *desc;
    slot->backend.data_offset = data_offset;
    slot->backend.palette_offset = palette_offset;
    slot->backend.storage_width = desc->storage_width;
    slot->backend.storage_height = desc->storage_height;
    slot->backend.palette_entries = (uint16_t)entries;
    slot->backend.format = (uint8_t)desc->format;
    slot->backend.indexed = (uint8_t)(indexed ? 1 : 0);

    if (error != NULL) {
        *error = TAC_TEXTURE_OK;
    }
    return handle;

fail_no_handle:
    if (error != NULL) {
        *error = result;
    }
    return TAC_TEXTURE_INVALID;
}

void tac_gfx_scene_reset(void)
{
    int i;

    for (i = 1; i <= TAC_MAX_TEXTURES; i++) {
        if (g_textures[i].used && g_textures[i].desc.pool == TAC_VRAM_SCENE) {
            g_textures[i].used = 0;
        }
    }
    if (g_gfx_ready) {
        tac_backend_scene_reset();
    }
}

const char *tac_gfx_texture_error_string(tac_texture_error error)
{
    switch (error) {
    case TAC_TEXTURE_OK:
        return "ok";
    case TAC_TEXTURE_ERR_FORMAT:
        return "unsupported format, pool or alpha mode";
    case TAC_TEXTURE_ERR_SIZE:
        return "content size out of range";
    case TAC_TEXTURE_ERR_STORAGE:
        return "bad storage size or row stride";
    case TAC_TEXTURE_ERR_DATA:
        return "missing or unexpected texture or palette data";
    case TAC_TEXTURE_ERR_NO_HANDLE:
        return "texture handle table full";
    case TAC_TEXTURE_ERR_VRAM:
        return "VRAM allocation or upload failed";
    default:
        return "unknown texture error";
    }
}

void tac_gfx_get_vram_stats(tac_vram_stats *stats)
{
    if (stats == NULL) {
        return;
    }
    memset(stats, 0, sizeof(*stats));
    if (g_gfx_ready) {
        tac_backend_get_vram_stats(stats);
    }
}

void tac_gfx_begin_frame(void)
{
    if (g_gfx_ready) {
        tac_backend_begin_frame(TAC_CLEAR_ABGR);
    }
}

void tac_gfx_end_frame(tac_frame_timing *timing)
{
    tac_frame_timing local;

    if (timing == NULL) {
        timing = &local;
    }
    memset(timing, 0, sizeof(*timing));
    if (g_gfx_ready) {
        tac_backend_end_frame(timing);
    }
}

void tac_gfx_set_scissor(int x, int y, int w, int h)
{
    if (g_gfx_ready) {
        tac_backend_set_scissor(x, y, w, h);
    }
}

void tac_gfx_reset_scissor(void)
{
    tac_gfx_set_scissor(0, 0, TAC_SCREEN_WIDTH, TAC_SCREEN_HEIGHT);
}

void tac_gfx_draw_rect(int x, int y, int w, int h, uint16_t color)
{
    tac_vertex vertices[2];
    int blend;

    if (!g_gfx_ready || w <= 0 || h <= 0) {
        return;
    }
    blend = ((color & 0xF000u) != 0xF000u);
    vertices[0].u = 0u;
    vertices[0].v = 0u;
    vertices[0].color = color;
    vertices[0].x = (int16_t)x;
    vertices[0].y = (int16_t)y;
    vertices[0].z = 0;
    vertices[1].u = 0u;
    vertices[1].v = 0u;
    vertices[1].color = color;
    vertices[1].x = (int16_t)(x + w);
    vertices[1].y = (int16_t)(y + h);
    vertices[1].z = 0;

    tac_backend_set_blend(blend);
    tac_backend_use_texture(0);
    tac_backend_draw_sprites(vertices, 1);
}

void tac_gfx_draw_sprites(tac_texture texture, const tac_sprite *sprites,
                          int count, uint16_t tint)
{
    texture_slot *slot;
    tac_vertex vertices[TAC_SPRITE_BATCH * 2];
    int base;
    int chunk;
    int i;
    int blend;

    if (!g_gfx_ready || sprites == NULL || count <= 0) {
        return;
    }
    slot = slot_for(texture);
    if (slot == NULL) {
        return;
    }
    blend = slot->transparent || ((tint & 0xF000u) != 0xF000u);
    tac_backend_set_blend(blend);
    tac_backend_bind_texture(&slot->backend);

    base = 0;
    while (base < count) {
        chunk = count - base;
        if (chunk > TAC_SPRITE_BATCH) {
            chunk = TAC_SPRITE_BATCH;
        }
        for (i = 0; i < chunk; i++) {
            const tac_sprite *sprite = &sprites[base + i];
            tac_vertex *v = &vertices[i * 2];

            v[0].u = (uint16_t)sprite->src_x;
            v[0].v = (uint16_t)sprite->src_y;
            v[0].color = tint;
            v[0].x = sprite->dst_x;
            v[0].y = sprite->dst_y;
            v[0].z = 0;

            v[1].u = (uint16_t)(sprite->src_x + sprite->w);
            v[1].v = (uint16_t)(sprite->src_y + sprite->h);
            v[1].color = tint;
            v[1].x = (int16_t)(sprite->dst_x + sprite->w);
            v[1].y = (int16_t)(sprite->dst_y + sprite->h);
            v[1].z = 0;
        }
        tac_backend_draw_sprites(vertices, chunk);
        base += chunk;
    }
}

void tac_gfx_draw_sprite(tac_texture texture, int src_x, int src_y, int w, int h,
                         int dst_x, int dst_y, uint16_t tint)
{
    tac_sprite sprite;

    sprite.src_x = (int16_t)src_x;
    sprite.src_y = (int16_t)src_y;
    sprite.w = (int16_t)w;
    sprite.h = (int16_t)h;
    sprite.dst_x = (int16_t)dst_x;
    sprite.dst_y = (int16_t)dst_y;
    tac_gfx_draw_sprites(texture, &sprite, 1, tint);
}

void tac_gfx_font_setup(tac_font *font, tac_texture texture, uint8_t columns,
                        uint8_t cell_width, uint8_t cell_height, uint8_t advance,
                        uint8_t line_height)
{
    if (font == NULL) {
        return;
    }
    memset(font, 0, sizeof(*font));
    font->texture = texture;
    font->columns = columns;
    font->cell_width = cell_width;
    font->cell_height = cell_height;
    font->advance = advance;
    font->line_height = line_height;
    font->first_codepoint = 32u;
    font->glyph_count = 95u;
}

int tac_gfx_draw_text(const tac_font *font, int x, int y, const char *text,
                      uint16_t color)
{
    texture_slot *slot;
    tac_vertex vertices[TAC_SPRITE_BATCH * 2];
    int glyphs;
    int pen_x;
    int blend;
    const unsigned char *cursor;

    if (font == NULL || text == NULL) {
        return 0;
    }
    slot = slot_for(font->texture);
    if (slot == NULL || font->columns == 0u) {
        return 0;
    }

    blend = slot->transparent || ((color & 0xF000u) != 0xF000u);
    tac_backend_set_blend(blend);
    tac_backend_bind_texture(&slot->backend);

    glyphs = 0;
    pen_x = x;
    cursor = (const unsigned char *)text;
    while (*cursor != '\0') {
        int index = (int)*cursor - (int)font->first_codepoint;
        if (*cursor != ' ' && index >= 0 && index < (int)font->glyph_count) {
            int gx = (index % (int)font->columns) * (int)font->cell_width;
            int gy = (index / (int)font->columns) * (int)font->cell_height;
            tac_vertex *v = &vertices[glyphs * 2];

            v[0].u = (uint16_t)gx;
            v[0].v = (uint16_t)gy;
            v[0].color = color;
            v[0].x = (int16_t)pen_x;
            v[0].y = (int16_t)y;
            v[0].z = 0;
            v[1].u = (uint16_t)(gx + font->cell_width);
            v[1].v = (uint16_t)(gy + font->cell_height);
            v[1].color = color;
            v[1].x = (int16_t)(pen_x + font->cell_width);
            v[1].y = (int16_t)(y + font->cell_height);
            v[1].z = 0;
            glyphs++;
            if (glyphs == TAC_SPRITE_BATCH) {
                tac_backend_draw_sprites(vertices, glyphs);
                glyphs = 0;
            }
        }
        pen_x += font->advance;
        cursor++;
    }
    if (glyphs > 0) {
        tac_backend_draw_sprites(vertices, glyphs);
    }
    return pen_x - x;
}

int tac_gfx_text_width(const tac_font *font, const char *text)
{
    if (font == NULL || text == NULL) {
        return 0;
    }
    return (int)strlen(text) * (int)font->advance;
}
