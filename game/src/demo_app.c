#include "demo_app.h"

#include <stdio.h>
#include <string.h>

#include "demo_assets.h"
#include "tactica/battlefield.h"
#include "tactica/core.h"
#include "tactica/graphics.h"
#include "tactica/layout.h"
#include "tactica/memory.h"
#include "tactica/version.h"

#define DEMO_MAP_W 24
#define DEMO_MAP_H 16
#define DEMO_TILE 16
#define DEMO_UNIT_COUNT 5
#define DEMO_TILESET_COLUMNS 4
#define DEMO_UNIT_FRAME 32
#define DEMO_UNIT_ORIGIN_X 16
#define DEMO_UNIT_ORIGIN_Y 30
#define DEMO_START_X 4
#define DEMO_START_Y 12

enum {
    DEMO_UNIT_RIN = 0,
    DEMO_UNIT_TOMA,
    DEMO_UNIT_RAIDER,
    DEMO_UNIT_ARCHER,
    DEMO_UNIT_KIND_COUNT
};

typedef struct {
    const char *name;
    const char *class_name;
    tac_team team;
    uint8_t level;
    uint8_t x;
    uint8_t y;
    uint8_t hp;
    uint8_t max_hp;
    uint8_t strength;
    uint8_t defense;
    uint8_t speed;
    uint8_t movement;
    uint8_t sprite_id;
} demo_unit_def;

typedef struct {
    uint16_t panel_bg;
    uint16_t panel_top;
    uint16_t panel_bottom;
    uint16_t strip_bg;
    uint16_t border;
    uint16_t gold;
    uint16_t gold_bright;
    uint16_t teal;
    uint16_t text;
    uint16_t muted;
    uint16_t player;
    uint16_t enemy;
    uint16_t hp_green;
    uint16_t hp_bg;
    uint16_t warning;
    uint16_t white;
} demo_colors;

typedef struct {
    tac_field_layout layout;
    tac_texture tileset;
    tac_texture cursor;
    tac_texture font_tex;
    tac_texture unit_tex[DEMO_UNIT_KIND_COUNT];
    tac_font font;
    uint8_t cells[DEMO_MAP_W * DEMO_MAP_H];
    uint8_t tiles[DEMO_MAP_W * DEMO_MAP_H];
    tac_map_desc map;
    tac_bf_unit units[DEMO_UNIT_COUNT];
    tac_battlefield field;
    demo_colors colors;
    uint32_t time_ms;
} demo_state;

static const char *const DEMO_MAP_ROWS[DEMO_MAP_H] = {
    "########################",
    "#....ff....hh....ff....#",
    "#...ff.....pp.....hh...#",
    "#....p.....pp......p...#",
    "#....p.....pp...p..p...#",
    "#..ffp.....pp....p..p..#",
    "#..f.p.....pp....p.....#",
    "#....p....~~~~..pp.....#",
    "#....p...~~~~~~.pp...p.#",
    "#....p....~~~~..pp.....#",
    "#..hhp..........pp.....#",
    "#....p..........pp.....#",
    "#....p..........pp...ff#",
    "#....p..........pp..ff.#",
    "#....p..........pp.....#",
    "########################"
};

static const tac_terrain_info DEMO_TERRAINS[] = {
    { "Plain", "Open ground.", 0u, 0u, 1u },
    { "Forest", "Dense trees.", 1u, 1u, 2u },
    { "Hill", "High ground.", 2u, 2u, 2u },
    { "Water", "Too deep on foot.", 3u, 0u, 0u },
    { "Ruin Wall", "Blocks movement.", 4u, 0u, 0u }
};

static const demo_unit_def DEMO_UNITS[DEMO_UNIT_COUNT] = {
    { "Rin", "Wayfinder", TAC_TEAM_PLAYER, 1u, 4u, 12u, 20u, 20u, 6u, 4u, 7u, 5u, DEMO_UNIT_RIN },
    { "Toma", "Warden", TAC_TEAM_PLAYER, 1u, 3u, 13u, 25u, 25u, 8u, 7u, 4u, 4u, DEMO_UNIT_TOMA },
    { "Hollow Raider", "Raider", TAC_TEAM_ENEMY, 1u, 13u, 4u, 17u, 17u, 6u, 3u, 5u, 5u, DEMO_UNIT_RAIDER },
    { "Hollow Raider", "Raider", TAC_TEAM_ENEMY, 1u, 17u, 5u, 17u, 17u, 6u, 3u, 5u, 5u, DEMO_UNIT_RAIDER },
    { "Tower Archer", "Archer", TAC_TEAM_ENEMY, 1u, 21u, 8u, 16u, 16u, 5u, 3u, 7u, 4u, DEMO_UNIT_ARCHER }
};

static const tac_texture_desc DESC_TILESET = {
    TAC_TEX_T8, TAC_VRAM_SCENE, TAC_ALPHA_NONE, 64u, 32u, 64u, 32u
};
static const tac_texture_desc DESC_FONT = {
    TAC_TEX_T4, TAC_VRAM_PINNED, TAC_ALPHA_BINARY, 128u, 48u, 128u, 64u
};
static const tac_texture_desc DESC_CURSOR = {
    TAC_TEX_T4, TAC_VRAM_PINNED, TAC_ALPHA_BINARY, 32u, 16u, 32u, 16u
};
static const tac_texture_desc DESC_UNIT = {
    TAC_TEX_RGBA5551, TAC_VRAM_SCENE, TAC_ALPHA_BINARY, 64u, 32u, 64u, 32u
};

static void demo_init_colors(demo_colors *c)
{
    c->panel_bg = tac_gfx_color(22, 28, 42, 255);
    c->panel_top = tac_gfx_color(29, 37, 56, 255);
    c->panel_bottom = tac_gfx_color(15, 20, 31, 255);
    c->strip_bg = tac_gfx_color(18, 23, 35, 255);
    c->border = tac_gfx_color(84, 96, 124, 255);
    c->gold = tac_gfx_color(214, 174, 88, 255);
    c->gold_bright = tac_gfx_color(255, 211, 107, 255);
    c->teal = tac_gfx_color(120, 214, 194, 255);
    c->text = tac_gfx_color(238, 232, 214, 255);
    c->muted = tac_gfx_color(148, 166, 190, 255);
    c->player = tac_gfx_color(126, 184, 255, 255);
    c->enemy = tac_gfx_color(255, 130, 120, 255);
    c->hp_green = tac_gfx_color(118, 204, 130, 255);
    c->hp_bg = tac_gfx_color(48, 60, 78, 255);
    c->warning = tac_gfx_color(255, 170, 96, 255);
    c->white = 0xFFFFu;
}

static tac_texture create_named_texture(const tac_texture_desc *desc,
                                        const demo_blob *blob, const char *name)
{
    tac_texture_error error = TAC_TEXTURE_OK;
    tac_texture texture;

    texture = tac_gfx_create_texture(desc, blob->texels, blob->palette, &error);
    if (texture == TAC_TEXTURE_INVALID) {
        printf("[assets] ERROR loading %s: %s\n", name,
               tac_gfx_texture_error_string(error));
        fflush(stdout);
    }
    return texture;
}

static int demo_load_assets(demo_state *state)
{
    state->font_tex = create_named_texture(&DESC_FONT, &demo_blob_font, "font_main");
    state->cursor = create_named_texture(&DESC_CURSOR, &demo_blob_cursor, "cursor");
    state->tileset = create_named_texture(&DESC_TILESET, &demo_blob_tileset, "demo_ruins");
    state->unit_tex[DEMO_UNIT_RIN] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_rin, "demo_hero_rin");
    state->unit_tex[DEMO_UNIT_TOMA] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_toma, "demo_hero_toma");
    state->unit_tex[DEMO_UNIT_RAIDER] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_raider, "demo_raider");
    state->unit_tex[DEMO_UNIT_ARCHER] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_archer, "tower_archer");

    if (state->font_tex == TAC_TEXTURE_INVALID ||
        state->cursor == TAC_TEXTURE_INVALID ||
        state->tileset == TAC_TEXTURE_INVALID) {
        return -1;
    }
    for (int i = 0; i < DEMO_UNIT_KIND_COUNT; i++) {
        if (state->unit_tex[i] == TAC_TEXTURE_INVALID) {
            return -1;
        }
    }

    tac_gfx_font_setup(&state->font, state->font_tex, 16u, 8u, 8u, 6u, 10u);
    printf("[assets] loaded 7 placeholder textures (M1 embedded path; converter replaces these in M3)\n");
    fflush(stdout);
    return 0;
}

static void demo_log_vram(void)
{
    tac_vram_stats stats;
    uint32_t framebuffers = 544u * 1024u;
    uint32_t used;

    tac_gfx_get_vram_stats(&stats);
    used = framebuffers + stats.pinned_tex_used + stats.scene_tex_used +
           stats.pinned_clut_used + stats.scene_clut_used;

    printf("[vram] framebuffers=%u B (2x 5650, stride 512, 480x272, no depth buffer)\n",
           (unsigned)framebuffers);
    printf("[vram] pinned_tex=%u/%u B pinned_clut=%u/%u B scene_tex=%u/%u B scene_clut=%u/%u B\n",
           (unsigned)stats.pinned_tex_used, (unsigned)stats.pinned_tex_budget,
           (unsigned)stats.pinned_clut_used, (unsigned)stats.pinned_clut_budget,
           (unsigned)stats.scene_tex_used, (unsigned)stats.scene_tex_budget,
           (unsigned)stats.scene_clut_used, (unsigned)stats.scene_clut_budget);
    printf("[vram] used=%u KiB of 2048 KiB (%u KiB margin reserved)\n",
           (unsigned)(used / 1024u), (unsigned)(stats.margin_bytes / 1024u));
    fflush(stdout);
}

static int valid_unit_index(int index)
{
    return index >= 0 && index < DEMO_UNIT_COUNT;
}

static int legend_lookup(char symbol, uint8_t *terrain, uint8_t *tile)
{
    switch (symbol) {
    case '.':
        *terrain = 0u;
        *tile = 0u;
        return 0;
    case 'p':
        *terrain = 0u;
        *tile = 5u;
        return 0;
    case 'f':
        *terrain = 1u;
        *tile = 1u;
        return 0;
    case 'h':
        *terrain = 2u;
        *tile = 2u;
        return 0;
    case '~':
        *terrain = 3u;
        *tile = 3u;
        return 0;
    case '#':
        *terrain = 4u;
        *tile = 4u;
        return 0;
    default:
        return -1;
    }
}

static int demo_build_map(demo_state *state)
{
    int x;
    int y;

    for (y = 0; y < DEMO_MAP_H; y++) {
        const char *row = DEMO_MAP_ROWS[y];
        if ((int)strlen(row) != DEMO_MAP_W) {
            printf("[demo] ERROR: map row %d has %u columns, expected %d\n",
                   y, (unsigned)strlen(row), DEMO_MAP_W);
            fflush(stdout);
            return -1;
        }
        for (x = 0; x < DEMO_MAP_W; x++) {
            uint8_t terrain = 0u;
            uint8_t tile = 0u;
            if (legend_lookup(row[x], &terrain, &tile) != 0) {
                printf("[demo] ERROR: unknown map symbol '%c' at %d,%d\n", row[x], x, y);
                fflush(stdout);
                return -1;
            }
            state->cells[y * DEMO_MAP_W + x] = terrain;
            state->tiles[y * DEMO_MAP_W + x] = tile;
        }
    }

    state->map.width = DEMO_MAP_W;
    state->map.height = DEMO_MAP_H;
    state->map.tile_size = DEMO_TILE;
    state->map.viewport_w = (uint16_t)state->layout.map.w;
    state->map.viewport_h = (uint16_t)state->layout.map.h;
    state->map.cells = state->cells;
    state->map.tiles = state->tiles;
    state->map.terrains = DEMO_TERRAINS;
    state->map.terrain_count = (uint8_t)(sizeof(DEMO_TERRAINS) / sizeof(DEMO_TERRAINS[0]));
    return 0;
}

static void demo_build_units(demo_state *state)
{
    int i;

    for (i = 0; i < DEMO_UNIT_COUNT; i++) {
        tac_bf_unit *unit = &state->units[i];
        const demo_unit_def *def = &DEMO_UNITS[i];
        unit->name = def->name;
        unit->class_name = def->class_name;
        unit->team = def->team;
        unit->level = def->level;
        unit->x = def->x;
        unit->y = def->y;
        unit->hp = def->hp;
        unit->max_hp = def->max_hp;
        unit->strength = def->strength;
        unit->defense = def->defense;
        unit->speed = def->speed;
        unit->movement = def->movement;
        unit->sprite_id = def->sprite_id;
    }
}

static void demo_update(void *user, const tac_input *input, uint32_t tick_ms)
{
    demo_state *state = (demo_state *)user;
    int events;
    int menu_pressed;

    state->time_ms = tick_ms;
    menu_pressed = tac_input_triggered(input, TAC_ACTION_MENU);
    events = tac_bf_handle_input(&state->field, &state->map, state->units,
                                 DEMO_UNIT_COUNT, input);

    if (menu_pressed) {
        printf("[field] START pressed: no action in Milestone 1\n");
    }
    if ((events & TAC_BF_EVENT_MOVED) != 0) {
        printf("[field] moved cursor=%u,%u cam=%d,%d\n",
               (unsigned)state->field.cursor_x, (unsigned)state->field.cursor_y,
               (int)state->field.camera.x, (int)state->field.camera.y);
    }
    if ((events & TAC_BF_EVENT_SELECTED) != 0) {
        int index = (int)state->field.selected;
        if (valid_unit_index(index)) {
            printf("[field] selected %s (unit %d) at %u,%u\n",
                   state->units[index].name, index,
                   (unsigned)state->field.cursor_x,
                   (unsigned)state->field.cursor_y);
        }
    }
    if ((events & TAC_BF_EVENT_DESELECTED) != 0) {
        int index = (int)state->field.status_unit;
        if (valid_unit_index(index)) {
            printf("[field] released %s at %u,%u\n", state->units[index].name,
                   (unsigned)state->field.cursor_x,
                   (unsigned)state->field.cursor_y);
        }
    }
    if ((events & TAC_BF_EVENT_REFUSED) != 0) {
        int index = (int)state->field.status_unit;
        if (state->field.status == TAC_BF_STATUS_NOT_PLAYER && valid_unit_index(index)) {
            printf("[field] refused at %u,%u: %s is an enemy unit\n",
                   (unsigned)state->field.cursor_x,
                   (unsigned)state->field.cursor_y, state->units[index].name);
        } else {
            printf("[field] refused at %u,%u: no unit on this tile\n",
                   (unsigned)state->field.cursor_x,
                   (unsigned)state->field.cursor_y);
        }
    }
    if (menu_pressed || events != 0) {
        fflush(stdout);
    }
}

static void demo_draw_tilemap(const demo_state *state)
{
    tac_sprite sprites[DEMO_MAP_W * DEMO_MAP_H];
    int count = 0;
    int tile = (int)state->map.tile_size;
    int cam_x = (int)state->field.camera.x;
    int cam_y = (int)state->field.camera.y;
    int first_tx = cam_x / tile;
    int first_ty = cam_y / tile;
    int end_tx = (cam_x + state->layout.map.w + tile - 1) / tile;
    int end_ty = (cam_y + state->layout.map.h + tile - 1) / tile;
    int tx;
    int ty;

    if (first_tx < 0) {
        first_tx = 0;
    }
    if (first_ty < 0) {
        first_ty = 0;
    }
    if (end_tx > (int)state->map.width) {
        end_tx = (int)state->map.width;
    }
    if (end_ty > (int)state->map.height) {
        end_ty = (int)state->map.height;
    }

    for (ty = first_ty; ty < end_ty; ty++) {
        for (tx = first_tx; tx < end_tx; tx++) {
            int tile_index = tac_bf_tile_index_at(&state->map, tx, ty);
            tac_sprite *sprite;

            if (tile_index < 0 || count >= (int)(sizeof(sprites) / sizeof(sprites[0]))) {
                continue;
            }
            sprite = &sprites[count++];
            sprite->src_x = (int16_t)((tile_index % DEMO_TILESET_COLUMNS) * tile);
            sprite->src_y = (int16_t)((tile_index / DEMO_TILESET_COLUMNS) * tile);
            sprite->w = (int16_t)tile;
            sprite->h = (int16_t)tile;
            sprite->dst_x = (int16_t)(tx * tile - cam_x);
            sprite->dst_y = (int16_t)(ty * tile - cam_y);
        }
    }
    tac_gfx_draw_sprites(state->tileset, sprites, count, state->colors.white);
}

static void demo_draw_brackets(const demo_state *state, unsigned int tile_x,
                               unsigned int tile_y, uint16_t color)
{
    int left;
    int top;
    int tile = (int)state->map.tile_size;

    left = (int)tile_x * tile - (int)state->field.camera.x;
    top = (int)tile_y * tile - (int)state->field.camera.y;

    /* Four L-shaped corner brackets around one tile. */
    tac_gfx_draw_rect(left, top, 5, 2, color);
    tac_gfx_draw_rect(left, top, 2, 5, color);
    tac_gfx_draw_rect(left + tile - 5, top, 5, 2, color);
    tac_gfx_draw_rect(left + tile - 2, top, 2, 5, color);
    tac_gfx_draw_rect(left, top + tile - 2, 5, 2, color);
    tac_gfx_draw_rect(left, top + tile - 5, 2, 5, color);
    tac_gfx_draw_rect(left + tile - 5, top + tile - 2, 5, 2, color);
    tac_gfx_draw_rect(left + tile - 2, top + tile - 5, 2, 5, color);
}

static void demo_draw_selection(const demo_state *state)
{
    int index = (int)state->field.selected;

    if (!valid_unit_index(index)) {
        return;
    }
    demo_draw_brackets(state, state->units[index].x, state->units[index].y,
                       state->colors.teal);
}

static void demo_draw_units(const demo_state *state)
{
    int order[DEMO_UNIT_COUNT];
    int count = DEMO_UNIT_COUNT;
    int tile = (int)state->map.tile_size;
    int cam_x = (int)state->field.camera.x;
    int cam_y = (int)state->field.camera.y;
    int i;
    int j;

    for (i = 0; i < DEMO_UNIT_COUNT; i++) {
        order[i] = i;
    }
    /* Stable insertion sort by anchor y; ties keep runtime unit index order. */
    for (i = 1; i < count; i++) {
        int key = order[i];
        j = i - 1;
        while (j >= 0 && state->units[order[j]].y > state->units[key].y) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }

    for (i = 0; i < count; i++) {
        int index = order[i];
        const tac_bf_unit *unit = &state->units[index];
        int dst_x = (int)unit->x * tile - cam_x + tile / 2 - DEMO_UNIT_ORIGIN_X;
        int dst_y = (int)unit->y * tile - cam_y + tile - DEMO_UNIT_ORIGIN_Y;
        unsigned int frame;

        if (dst_x + DEMO_UNIT_FRAME <= 0 || dst_x >= state->layout.map.w ||
            dst_y + DEMO_UNIT_FRAME <= 0 || dst_y >= state->layout.map.h) {
            continue;
        }
        frame = ((state->time_ms / 450u) + (unsigned int)index) & 1u;
        tac_gfx_draw_sprite(state->unit_tex[unit->sprite_id], (int)(frame * DEMO_UNIT_FRAME),
                            0, DEMO_UNIT_FRAME, DEMO_UNIT_FRAME, dst_x, dst_y,
                            state->colors.white);
    }
}

static void demo_draw_cursor(const demo_state *state)
{
    int tile = (int)state->map.tile_size;
    int dst_x = (int)state->field.cursor_x * tile - (int)state->field.camera.x;
    int dst_y = (int)state->field.cursor_y * tile - (int)state->field.camera.y;
    int frame = (int)((state->time_ms / 260u) & 1u);

    tac_gfx_draw_sprite(state->cursor, frame * tile, 0, tile, tile, dst_x, dst_y,
                        state->colors.white);
}

static void demo_text(const demo_state *state, int x, int y, const char *text,
                      uint16_t color)
{
    tac_gfx_draw_text(&state->font, x, y, text, color);
}

static void demo_text_right(const demo_state *state, int right_x, int y,
                            const char *text, uint16_t color)
{
    int width = tac_gfx_text_width(&state->font, text);
    demo_text(state, right_x - width, y, text, color);
}

static const char *status_message(const demo_state *state, uint16_t *color)
{
    static char buffer[64];
    int index = (int)state->field.status_unit;

    switch ((tac_bf_status)state->field.status) {
    case TAC_BF_STATUS_SELECTED:
        *color = state->colors.teal;
        if (valid_unit_index(index)) {
            snprintf(buffer, sizeof(buffer), "%s selected. Press CROSS to release.",
                     state->units[index].name);
            return buffer;
        }
        return "Unit selected.";
    case TAC_BF_STATUS_DESELECTED:
        *color = state->colors.muted;
        if (valid_unit_index(index)) {
            snprintf(buffer, sizeof(buffer), "%s released.", state->units[index].name);
            return buffer;
        }
        return "Unit released.";
    case TAC_BF_STATUS_NO_UNIT:
        *color = state->colors.warning;
        return "No unit on this tile.";
    case TAC_BF_STATUS_NOT_PLAYER:
        *color = state->colors.warning;
        return "Only player units can be selected.";
    case TAC_BF_STATUS_NONE:
    default:
        *color = state->colors.muted;
        return "Move the cursor with the D-pad.";
    }
}

static void demo_draw_panel(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_field_layout *layout = &state->layout;
    char line[48];
    const tac_terrain_info *terrain;
    int hover_index;
    int selected_index = (int)state->field.selected;
    int has_selection = valid_unit_index(selected_index);

    tac_gfx_draw_rect(layout->panel.x, layout->panel.y, layout->panel.w,
                      layout->panel.h, c->panel_bg);
    tac_gfx_draw_rect(layout->panel.x, layout->panel.y, layout->panel.w, 34,
                      c->panel_top);
    tac_gfx_draw_rect(layout->panel.x, 33, layout->panel.w, 1, c->gold);

    demo_text(state, 328, 6, "TACTICA", c->gold_bright);
    demo_text(state, 328, 17, "THE HOLLOW WATCH", c->muted);

    demo_text(state, 328, 42, "TURN 1  PLAYER PHASE", c->text);
    demo_text(state, 328, 54, "SELECTED", c->muted);
    demo_text(state, 328, 64,
              has_selection ? state->units[selected_index].name : "None",
              has_selection ? c->gold_bright : c->muted);
    tac_gfx_draw_rect(328, 77, 136, 1, c->border);

    snprintf(line, sizeof(line), "TILE %02u,%02u",
             (unsigned)state->field.cursor_x, (unsigned)state->field.cursor_y);
    demo_text(state, 328, 84, line, c->gold);

    hover_index = tac_bf_unit_at(state->units, DEMO_UNIT_COUNT,
                                 (int)state->field.cursor_x,
                                 (int)state->field.cursor_y);
    terrain = tac_bf_terrain_at(&state->map, (int)state->field.cursor_x,
                                (int)state->field.cursor_y);

    if (hover_index >= 0) {
        const tac_bf_unit *unit = &state->units[hover_index];
        int bar_w;

        demo_text(state, 328, 95, unit->name, c->text);
        snprintf(line, sizeof(line), "%s  Lv%u", unit->class_name,
                 (unsigned)unit->level);
        demo_text(state, 328, 106, line, c->muted);
        demo_text(state, 328, 117, unit->team == TAC_TEAM_PLAYER ? "TEAM  PLAYER" : "TEAM  ENEMY",
                  unit->team == TAC_TEAM_PLAYER ? c->player : c->enemy);
        snprintf(line, sizeof(line), "HP %u/%u", (unsigned)unit->hp,
                 (unsigned)unit->max_hp);
        demo_text(state, 328, 128, line, c->hp_green);

        tac_gfx_draw_rect(328, 139, 136, 7, c->hp_bg);
        bar_w = unit->max_hp > 0u ? (136 * (int)unit->hp) / (int)unit->max_hp : 0;
        if (bar_w > 136) {
            bar_w = 136;
        }
        if (bar_w > 0) {
            tac_gfx_draw_rect(328, 139, bar_w, 7, c->hp_green);
        }

        snprintf(line, sizeof(line), "STR %02u  DEF %02u", (unsigned)unit->strength,
                 (unsigned)unit->defense);
        demo_text(state, 328, 150, line, c->text);
        snprintf(line, sizeof(line), "SPD %02u  MOV %02u", (unsigned)unit->speed,
                 (unsigned)unit->movement);
        demo_text(state, 328, 160, line, c->text);
        if (terrain != NULL) {
            snprintf(line, sizeof(line), "%s  Def +%u", terrain->name,
                     (unsigned)terrain->defense_bonus);
            demo_text(state, 328, 172, line, c->muted);
        }
    } else if (terrain != NULL) {
        demo_text(state, 328, 96, terrain->name, c->text);
        snprintf(line, sizeof(line), "Defense +%u", (unsigned)terrain->defense_bonus);
        demo_text(state, 328, 108, line, c->muted);
        if (terrain->move_cost == 0u) {
            demo_text(state, 328, 118, "Foot cost: --", c->muted);
        } else {
            snprintf(line, sizeof(line), "Foot cost: %u", (unsigned)terrain->move_cost);
            demo_text(state, 328, 118, line, c->muted);
        }
        demo_text(state, 328, 130, terrain->note, c->muted);
        demo_text(state, 328, 146, "No unit here.", c->muted);
    }

    tac_gfx_draw_rect(328, 186, 136, 1, c->border);
    demo_text(state, 328, 194, "CONTROLS", c->muted);
    demo_text(state, 328, 205, "D-pad  Move cursor", c->text);
    demo_text(state, 328, 215, "CROSS  Select unit", c->text);
    demo_text(state, 328, 225, "START  No action yet", c->text);

    tac_gfx_draw_rect(320, 248, 160, 24, c->panel_bottom);
    tac_gfx_draw_rect(320, 248, 160, 1, c->border);
    snprintf(line, sizeof(line), "CAM %02d,%02d",
             (int)state->field.camera.x, (int)state->field.camera.y);
    demo_text(state, 328, 256, line, c->muted);
    demo_text_right(state, 464, 256, "MAP 24x16", c->muted);
}

static void demo_draw_context(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_rect *strip = &state->layout.context;
    const char *hint;
    const char *message;
    uint16_t message_color;
    char pos[32];
    int hover_index;

    tac_gfx_draw_rect(strip->x, strip->y, strip->w, strip->h, c->strip_bg);
    tac_gfx_draw_rect(strip->x, strip->y, strip->w, 1, c->gold);

    hover_index = tac_bf_unit_at(state->units, DEMO_UNIT_COUNT,
                                 (int)state->field.cursor_x,
                                 (int)state->field.cursor_y);
    if (hover_index >= 0 && state->units[hover_index].team == TAC_TEAM_PLAYER) {
        hint = ((int)state->field.selected == hover_index) ? "CROSS  Release unit"
                                                           : "CROSS  Select unit";
    } else if (hover_index >= 0) {
        hint = "CROSS  Enemy unit";
    } else {
        hint = "CROSS  No unit here";
    }
    demo_text(state, 8, 244, hint, c->gold_bright);

    snprintf(pos, sizeof(pos), "TILE %02u,%02u",
             (unsigned)state->field.cursor_x, (unsigned)state->field.cursor_y);
    demo_text_right(state, 312, 244, pos, c->text);

    message = status_message(state, &message_color);
    demo_text(state, 8, 256, message, message_color);
}

static void demo_draw(void *user)
{
    demo_state *state = (demo_state *)user;
    const tac_rect *map = &state->layout.map;

    tac_gfx_set_scissor(map->x, map->y, map->w, map->h);
    demo_draw_tilemap(state);
    demo_draw_units(state);
    demo_draw_selection(state);
    /* When the cursor rests on the selected unit, the teal selection brackets
       already mark that tile; draw the gold cursor on every other tile. */
    if (!valid_unit_index(state->field.selected) ||
        state->field.cursor_x != state->units[state->field.selected].x ||
        state->field.cursor_y != state->units[state->field.selected].y) {
        demo_draw_cursor(state);
    }
    tac_gfx_reset_scissor();

    demo_draw_panel(state);
    demo_draw_context(state);
}

int demo_app_run(void)
{
    static demo_state state;
    tac_app app;
    int result;

    memset(&state, 0, sizeof(state));
    if (tac_mem_init() != 0) {
        printf("[boot] ERROR: fixed arena reservation failed\n");
        fflush(stdout);
        return -1;
    }
    tac_core_log_memory();

    if (tac_gfx_init() != 0) {
        printf("[boot] ERROR: GU backend init failed\n");
        fflush(stdout);
        tac_mem_shutdown();
        return -2;
    }

    tac_layout_field(&state.layout);
    demo_init_colors(&state.colors);
    if (demo_load_assets(&state) != 0) {
        printf("[boot] ERROR: placeholder asset load failed\n");
        fflush(stdout);
        tac_gfx_shutdown();
        tac_mem_shutdown();
        return -3;
    }
    demo_log_vram();

    if (demo_build_map(&state) != 0) {
        tac_gfx_shutdown();
        tac_mem_shutdown();
        return -4;
    }
    demo_build_units(&state);
    tac_bf_init(&state.field, &state.map, DEMO_START_X, DEMO_START_Y);

    printf("[field] FIELD layout map=320x240 context=320x32 panel=160x272\n");
    printf("[field] map 24x16 at 16 px, 5 units, cursor start %u,%u, camera %d,%d\n",
           (unsigned)state.field.cursor_x, (unsigned)state.field.cursor_y,
           (int)state.field.camera.x, (int)state.field.camera.y);
    fflush(stdout);

    app.user = &state;
    app.update = demo_update;
    app.draw = demo_draw;
    result = tac_engine_run(&app, &state);

    tac_gfx_shutdown();
    tac_mem_shutdown();
    return result;
}
