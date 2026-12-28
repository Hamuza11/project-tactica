#include "demo_app.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "demo_assets.h"
#include "tactica/ai.h"
#include "tactica/battle.h"
#include "tactica/combat.h"
#include "tactica/core.h"
#include "tactica/graphics.h"
#include "tactica/layout.h"
#include "tactica/memory.h"
#include "tactica/ui.h"
#include "tactica/version.h"

#define DEMO_MAP_W 24
#define DEMO_MAP_H 16
#define DEMO_TILE 16
#define DEMO_TILESET_COLUMNS 4
#define DEMO_UNIT_FRAME 32
#define DEMO_UNIT_ORIGIN_X 16
#define DEMO_UNIT_ORIGIN_Y 30
#define DEMO_START_X 4
#define DEMO_START_Y 12
#define DEMO_SEED 0x2F6E2B1u

#define DEMO_BANNER_MS 800u
#define DEMO_MOVE_STEP_MS 70u
#define DEMO_FLASH_MS 140u
#define DEMO_FLOAT_MS 800u
#define DEMO_PAUSE_MS 160u
#define DEMO_STRIKE_GAP_MS 500u
#define DEMO_MAX_FX 10

#define DEMO_UNIT_KIND_COUNT 4

typedef enum {
    DEMO_FX_FLOAT_DAMAGE = 0,
    DEMO_FX_FLOAT_MISS,
    DEMO_FX_FLOAT_HEAL,
    DEMO_FX_FLOAT_LEVEL,
    DEMO_FX_FLOAT_BREAK,
    DEMO_FX_FLASH
} demo_fx_kind;

typedef enum {
    DEMO_ANIM_NONE = 0,
    DEMO_ANIM_BANNER,
    DEMO_ANIM_MOVE,
    DEMO_ANIM_EFFECTS,
    DEMO_ANIM_PAUSE
} demo_anim_kind;

typedef enum {
    DEMO_NEXT_FREE = 0,
    DEMO_NEXT_ENEMY_START,
    DEMO_NEXT_ENEMY_CONT,
    DEMO_NEXT_RESULT
} demo_next_kind;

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
    uint16_t row_hi;
    uint16_t disabled;
    uint16_t dim;
    uint16_t overlay_move;
    uint16_t overlay_move_edge;
    uint16_t overlay_threat;
    uint16_t danger;
    uint16_t danger_edge;
    uint16_t flash;
    uint16_t float_damage;
    uint16_t float_miss;
} demo_colors;

typedef struct {
    int16_t x;
    int16_t y;
    int16_t value;
    uint16_t delay_ms;
    uint8_t kind;
    uint8_t crit;
} demo_fx;

typedef struct {
    tac_field_layout layout;
    tac_texture tileset;
    tac_texture cursor;
    tac_texture font_tex;
    tac_texture unit_tex[DEMO_UNIT_KIND_COUNT];
    tac_font font;
    demo_colors colors;
    uint8_t cells[DEMO_MAP_W * DEMO_MAP_H];
    uint8_t tiles[DEMO_MAP_W * DEMO_MAP_H];
    tac_map_def map_def;
    tac_battle_defs defs;
    tac_arena *battle_arena;
    tac_battle *battle;

    uint32_t time_ms;
    uint8_t mode;
    int16_t active_unit;
    int8_t command;
    int8_t map_command;
    int8_t item_row;
    uint8_t cursor_x;
    uint8_t cursor_y;
    uint8_t danger_on;
    uint8_t forecast_layout;
    tac_camera camera;
    char status[96];
    uint16_t status_color;

    uint8_t anim;
    uint8_t anim_next;
    uint32_t anim_start_ms;
    uint32_t anim_dur_ms;
    char banner_title[28];
    char banner_sub[28];
    tac_ai_plan plan;
    demo_fx fx[DEMO_MAX_FX];
    uint8_t fx_count;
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

static const tac_terrain_def DEMO_TERRAINS[5] = {
    { "plain", "Plain", "Open ground.", 0u, 0u, 0u, { 1u, 1u, 1u, 1u } },
    { "forest", "Forest", "Dense trees.", 1u, 1u, 0u, { 2u, 2u, 3u, 1u } },
    { "hill", "Hill", "High ground.", 2u, 2u, 0u, { 2u, 3u, 3u, 1u } },
    { "water", "Water", "Too deep on foot.", 3u, 0u, 0u, { 0u, 0u, 0u, 1u } },
    { "wall", "Ruin Wall", "Blocks movement.", 4u, 0u, 0u, { 0u, 0u, 0u, 0u } }
};

static const tac_class_def DEMO_CLASSES[4] = {
    { "wayfinder", "Wayfinder", TAC_MOVE_FOOT,
      { 18, 6, 1, 7, 7, 3, 4, 2, 5 }, { 70, 50, 20, 55, 55, 40, 35, 30, 0 },
      1u << 0, 0u },
    { "warden", "Warden", TAC_MOVE_HEAVY,
      { 22, 8, 0, 5, 4, 2, 7, 1, 4 }, { 80, 60, 5, 40, 30, 25, 60, 20, 0 },
      1u << 1, 1u },
    { "raider", "Raider", TAC_MOVE_FOOT,
      { 17, 6, 0, 4, 5, 1, 3, 0, 5 }, { 50, 40, 0, 30, 35, 15, 25, 5, 0 },
      1u << 1, 2u },
    { "archer", "Archer", TAC_MOVE_FOOT,
      { 16, 5, 1, 8, 6, 3, 3, 2, 4 }, { 60, 45, 15, 65, 50, 35, 25, 25, 0 },
      1u << 2, 3u }
};

static const tac_weapon_def DEMO_WEAPONS[3] = {
    { "sunsteel_sabre", "Sunsteel Sabre", 0u, TAC_DAMAGE_PHYSICAL, 5, 95, 5, 1u, 1u, 30u },
    { "oakwood_maul", "Oakwood Maul", 1u, TAC_DAMAGE_PHYSICAL, 8, 75, 0, 1u, 1u, 25u },
    { "shortbow", "Shortbow", 2u, TAC_DAMAGE_PHYSICAL, 4, 85, 5, 2u, 2u, 25u }
};

static const tac_item_def DEMO_ITEMS[1] = {
    { "field_tonic", "Field Tonic", 10, 2u }
};

/* stat_modifiers index: hp, strength, magic, skill, speed, luck, defense,
   resistance, movement. */
static const tac_unit_def DEMO_UNIT_DEFS[4] = {
    { "rin", "Rin", TAC_TEAM_PLAYER, 0u, 1u, 0u,
      { 2, 0, 0, 0, 0, 1, 0, 0, 0 }, 2u,
      { TAC_INV_WEAPON, TAC_INV_ITEM }, { 0u, 0u }, 0, 30u, 0u },
    { "toma", "Toma", TAC_TEAM_PLAYER, 1u, 1u, 0u,
      { 3, 0, 0, 0, 0, 0, 0, 0, 0 }, 1u,
      { TAC_INV_WEAPON }, { 1u }, 0, 30u, 1u },
    { "hollow_raider", "Hollow Raider", TAC_TEAM_ENEMY, 2u, 1u, 0u,
      { 0 }, 1u, { TAC_INV_WEAPON }, { 1u }, 0, 30u, 2u },
    { "tower_archer", "Tower Archer", TAC_TEAM_ENEMY, 3u, 1u, 0u,
      { 0, 0, 0, 0, 1, 0, 0, 0, 0 }, 1u, { TAC_INV_WEAPON }, { 2u }, 0, 35u, 3u }
};

static const tac_deployment DEMO_DEPLOYMENTS[5] = {
    { 0u, 4u, 12u, 1u },
    { 1u, 3u, 13u, 0u },
    { 2u, 13u, 4u, 0u },
    { 2u, 17u, 5u, 0u },
    { 3u, 21u, 8u, 0u }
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

static void demo_enemy_next(demo_state *state);
static void demo_show_result(demo_state *state);
static void demo_finish_next(demo_state *state, uint8_t next);
static void demo_log_events(const demo_state *state, const tac_battle_event *events,
                            int count);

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
    c->row_hi = tac_gfx_color(42, 74, 92, 255);
    c->disabled = tac_gfx_color(96, 104, 118, 255);
    c->dim = tac_gfx_color(6, 8, 14, 170);
    c->overlay_move = tac_gfx_color(72, 138, 255, 105);
    c->overlay_move_edge = tac_gfx_color(150, 200, 255, 255);
    c->overlay_threat = tac_gfx_color(255, 84, 84, 100);
    c->danger = tac_gfx_color(255, 150, 60, 105);
    c->danger_edge = tac_gfx_color(255, 196, 110, 255);
    c->flash = tac_gfx_color(255, 250, 220, 185);
    c->float_damage = tac_gfx_color(255, 236, 220, 255);
    c->float_miss = tac_gfx_color(190, 198, 212, 255);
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
    state->unit_tex[0] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_rin, "demo_hero_rin");
    state->unit_tex[1] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_toma, "demo_hero_toma");
    state->unit_tex[2] =
        create_named_texture(&DESC_UNIT, &demo_blob_unit_raider, "demo_raider");
    state->unit_tex[3] =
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
            printf("[demo] ERROR: map row %d has %u columns, expected %d\n", y,
                   (unsigned)strlen(row), DEMO_MAP_W);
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

    memset(&state->map_def, 0, sizeof(state->map_def));
    state->map_def.id = "old_watchtower";
    state->map_def.name = "The Old Watchtower";
    state->map_def.width = DEMO_MAP_W;
    state->map_def.height = DEMO_MAP_H;
    state->map_def.tile_size = DEMO_TILE;
    state->map_def.cells = state->cells;
    state->map_def.tiles = state->tiles;
    state->map_def.victory = (uint8_t)TAC_VICTORY_DEFEAT_ALL_ENEMIES;
    state->map_def.defeat = (uint8_t)TAC_DEFEAT_ALL_PLAYERS_DEFEATED;
    state->map_def.deployment_count = 5u;
    state->map_def.deployments = DEMO_DEPLOYMENTS;

    memset(&state->defs, 0, sizeof(state->defs));
    state->defs.terrains = DEMO_TERRAINS;
    state->defs.terrain_count = 5u;
    state->defs.classes = DEMO_CLASSES;
    state->defs.class_count = 4u;
    state->defs.weapons = DEMO_WEAPONS;
    state->defs.weapon_count = 3u;
    state->defs.items = DEMO_ITEMS;
    state->defs.item_count = 1u;
    state->defs.units = DEMO_UNIT_DEFS;
    state->defs.unit_count = 4u;
    state->defs.map = &state->map_def;
    return 0;
}

/* ---- Small helpers ---- */

static const char *unit_name(const demo_state *state, int index)
{
    const tac_unit *unit = &state->battle->units[index];

    return state->defs.units[unit->def_index].name;
}

static uint16_t ownership_color(const demo_state *state, uint8_t team)
{
    return team == TAC_TEAM_PLAYER ? state->colors.player : state->colors.enemy;
}

static void demo_status(demo_state *state, uint16_t color, const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    vsnprintf(state->status, sizeof(state->status), fmt, args);
    va_end(args);
    state->status_color = color;
}

static void demo_camera_follow(demo_state *state, int x, int y)
{
    tac_camera_follow(&state->camera, x, y, DEMO_TILE, DEMO_MAP_W * DEMO_TILE,
                      DEMO_MAP_H * DEMO_TILE, state->layout.map.w,
                      state->layout.map.h);
}

static void demo_set_layout(demo_state *state, int forecast)
{
    if (forecast) {
        tac_layout_forecast(&state->layout);
    } else {
        tac_layout_field(&state->layout);
    }
    state->forecast_layout = forecast ? 1u : 0u;
    tac_camera_clamp(&state->camera, DEMO_MAP_W * DEMO_TILE, DEMO_MAP_H * DEMO_TILE,
                     state->layout.map.w, state->layout.map.h);
}

static void demo_move_cursor(demo_state *state, int dx, int dy)
{
    int nx = (int)state->cursor_x + dx;
    int ny = (int)state->cursor_y + dy;

    if (nx < 0) {
        nx = 0;
    } else if (nx >= DEMO_MAP_W) {
        nx = DEMO_MAP_W - 1;
    }
    if (ny < 0) {
        ny = 0;
    } else if (ny >= DEMO_MAP_H) {
        ny = DEMO_MAP_H - 1;
    }
    if (nx != (int)state->cursor_x || ny != (int)state->cursor_y) {
        state->cursor_x = (uint8_t)nx;
        state->cursor_y = (uint8_t)ny;
        demo_camera_follow(state, nx, ny);
    }
}

/* ---- Effects ---- */

static void demo_fx_clear(demo_state *state)
{
    state->fx_count = 0u;
}

static void demo_fx_add(demo_state *state, uint8_t kind, int x, int y, int value,
                        uint8_t crit, uint16_t delay_ms)
{
    demo_fx *fx;

    if (state->fx_count >= DEMO_MAX_FX) {
        return;
    }
    fx = &state->fx[state->fx_count++];
    fx->kind = kind;
    fx->x = (int16_t)x;
    fx->y = (int16_t)y;
    fx->value = (int16_t)value;
    fx->crit = crit ? 1u : 0u;
    fx->delay_ms = delay_ms;
}

static uint32_t demo_fx_total_ms(const demo_state *state)
{
    uint32_t total = 0u;
    int i;

    for (i = 0; i < (int)state->fx_count; i++) {
        const demo_fx *fx = &state->fx[i];
        uint32_t duration =
            fx->kind == DEMO_FX_FLASH ? DEMO_FLASH_MS : DEMO_FLOAT_MS;

        if ((uint32_t)fx->delay_ms + duration > total) {
            total = (uint32_t)fx->delay_ms + duration;
        }
    }
    return total;
}

static void demo_fx_from_events(demo_state *state, const tac_battle_event *events,
                                int count)
{
    const tac_battle *battle = state->battle;
    uint16_t strike_delay = 0u;
    uint8_t strike_index = 0u;
    int i;

    for (i = 0; i < count; i++) {
        const tac_battle_event *ev = &events[i];

        switch ((tac_event_type)ev->type) {
        case TAC_EV_STRIKE_START:
            strike_delay = strike_index == 0u ? 0u : (uint16_t)DEMO_STRIKE_GAP_MS;
            strike_index++;
            break;
        case TAC_EV_STRIKE_HIT: {
            const tac_unit *target = &battle->units[ev->target];

            demo_fx_add(state, DEMO_FX_FLASH, target->x, target->y, 0, 0u, strike_delay);
            demo_fx_add(state, DEMO_FX_FLOAT_DAMAGE, target->x, target->y, ev->value,
                        (ev->flags & TAC_EV_FLAG_CRIT) != 0u ? 1u : 0u, strike_delay);
            break;
        }
        case TAC_EV_STRIKE_MISS: {
            const tac_unit *target = &battle->units[ev->target];

            demo_fx_add(state, DEMO_FX_FLOAT_MISS, target->x, target->y, 0, 0u,
                        strike_delay);
            break;
        }
        case TAC_EV_WEAPON_BROKEN: {
            const tac_unit *actor = &battle->units[ev->actor];

            demo_fx_add(state, DEMO_FX_FLOAT_BREAK, actor->x, actor->y, 0, 0u,
                        (uint16_t)(strike_delay + 160u));
            break;
        }
        case TAC_EV_LEVEL_UP: {
            const tac_unit *actor = &battle->units[ev->actor];

            demo_fx_add(state, DEMO_FX_FLOAT_LEVEL, actor->x, actor->y, 0, 0u,
                        (uint16_t)(strike_delay + 300u));
            break;
        }
        default:
            break;
        }
    }
}

/* ---- Battle events logging ---- */

static const char *const DEMO_STAT_NAMES[8] = {
    "hp", "strength", "magic", "skill", "speed", "luck", "defense", "resistance"
};

static void demo_log_events(const demo_state *state, const tac_battle_event *events,
                            int count)
{
    const tac_battle *battle = state->battle;
    int i;

    for (i = 0; i < count; i++) {
        const tac_battle_event *ev = &events[i];

        switch ((tac_event_type)ev->type) {
        case TAC_EV_ATTACK_START:
            printf("[combat] attack_start attacker=%u defender=%u\n",
                   (unsigned)ev->actor, (unsigned)ev->target);
            break;
        case TAC_EV_STRIKE_START:
            printf("[combat] strike_start attacker=%u defender=%u weapon=%u\n",
                   (unsigned)ev->actor, (unsigned)ev->target,
                   (unsigned)ev->weapon_index);
            break;
        case TAC_EV_STRIKE_MISS:
            printf("[combat] strike_miss attacker=%u defender=%u\n",
                   (unsigned)ev->actor, (unsigned)ev->target);
            break;
        case TAC_EV_STRIKE_HIT:
            printf("[combat] strike_hit attacker=%u defender=%u damage=%d crit=%u hp=%d\n",
                   (unsigned)ev->actor, (unsigned)ev->target, (int)ev->value,
                   (unsigned)((ev->flags & TAC_EV_FLAG_CRIT) != 0u ? 1u : 0u),
                   (int)ev->extra);
            break;
        case TAC_EV_WEAPON_BROKEN:
            printf("[combat] weapon_broken unit=%u item=%s\n", (unsigned)ev->actor,
                   ev->item_def < state->defs.weapon_count
                       ? state->defs.weapons[ev->item_def].id
                       : "?");
            break;
        case TAC_EV_UNIT_DEFEATED:
            printf("[combat] unit_defeated unit=%u name=%s by=%u\n",
                   (unsigned)ev->target, state->defs.units[battle->units[ev->target].def_index].name,
                   (unsigned)ev->actor);
            break;
        case TAC_EV_LEVEL_UP: {
            char gains[80];
            size_t used = 0u;
            int stat;

            gains[0] = '\0';
            for (stat = 0; stat < 8; stat++) {
                if ((ev->flags & (1u << stat)) != 0u) {
                    int written = snprintf(gains + used, sizeof(gains) - used, "%s%s",
                                           used > 0u ? "+" : "", DEMO_STAT_NAMES[stat]);
                    if (written > 0) {
                        used += (size_t)written;
                    }
                }
            }
            if (gains[0] == '\0') {
                strcpy(gains, "none");
            }
            printf("[combat] level_up unit=%u level=%d gains=%s\n", (unsigned)ev->actor,
                   (int)ev->value, gains);
            break;
        }
        case TAC_EV_ATTACK_END:
            printf("[combat] attack_end attacker=%u defender=%u\n",
                   (unsigned)ev->actor, (unsigned)ev->target);
            break;
        case TAC_EV_ITEM_USED:
            printf("[battle] item unit=%u item=%s healed=%d hp=%d\n", (unsigned)ev->actor,
                   ev->item_def < state->defs.item_count ? state->defs.items[ev->item_def].id
                                                         : "?",
                   (int)ev->value, (int)ev->extra);
            break;
        case TAC_EV_AI_ACTION_DONE:
            printf("[ai] action_done unit=%u attacked=%u target=%d\n",
                   (unsigned)ev->actor,
                   (unsigned)((ev->flags & TAC_EV_FLAG_ATTACKED) != 0u ? 1u : 0u),
                   ev->target == TAC_AI_NO_TARGET ? -1 : (int)ev->target);
            break;
        case TAC_EV_PHASE_CHANGED:
            printf("[battle] phase=%s turn=%d\n",
                   ev->value == (int16_t)TAC_PHASE_ENEMY ? "enemy" : "player",
                   (int)ev->extra);
            break;
        default:
            break;
        }
    }
    if (count > 0) {
        fflush(stdout);
    }
}

static void demo_status_from_events(demo_state *state, const tac_battle_event *events,
                                    int count)
{
    const tac_battle *battle = state->battle;
    int i;

    for (i = 0; i < count; i++) {
        const tac_battle_event *ev = &events[i];

        switch ((tac_event_type)ev->type) {
        case TAC_EV_STRIKE_HIT: {
            const tac_unit *target = &battle->units[ev->target];

            if (!target->alive) {
                demo_status(state, state->colors.gold_bright, "%s defeats %s!",
                            unit_name(state, ev->actor), unit_name(state, ev->target));
            } else if (ev->flags & TAC_EV_FLAG_CRIT) {
                demo_status(state, state->colors.gold_bright, "Critical! %s takes %d.",
                            unit_name(state, ev->target), (int)ev->value);
            } else {
                demo_status(state, state->colors.text, "%s hits %s for %d.",
                            unit_name(state, ev->actor), unit_name(state, ev->target),
                            (int)ev->value);
            }
            break;
        }
        case TAC_EV_STRIKE_MISS:
            demo_status(state, state->colors.muted, "%s misses %s.",
                        unit_name(state, ev->actor), unit_name(state, ev->target));
            break;
        case TAC_EV_WEAPON_BROKEN:
            demo_status(state, state->colors.warning, "%s's weapon breaks!",
                        unit_name(state, ev->actor));
            break;
        case TAC_EV_LEVEL_UP:
            demo_status(state, state->colors.teal, "%s reaches level %d!",
                        unit_name(state, ev->actor), (int)ev->value);
            break;
        default:
            break;
        }
    }
}

/* ---- Battle lifecycle ---- */

static int demo_start_battle(demo_state *state, uint32_t seed)
{
    state->battle = tac_battle_create(state->battle_arena, &state->defs, seed);
    if (state->battle == NULL) {
        printf("[battle] ERROR: battle init failed (seed=0x%08X)\n", (unsigned)seed);
        fflush(stdout);
        return -1;
    }
    tac_layout_field(&state->layout);
    state->forecast_layout = 0u;
    tac_camera_init(&state->camera, DEMO_MAP_W * DEMO_TILE, DEMO_MAP_H * DEMO_TILE,
                    state->layout.map.w, state->layout.map.h);
    state->cursor_x = DEMO_START_X;
    state->cursor_y = DEMO_START_Y;
    demo_camera_follow(state, state->cursor_x, state->cursor_y);
    state->mode = TAC_UI_FREE;
    state->active_unit = -1;
    state->command = (int8_t)TAC_CMD_ATTACK;
    state->map_command = (int8_t)TAC_MAP_CMD_RESUME;
    state->item_row = 0;
    state->danger_on = 0u;
    state->anim = DEMO_ANIM_NONE;
    state->fx_count = 0u;
    demo_status(state, state->colors.text, "Player phase. Select a unit.");

    printf("[battle] created seed=0x%08X map=%s %ux%u turn=%u phase=player result=ongoing units=%u\n",
           (unsigned)seed, state->map_def.id, (unsigned)state->battle->width,
           (unsigned)state->battle->height, (unsigned)state->battle->turn,
           (unsigned)state->battle->unit_count);
    printf("[battle] arena battle state=%u B used=%u B capacity=%u B (M2 64x64/32-unit check in host tests)\n",
           (unsigned)tac_battle_state_bytes(), (unsigned)state->battle_arena->used,
           (unsigned)state->battle_arena->capacity);
    printf("[phase] player phase turn=%u\n", (unsigned)state->battle->turn);
    fflush(stdout);
    return 0;
}

static void demo_show_result(demo_state *state)
{
    const tac_battle *battle = state->battle;

    state->anim = DEMO_ANIM_NONE;
    state->mode = TAC_UI_RESULT;
    state->active_unit = -1;
    state->danger_on = 0u;
    demo_set_layout(state, 0);
    if (battle->result == TAC_RESULT_VICTORY) {
        demo_status(state, state->colors.gold_bright, "Victory! All enemies are defeated.");
        printf("[battle] result=victory turn=%u\n", (unsigned)battle->turn);
    } else {
        demo_status(state, state->colors.enemy, "Defeat. Your party has fallen.");
        printf("[battle] result=defeat turn=%u\n", (unsigned)battle->turn);
    }
    fflush(stdout);
}

static void demo_finish_next(demo_state *state, uint8_t next)
{
    state->anim = DEMO_ANIM_NONE;
    switch ((demo_next_kind)next) {
    case DEMO_NEXT_FREE:
        state->mode = TAC_UI_FREE;
        break;
    case DEMO_NEXT_ENEMY_START:
        demo_enemy_next(state);
        break;
    case DEMO_NEXT_ENEMY_CONT:
        if (state->battle->result != TAC_RESULT_ONGOING) {
            demo_show_result(state);
        } else {
            demo_enemy_next(state);
        }
        break;
    case DEMO_NEXT_RESULT:
        demo_show_result(state);
        break;
    default:
        state->mode = TAC_UI_FREE;
        break;
    }
}

static void demo_start_effects(demo_state *state, uint8_t next)
{
    if (state->fx_count == 0u) {
        demo_finish_next(state, next);
        return;
    }
    state->anim = DEMO_ANIM_EFFECTS;
    state->anim_next = next;
    state->anim_start_ms = state->time_ms;
    state->anim_dur_ms = demo_fx_total_ms(state);
}

static void demo_enemy_next(demo_state *state)
{
    tac_battle *battle = state->battle;
    tac_battle_event events[TAC_MAX_EVENTS];
    tac_ai_plan plan;
    int event_count = 0;
    int enemy;
    int err;
    int i;

    enemy = tac_battle_next_enemy(battle);
    if (enemy < 0) {
        err = tac_battle_start_player_phase(battle, events, TAC_MAX_EVENTS,
                                            &event_count);
        if (err != TAC_BATTLE_ERR_NONE) {
            printf("[battle] ERROR: start player phase failed (%d)\n", err);
            fflush(stdout);
        }
        demo_log_events(state, events, event_count);
        if (battle->result != TAC_RESULT_ONGOING) {
            demo_show_result(state);
            return;
        }
        for (i = 0; i < (int)battle->unit_count; i++) {
            const tac_unit *unit = &battle->units[i];

            if (unit->alive && unit->team == TAC_TEAM_PLAYER) {
                state->cursor_x = unit->x;
                state->cursor_y = unit->y;
                break;
            }
        }
        demo_set_layout(state, 0);
        demo_camera_follow(state, state->cursor_x, state->cursor_y);
        demo_status(state, state->colors.teal, "Player Phase - Turn %u.",
                    (unsigned)battle->turn);
        printf("[phase] player phase turn=%u banner\n", (unsigned)battle->turn);
        fflush(stdout);
        snprintf(state->banner_title, sizeof(state->banner_title), "PLAYER PHASE");
        snprintf(state->banner_sub, sizeof(state->banner_sub), "TURN %u",
                 (unsigned)battle->turn);
        state->anim = DEMO_ANIM_BANNER;
        state->anim_next = DEMO_NEXT_FREE;
        state->anim_start_ms = state->time_ms;
        state->anim_dur_ms = DEMO_BANNER_MS;
        return;
    }

    err = tac_ai_take_action(battle, enemy, &plan, events, TAC_MAX_EVENTS,
                             &event_count);
    if (err != TAC_BATTLE_ERR_NONE) {
        printf("[ai] ERROR unit=%d action failed (%d); skipping\n", enemy, err);
        fflush(stdout);
        battle->units[enemy].acted = 1u;
        state->anim = DEMO_ANIM_PAUSE;
        state->anim_next = DEMO_NEXT_ENEMY_CONT;
        state->anim_start_ms = state->time_ms;
        state->anim_dur_ms = DEMO_PAUSE_MS;
        return;
    }

    printf("[ai] unit=%d name=%s from=%u,%u to=%u,%u steps=%u target=%s attacked=%u\n",
           enemy, unit_name(state, enemy), (unsigned)plan.path_x[0],
           (unsigned)plan.path_y[0], (unsigned)plan.dest_x, (unsigned)plan.dest_y,
           (unsigned)(plan.path_len - 1u),
           plan.attacked ? unit_name(state, plan.target) : "none",
           (unsigned)plan.attacked);
    fflush(stdout);
    demo_log_events(state, events, event_count);
    demo_status_from_events(state, events, event_count);

    demo_fx_clear(state);
    demo_fx_from_events(state, events, event_count);
    state->plan = plan;
    demo_set_layout(state, 0);
    demo_camera_follow(state, plan.dest_x, plan.dest_y);

    if (plan.path_len > 1u) {
        state->anim = DEMO_ANIM_MOVE;
        state->anim_next = DEMO_NEXT_ENEMY_CONT;
        state->anim_start_ms = state->time_ms;
        state->anim_dur_ms = (uint32_t)(plan.path_len - 1u) * DEMO_MOVE_STEP_MS;
    } else if (state->fx_count > 0u) {
        if (plan.attacked) {
            const tac_unit *target = &battle->units[plan.target];

            demo_camera_follow(state, target->x, target->y);
        }
        state->anim_next = DEMO_NEXT_ENEMY_CONT;
        demo_start_effects(state, DEMO_NEXT_ENEMY_CONT);
    } else {
        state->anim = DEMO_ANIM_PAUSE;
        state->anim_next = DEMO_NEXT_ENEMY_CONT;
        state->anim_start_ms = state->time_ms;
        state->anim_dur_ms = DEMO_PAUSE_MS;
    }
}

static void demo_cancel_action_move(demo_state *state, int unit_index)
{
    tac_battle *battle = state->battle;
    tac_unit *unit = &battle->units[unit_index];
    int err;
    int ox = (int)unit->origin_x;
    int oy = (int)unit->origin_y;

    err = tac_battle_cancel_move(battle, unit_index);
    if (err != TAC_BATTLE_ERR_NONE) {
        printf("[battle] ERROR: cancel move failed unit=%d (%d)\n", unit_index, err);
        fflush(stdout);
        return;
    }
    state->cursor_x = unit->x;
    state->cursor_y = unit->y;
    demo_set_layout(state, 0);
    demo_camera_follow(state, state->cursor_x, state->cursor_y);
    tac_battle_refresh_reach(battle, unit_index);
    state->mode = TAC_UI_MOVE_SELECT;
    printf("[battle] cancel-move unit=%d name=%s back=%d,%d\n", unit_index,
           unit_name(state, unit_index), ox, oy);
    fflush(stdout);
    demo_status(state, state->colors.muted, "%s returns to the start tile.",
                unit_name(state, unit_index));
}

/* ---- Update handlers ---- */

static void demo_update_free(demo_state *state, const tac_input *input)
{
    tac_battle *battle = state->battle;
    int index;

    if (input->move_x != 0 || input->move_y != 0) {
        demo_move_cursor(state, input->move_x, input->move_y);
    }
    if (tac_input_triggered(input, TAC_ACTION_DANGER)) {
        state->danger_on = state->danger_on ? 0u : 1u;
        printf("[ui] danger overlay %s\n", state->danger_on ? "on" : "off");
        fflush(stdout);
        demo_status(state, state->colors.warning, "Danger range %s.",
                    state->danger_on ? "shown" : "hidden");
    }
    if (tac_input_triggered(input, TAC_ACTION_MENU)) {
        state->mode = TAC_UI_MAP_MENU;
        state->map_command = (int8_t)TAC_MAP_CMD_RESUME;
        printf("[ui] map menu open turn=%u\n", (unsigned)battle->turn);
        fflush(stdout);
        demo_status(state, state->colors.text, "Map menu: Resume or End Turn.");
        return;
    }
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    index = tac_battle_unit_at(battle, state->cursor_x, state->cursor_y);
    if (index < 0) {
        printf("[ui] refused at=%u,%u reason=no-unit\n", (unsigned)state->cursor_x,
               (unsigned)state->cursor_y);
        fflush(stdout);
        demo_status(state, state->colors.warning, "No unit on this tile.");
        return;
    }
    if (battle->units[index].team != TAC_TEAM_PLAYER) {
        printf("[ui] refused unit=%d name=%s reason=enemy\n", index,
               unit_name(state, index));
        fflush(stdout);
        demo_status(state, state->colors.warning, "Enemy unit.");
        return;
    }
    if (battle->units[index].acted) {
        printf("[ui] refused unit=%d name=%s reason=acted\n", index,
               unit_name(state, index));
        fflush(stdout);
        demo_status(state, state->colors.warning, "%s has already acted.",
                    unit_name(state, index));
        return;
    }
    if (tac_battle_refresh_reach(battle, index) != TAC_BATTLE_ERR_NONE) {
        printf("[ui] ERROR: reach failed unit=%d\n", index);
        fflush(stdout);
        return;
    }
    state->active_unit = (int16_t)index;
    state->mode = TAC_UI_MOVE_SELECT;
    printf("[ui] select unit=%d name=%s at=%u,%u\n", index, unit_name(state, index),
           (unsigned)state->cursor_x, (unsigned)state->cursor_y);
    fflush(stdout);
    demo_status(state, state->colors.teal, "%s selected. Choose a destination.",
                unit_name(state, index));
}

static void demo_update_move(demo_state *state, const tac_input *input)
{
    tac_battle *battle = state->battle;
    tac_unit *unit;
    int index = (int)state->active_unit;
    int width = (int)battle->width;
    int tile;

    if (index < 0 || index >= (int)battle->unit_count) {
        state->mode = TAC_UI_FREE;
        return;
    }
    unit = &battle->units[index];
    if (input->move_x != 0 || input->move_y != 0) {
        demo_move_cursor(state, input->move_x, input->move_y);
    }
    if (tac_input_triggered(input, TAC_ACTION_CANCEL)) {
        tac_battle_invalidate_overlay(battle);
        state->active_unit = -1;
        state->mode = TAC_UI_FREE;
        printf("[ui] cancel move-select unit=%d\n", index);
        fflush(stdout);
        demo_status(state, state->colors.muted, "Selection cancelled.");
        return;
    }
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    tile = (int)state->cursor_y * width + (int)state->cursor_x;
    if (!battle->overlay_valid || battle->reach_unit != (uint8_t)index ||
        (battle->overlay[tile] & TAC_OVERLAY_DEST) == 0u) {
        printf("[ui] refused dest=%u,%u reason=not-destination\n",
               (unsigned)state->cursor_x, (unsigned)state->cursor_y);
        fflush(stdout);
        demo_status(state, state->colors.warning, "Cannot stop on that tile.");
        return;
    }
    {
        int from_x = unit->x;
        int from_y = unit->y;
        int dest_x = state->cursor_x;
        int dest_y = state->cursor_y;
        int cost = (int)battle->reach.dist[tile];
        int steps = tac_map_path(&battle->reach, (int)battle->width, (int)battle->height,
                                 from_x, from_y, dest_x, dest_y, battle->field,
                                 TAC_MAP_MAX_TILES);
        int err = tac_battle_move_unit(battle, index, dest_x, dest_y);

        if (err != TAC_BATTLE_ERR_NONE) {
            printf("[battle] ERROR: move failed unit=%d (%d)\n", index, err);
            fflush(stdout);
            demo_status(state, state->colors.warning, "Cannot move there.");
            return;
        }
        if (from_x == dest_x && from_y == dest_y) {
            printf("[battle] move unit=%d name=%s stays at=%d,%d\n", index,
                   unit_name(state, index), dest_x, dest_y);
        } else {
            printf("[battle] move unit=%d name=%s from=%d,%d to=%d,%d cost=%d steps=%d\n",
                   index, unit_name(state, index), from_x, from_y, dest_x, dest_y,
                   cost, steps - 1);
        }
        fflush(stdout);
        state->mode = TAC_UI_ACTION_MENU;
        state->command = (int8_t)tac_ui_first_enabled_command(battle, index);
        if (state->command < 0) {
            state->command = (int8_t)TAC_CMD_WAIT;
        }
        demo_status(state, state->colors.text, "%s: choose an action.",
                    unit_name(state, index));
    }
}

static void demo_update_action(demo_state *state, const tac_input *input)
{
    tac_battle *battle = state->battle;
    int index = (int)state->active_unit;

    if (index < 0 || index >= (int)battle->unit_count) {
        state->mode = TAC_UI_FREE;
        return;
    }
    if (input->move_y != 0) {
        int next = tac_ui_step_command(battle, index, state->command, input->move_y);

        if (next != state->command && next >= 0) {
            state->command = (int8_t)next;
            printf("[ui] highlight command=%s\n", tac_ui_command_label(next));
            fflush(stdout);
        }
    }
    if (tac_input_triggered(input, TAC_ACTION_CANCEL)) {
        demo_cancel_action_move(state, index);
        return;
    }
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    switch ((tac_command)state->command) {
    case TAC_CMD_ATTACK: {
        int targets[TAC_MAX_UNITS];
        int count = tac_battle_valid_targets(battle, index, targets, TAC_MAX_UNITS);

        if (count <= 0) {
            printf("[ui] refused command=attack reason=no-target\n");
            fflush(stdout);
            demo_status(state, state->colors.warning, "No target in range.");
            break;
        }
        state->mode = TAC_UI_TARGET_SELECT;
        demo_set_layout(state, 1);
        state->cursor_x = battle->units[targets[0]].x;
        state->cursor_y = battle->units[targets[0]].y;
        demo_camera_follow(state, state->cursor_x, state->cursor_y);
        printf("[ui] command=attack target-select targets=%d first=%u,%u layout=FORECAST\n",
               count, (unsigned)state->cursor_x, (unsigned)state->cursor_y);
        fflush(stdout);
        demo_status(state, state->colors.text, "Choose a target. Pulses mark targets.");
        break;
    }
    case TAC_CMD_ITEM: {
        int count = tac_ui_usable_item_count(battle, index);

        if (count <= 0) {
            printf("[ui] refused command=item reason=no-item\n");
            fflush(stdout);
            demo_status(state, state->colors.warning, "No usable item.");
            break;
        }
        state->mode = TAC_UI_ITEM_LIST;
        state->item_row = 0;
        printf("[ui] command=item item-list count=%d\n", count);
        fflush(stdout);
        demo_status(state, state->colors.text, "Choose an item to use.");
        break;
    }
    case TAC_CMD_WAIT: {
        int err = tac_battle_wait(battle, index);

        if (err != TAC_BATTLE_ERR_NONE) {
            printf("[battle] ERROR: wait failed unit=%d (%d)\n", index, err);
            fflush(stdout);
            break;
        }
        printf("[battle] wait unit=%d name=%s at=%u,%u\n", index, unit_name(state, index),
               (unsigned)battle->units[index].x, (unsigned)battle->units[index].y);
        fflush(stdout);
        demo_status(state, state->colors.muted, "%s waits.", unit_name(state, index));
        state->active_unit = -1;
        demo_set_layout(state, 0);
        state->mode = TAC_UI_FREE;
        if (battle->result != TAC_RESULT_ONGOING) {
            demo_show_result(state);
        }
        break;
    }
    case TAC_CMD_CANCEL:
        demo_cancel_action_move(state, index);
        break;
    default:
        break;
    }
}

static void demo_update_target(demo_state *state, const tac_input *input)
{
    tac_battle *battle = state->battle;
    int index = (int)state->active_unit;
    int target;

    if (index < 0 || index >= (int)battle->unit_count) {
        state->mode = TAC_UI_ACTION_MENU;
        return;
    }
    if (input->move_x != 0 || input->move_y != 0) {
        demo_move_cursor(state, input->move_x, input->move_y);
    }
    if (tac_input_triggered(input, TAC_ACTION_CANCEL)) {
        state->mode = TAC_UI_ACTION_MENU;
        demo_set_layout(state, 0);
        demo_camera_follow(state, state->cursor_x, state->cursor_y);
        printf("[ui] back action-menu unit=%d\n", index);
        fflush(stdout);
        demo_status(state, state->colors.text, "%s: choose an action.",
                    unit_name(state, index));
        return;
    }
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    target = tac_battle_unit_at(battle, state->cursor_x, state->cursor_y);
    if (target < 0 || !tac_battle_can_attack(battle, index, target)) {
        printf("[ui] refused target=%u,%u reason=invalid\n", (unsigned)state->cursor_x,
               (unsigned)state->cursor_y);
        fflush(stdout);
        demo_status(state, state->colors.warning, "Not a valid target.");
        return;
    }
    {
        tac_battle_event events[TAC_MAX_EVENTS];
        int count = 0;
        int err;
        uint8_t next;

        demo_set_layout(state, 0);
        state->cursor_x = battle->units[index].x;
        state->cursor_y = battle->units[index].y;
        demo_camera_follow(state, state->cursor_x, state->cursor_y);
        err = tac_combat_resolve(battle, index, target, events, TAC_MAX_EVENTS, &count);
        if (err != TAC_BATTLE_ERR_NONE) {
            printf("[combat] ERROR: resolve failed attacker=%d defender=%d (%d)\n", index,
                   target, err);
            fflush(stdout);
            demo_status(state, state->colors.warning, "The attack could not resolve.");
            state->mode = TAC_UI_ACTION_MENU;
            return;
        }
        printf("[ui] attack attacker=%d name=%s defender=%d name=%s\n", index,
               unit_name(state, index), target, unit_name(state, target));
        fflush(stdout);
        demo_log_events(state, events, count);
        demo_status_from_events(state, events, count);
        state->active_unit = -1;
        state->mode = TAC_UI_FREE;
        demo_fx_clear(state);
        demo_fx_from_events(state, events, count);
        next = battle->result != TAC_RESULT_ONGOING ? DEMO_NEXT_RESULT : DEMO_NEXT_FREE;
        demo_start_effects(state, next);
    }
}

static void demo_update_item(demo_state *state, const tac_input *input)
{
    tac_battle *battle = state->battle;
    int index = (int)state->active_unit;
    int count;

    if (index < 0 || index >= (int)battle->unit_count) {
        state->mode = TAC_UI_ACTION_MENU;
        return;
    }
    count = tac_ui_usable_item_count(battle, index);
    if (count <= 0) {
        state->mode = TAC_UI_ACTION_MENU;
        demo_status(state, state->colors.warning, "No usable item.");
        return;
    }
    if (state->item_row < 0 || state->item_row >= count) {
        state->item_row = 0;
    }
    if (input->move_y != 0) {
        state->item_row = (int8_t)((state->item_row + input->move_y + count) % count);
        printf("[ui] highlight item-row=%d inventory=%d\n", (int)state->item_row,
               tac_ui_inventory_for_item_row(battle, index, state->item_row));
        fflush(stdout);
    }
    if (tac_input_triggered(input, TAC_ACTION_CANCEL)) {
        state->mode = TAC_UI_ACTION_MENU;
        printf("[ui] back action-menu from item-list\n");
        fflush(stdout);
        demo_status(state, state->colors.text, "%s: choose an action.",
                    unit_name(state, index));
        return;
    }
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    {
        int inv = tac_ui_inventory_for_item_row(battle, index, state->item_row);
        tac_battle_event events[4];
        int event_count = 0;
        int err;
        uint8_t next;

        if (inv < 0) {
            demo_status(state, state->colors.warning, "No usable item.");
            return;
        }
        err = tac_battle_use_item(battle, index, inv, events, 4, &event_count);
        if (err != TAC_BATTLE_ERR_NONE) {
            printf("[battle] ERROR: item use failed unit=%d inv=%d (%d)\n", index, inv, err);
            fflush(stdout);
            demo_status(state, state->colors.warning, "The item could not be used.");
            return;
        }
        demo_log_events(state, events, event_count);
        demo_status(state, state->colors.hp_green, "%s uses %s. +%d HP.",
                    unit_name(state, index),
                    state->defs.items[events[0].item_def].name, (int)events[0].value);
        state->active_unit = -1;
        state->cursor_x = battle->units[index].x;
        state->cursor_y = battle->units[index].y;
        demo_set_layout(state, 0);
        demo_camera_follow(state, state->cursor_x, state->cursor_y);
        state->mode = TAC_UI_FREE;
        demo_fx_clear(state);
        demo_fx_add(state, DEMO_FX_FLOAT_HEAL, state->cursor_x, state->cursor_y,
                    events[0].value, 0u, 0u);
        next = battle->result != TAC_RESULT_ONGOING ? DEMO_NEXT_RESULT : DEMO_NEXT_FREE;
        demo_start_effects(state, next);
    }
}

static void demo_update_map_menu(demo_state *state, const tac_input *input)
{
    tac_battle *battle = state->battle;

    if (input->move_y != 0) {
        state->map_command = (int8_t)tac_ui_step_map_command(state->map_command,
                                                              input->move_y);
        printf("[ui] highlight map-command=%s\n",
               tac_ui_map_command_label(state->map_command));
        fflush(stdout);
    }
    if (tac_input_triggered(input, TAC_ACTION_CANCEL)) {
        state->mode = TAC_UI_FREE;
        printf("[ui] map menu resume\n");
        fflush(stdout);
        demo_status(state, state->colors.muted, "Map menu closed.");
        return;
    }
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    if (state->map_command == TAC_MAP_CMD_RESUME) {
        state->mode = TAC_UI_FREE;
        printf("[ui] map menu resume\n");
        fflush(stdout);
        demo_status(state, state->colors.muted, "Map menu closed.");
        return;
    }
    {
        tac_battle_event events[4];
        int event_count = 0;
        int err = tac_battle_end_player_phase(battle, events, 4, &event_count);

        if (err != TAC_BATTLE_ERR_NONE) {
            printf("[battle] ERROR: end turn failed (%d)\n", err);
            fflush(stdout);
            return;
        }
        printf("[ui] command=end-turn\n");
        demo_log_events(state, events, event_count);
        if (battle->result != TAC_RESULT_ONGOING) {
            demo_show_result(state);
            return;
        }
        state->mode = TAC_UI_FREE;
        state->active_unit = -1;
        demo_status(state, state->colors.enemy, "Enemy Phase - Turn %u.",
                    (unsigned)battle->turn);
        printf("[phase] enemy phase turn=%u banner\n", (unsigned)battle->turn);
        fflush(stdout);
        snprintf(state->banner_title, sizeof(state->banner_title), "ENEMY PHASE");
        snprintf(state->banner_sub, sizeof(state->banner_sub), "TURN %u",
                 (unsigned)battle->turn);
        state->anim = DEMO_ANIM_BANNER;
        state->anim_next = DEMO_NEXT_ENEMY_START;
        state->anim_start_ms = state->time_ms;
        state->anim_dur_ms = DEMO_BANNER_MS;
    }
}

static void demo_update_result(demo_state *state, const tac_input *input)
{
    if (!tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        return;
    }
    printf("[ui] new battle\n");
    fflush(stdout);
    demo_start_battle(state, DEMO_SEED);
}

static void demo_update_anim(demo_state *state)
{
    uint32_t elapsed = state->time_ms - state->anim_start_ms;

    switch ((demo_anim_kind)state->anim) {
    case DEMO_ANIM_BANNER:
        if (elapsed >= state->anim_dur_ms) {
            demo_finish_next(state, state->anim_next);
        }
        break;
    case DEMO_ANIM_MOVE:
        if (elapsed >= state->anim_dur_ms) {
            if (state->fx_count > 0u) {
                if (state->plan.attacked && state->plan.target < state->battle->unit_count) {
                    const tac_unit *target = &state->battle->units[state->plan.target];

                    demo_camera_follow(state, target->x, target->y);
                }
                state->anim = DEMO_ANIM_EFFECTS;
                state->anim_start_ms = state->time_ms;
                state->anim_dur_ms = demo_fx_total_ms(state);
            } else {
                state->anim = DEMO_ANIM_PAUSE;
                state->anim_start_ms = state->time_ms;
                state->anim_dur_ms = DEMO_PAUSE_MS;
            }
        }
        break;
    case DEMO_ANIM_EFFECTS:
        if (elapsed >= state->anim_dur_ms) {
            demo_finish_next(state, state->anim_next);
        }
        break;
    case DEMO_ANIM_PAUSE:
        if (elapsed >= state->anim_dur_ms) {
            demo_finish_next(state, state->anim_next);
        }
        break;
    default:
        state->anim = DEMO_ANIM_NONE;
        break;
    }
}

static void demo_update(void *user, const tac_input *input, uint32_t tick_ms)
{
    demo_state *state = (demo_state *)user;

    state->time_ms = tick_ms;
    if (state->anim != DEMO_ANIM_NONE) {
        demo_update_anim(state);
        return;
    }
    switch ((tac_ui_mode)state->mode) {
    case TAC_UI_FREE:
        demo_update_free(state, input);
        break;
    case TAC_UI_MOVE_SELECT:
        demo_update_move(state, input);
        break;
    case TAC_UI_ACTION_MENU:
        demo_update_action(state, input);
        break;
    case TAC_UI_TARGET_SELECT:
        demo_update_target(state, input);
        break;
    case TAC_UI_ITEM_LIST:
        demo_update_item(state, input);
        break;
    case TAC_UI_MAP_MENU:
        demo_update_map_menu(state, input);
        break;
    case TAC_UI_RESULT:
        demo_update_result(state, input);
        break;
    default:
        break;
    }
}

/* ---- Drawing ---- */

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

static void demo_text_center(const demo_state *state, int center_x, int y,
                             const char *text, uint16_t color)
{
    int width = tac_gfx_text_width(&state->font, text);

    demo_text(state, center_x - width / 2, y, text, color);
}

static void demo_visible_tiles(const demo_state *state, int *first_tx, int *first_ty,
                               int *end_tx, int *end_ty)
{
    int cam_x = (int)state->camera.x;
    int cam_y = (int)state->camera.y;
    int ftx = cam_x / DEMO_TILE;
    int fty = cam_y / DEMO_TILE;
    int etx = (cam_x + state->layout.map.w + DEMO_TILE - 1) / DEMO_TILE;
    int ety = (cam_y + state->layout.map.h + DEMO_TILE - 1) / DEMO_TILE;

    if (ftx < 0) {
        ftx = 0;
    }
    if (fty < 0) {
        fty = 0;
    }
    if (etx > DEMO_MAP_W) {
        etx = DEMO_MAP_W;
    }
    if (ety > DEMO_MAP_H) {
        ety = DEMO_MAP_H;
    }
    *first_tx = ftx;
    *first_ty = fty;
    *end_tx = etx;
    *end_ty = ety;
}

static void demo_draw_tilemap(const demo_state *state)
{
    tac_sprite sprites[DEMO_MAP_W * DEMO_MAP_H];
    const tac_battle *battle = state->battle;
    int count = 0;
    int cam_x = (int)state->camera.x;
    int cam_y = (int)state->camera.y;
    int first_tx;
    int first_ty;
    int end_tx;
    int end_ty;
    int tx;
    int ty;

    demo_visible_tiles(state, &first_tx, &first_ty, &end_tx, &end_ty);
    for (ty = first_ty; ty < end_ty; ty++) {
        for (tx = first_tx; tx < end_tx; tx++) {
            int tile_index = tac_battle_tile_index(battle, tx, ty);
            tac_sprite *sprite;

            if (tile_index < 0 || count >= (int)(sizeof(sprites) / sizeof(sprites[0]))) {
                continue;
            }
            sprite = &sprites[count++];
            sprite->src_x = (int16_t)((tile_index % DEMO_TILESET_COLUMNS) * DEMO_TILE);
            sprite->src_y = (int16_t)((tile_index / DEMO_TILESET_COLUMNS) * DEMO_TILE);
            sprite->w = (int16_t)DEMO_TILE;
            sprite->h = (int16_t)DEMO_TILE;
            sprite->dst_x = (int16_t)(tx * DEMO_TILE - cam_x);
            sprite->dst_y = (int16_t)(ty * DEMO_TILE - cam_y);
        }
    }
    tac_gfx_draw_sprites(state->tileset, sprites, count, state->colors.white);
}

static void demo_draw_brackets(const demo_state *state, int tile_x, int tile_y,
                               uint16_t color)
{
    int left = tile_x * DEMO_TILE - (int)state->camera.x;
    int top = tile_y * DEMO_TILE - (int)state->camera.y;

    tac_gfx_draw_rect(left, top, 5, 2, color);
    tac_gfx_draw_rect(left, top, 2, 5, color);
    tac_gfx_draw_rect(left + DEMO_TILE - 5, top, 5, 2, color);
    tac_gfx_draw_rect(left + DEMO_TILE - 2, top, 2, 5, color);
    tac_gfx_draw_rect(left, top + DEMO_TILE - 2, 5, 2, color);
    tac_gfx_draw_rect(left, top + DEMO_TILE - 5, 2, 5, color);
    tac_gfx_draw_rect(left + DEMO_TILE - 5, top + DEMO_TILE - 2, 5, 2, color);
    tac_gfx_draw_rect(left + DEMO_TILE - 2, top + DEMO_TILE - 5, 2, 5, color);
}

static void demo_draw_overlays(demo_state *state)
{
    tac_battle *battle = state->battle;
    const demo_colors *c = &state->colors;
    int cam_x = (int)state->camera.x;
    int cam_y = (int)state->camera.y;
    int first_tx;
    int first_ty;
    int end_tx;
    int end_ty;
    int tx;
    int ty;

    demo_visible_tiles(state, &first_tx, &first_ty, &end_tx, &end_ty);

    if (state->mode == TAC_UI_MOVE_SELECT && state->active_unit >= 0 &&
        battle->overlay_valid && battle->reach_unit == (uint8_t)state->active_unit) {
        for (ty = first_ty; ty < end_ty; ty++) {
            for (tx = first_tx; tx < end_tx; tx++) {
                int tile = ty * (int)battle->width + tx;
                uint8_t flags = battle->overlay[tile];
                int sx = tx * DEMO_TILE - cam_x;
                int sy = ty * DEMO_TILE - cam_y;

                if ((flags & TAC_OVERLAY_MOVE) != 0u) {
                    tac_gfx_draw_rect(sx, sy, DEMO_TILE, DEMO_TILE, c->overlay_move);
                } else if ((flags & TAC_OVERLAY_THREAT) != 0u) {
                    tac_gfx_draw_rect(sx, sy, DEMO_TILE, DEMO_TILE, c->overlay_threat);
                }
                if ((flags & TAC_OVERLAY_DEST) != 0u) {
                    tac_gfx_draw_rect(sx, sy, DEMO_TILE, 1, c->overlay_move_edge);
                    tac_gfx_draw_rect(sx, sy + DEMO_TILE - 1, DEMO_TILE, 1,
                                      c->overlay_move_edge);
                    tac_gfx_draw_rect(sx, sy, 1, DEMO_TILE, c->overlay_move_edge);
                    tac_gfx_draw_rect(sx + DEMO_TILE - 1, sy, 1, DEMO_TILE,
                                      c->overlay_move_edge);
                }
            }
        }
    }
    if (state->danger_on && state->mode == TAC_UI_FREE) {
        int i;
        int count = (int)battle->width * (int)battle->height;

        memset(battle->scratch, 0, (size_t)count);
        for (i = 0; i < (int)battle->unit_count; i++) {
            const tac_unit *unit = &battle->units[i];
            const tac_weapon_def *weapon;

            if (!unit->alive || unit->team != TAC_TEAM_ENEMY) {
                continue;
            }
            weapon = tac_unit_weapon_def(battle->defs, unit);
            if (weapon == NULL) {
                continue;
            }
            tac_map_attack_tiles((int)battle->width, (int)battle->height, unit->x, unit->y,
                                 weapon->min_range, weapon->max_range, battle->scratch);
        }
        for (ty = first_ty; ty < end_ty; ty++) {
            for (tx = first_tx; tx < end_tx; tx++) {
                if (battle->scratch[ty * (int)battle->width + tx] != 0u) {
                    int sx = tx * DEMO_TILE - cam_x;
                    int sy = ty * DEMO_TILE - cam_y;

                    tac_gfx_draw_rect(sx, sy, DEMO_TILE, DEMO_TILE, c->danger);
                    tac_gfx_draw_rect(sx, sy, DEMO_TILE, 1, c->danger_edge);
                }
            }
        }
    }
}

static void demo_draw_path(demo_state *state)
{
    tac_battle *battle = state->battle;
    const tac_unit *unit;
    int steps;
    int i;
    int width = (int)battle->width;

    if (state->mode != TAC_UI_MOVE_SELECT || state->active_unit < 0 ||
        !battle->overlay_valid || battle->reach_unit != (uint8_t)state->active_unit) {
        return;
    }
    if ((battle->overlay[(int)state->cursor_y * width + (int)state->cursor_x] &
         TAC_OVERLAY_DEST) == 0u) {
        return;
    }
    unit = &battle->units[state->active_unit];
    steps = tac_map_path(&battle->reach, width, (int)battle->height, unit->x, unit->y,
                         state->cursor_x, state->cursor_y, battle->field,
                         TAC_MAP_MAX_TILES);
    if (steps <= 0) {
        return;
    }
    for (i = 1; i < steps; i++) {
        int tx = (int)(battle->field[i] % (uint16_t)width);
        int ty = (int)(battle->field[i] / (uint16_t)width);
        int cx = tx * DEMO_TILE - (int)state->camera.x + DEMO_TILE / 2 - 2;
        int cy = ty * DEMO_TILE - (int)state->camera.y + DEMO_TILE / 2 - 2;

        tac_gfx_draw_rect(cx, cy, 4, 4, state->colors.gold_bright);
        tac_gfx_draw_rect(cx + 1, cy + 1, 2, 2, state->colors.white);
    }
}

static void demo_unit_draw_pos(const demo_state *state, int index, int *out_x, int *out_y)
{
    const tac_unit *unit = &state->battle->units[index];
    int tx = unit->x;
    int ty = unit->y;

    if (state->anim == DEMO_ANIM_MOVE && index == (int)state->plan.unit_index &&
        state->plan.path_len >= 2u) {
        uint32_t elapsed = state->time_ms - state->anim_start_ms;
        int steps = (int)state->plan.path_len - 1;
        int seg = (int)(elapsed / DEMO_MOVE_STEP_MS);
        int frac;
        int fx0;
        int fy0;
        int fx1;
        int fy1;

        if (seg >= steps) {
            seg = steps - 1;
        }
        frac = (int)(elapsed - (uint32_t)seg * DEMO_MOVE_STEP_MS);
        if (frac > (int)DEMO_MOVE_STEP_MS) {
            frac = (int)DEMO_MOVE_STEP_MS;
        }
        fx0 = (int)state->plan.path_x[seg] * DEMO_TILE;
        fy0 = (int)state->plan.path_y[seg] * DEMO_TILE;
        fx1 = (int)state->plan.path_x[seg + 1] * DEMO_TILE;
        fy1 = (int)state->plan.path_y[seg + 1] * DEMO_TILE;
        *out_x = fx0 + ((fx1 - fx0) * frac) / (int)DEMO_MOVE_STEP_MS;
        *out_y = fy0 + ((fy1 - fy0) * frac) / (int)DEMO_MOVE_STEP_MS;
        return;
    }
    *out_x = tx * DEMO_TILE;
    *out_y = ty * DEMO_TILE;
}

static void demo_draw_units(const demo_state *state)
{
    const tac_battle *battle = state->battle;
    int order[TAC_MAX_UNITS];
    int count = 0;
    int cam_x = (int)state->camera.x;
    int cam_y = (int)state->camera.y;
    int i;
    int j;

    for (i = 0; i < (int)battle->unit_count; i++) {
        if (battle->units[i].alive) {
            order[count++] = i;
        }
    }
    for (i = 1; i < count; i++) {
        int key = order[i];

        j = i - 1;
        while (j >= 0 && battle->units[order[j]].y > battle->units[key].y) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }

    for (i = 0; i < count; i++) {
        int index = order[i];
        const tac_unit *unit = &battle->units[index];
        int px;
        int py;
        int dst_x;
        int dst_y;
        unsigned int frame;
        uint16_t tint = unit->acted ? tac_gfx_color(120, 124, 136, 255)
                                    : state->colors.white;

        demo_unit_draw_pos(state, index, &px, &py);
        dst_x = px - cam_x + DEMO_TILE / 2 - DEMO_UNIT_ORIGIN_X;
        dst_y = py - cam_y + DEMO_TILE - DEMO_UNIT_ORIGIN_Y;
        if (dst_x + DEMO_UNIT_FRAME <= -cam_x || dst_x >= state->layout.map.w - cam_x ||
            dst_y + DEMO_UNIT_FRAME <= -cam_y || dst_y >= state->layout.map.h - cam_y) {
            continue;
        }
        frame = ((state->time_ms / 450u) + (unsigned int)index) & 1u;
        tac_gfx_draw_sprite(state->unit_tex[unit->sprite_id],
                            (int)(frame * DEMO_UNIT_FRAME), 0, DEMO_UNIT_FRAME,
                            DEMO_UNIT_FRAME, dst_x, dst_y, tint);
    }
}

static void demo_draw_markers(const demo_state *state)
{
    const tac_battle *battle = state->battle;
    const demo_colors *c = &state->colors;
    int index;

    if (state->active_unit >= 0 && state->active_unit < (int)battle->unit_count &&
        battle->units[state->active_unit].alive) {
        const tac_unit *unit = &battle->units[state->active_unit];

        demo_draw_brackets(state, unit->x, unit->y, c->teal);
        if (state->mode == TAC_UI_MOVE_SELECT) {
            demo_draw_brackets(state, state->cursor_x, state->cursor_y,
                               (battle->overlay_valid &&
                                battle->reach_unit == (uint8_t)state->active_unit &&
                                (battle->overlay[(int)state->cursor_y * (int)battle->width +
                                                 (int)state->cursor_x] &
                                 TAC_OVERLAY_DEST) != 0u)
                                   ? c->gold_bright
                                   : c->warning);
        }
    }
    if (state->mode == TAC_UI_TARGET_SELECT && state->active_unit >= 0 &&
        state->active_unit < (int)battle->unit_count) {
        uint16_t pulse = ((state->time_ms / 180u) & 1u) ? c->white : c->gold_bright;

        for (index = 0; index < (int)battle->unit_count; index++) {
            if (battle->units[index].alive &&
                tac_battle_can_attack(battle, state->active_unit, index)) {
                demo_draw_brackets(state, battle->units[index].x, battle->units[index].y,
                                   pulse);
            }
        }
    }
}

static void demo_draw_cursor(const demo_state *state)
{
    int dst_x = (int)state->cursor_x * DEMO_TILE - (int)state->camera.x;
    int dst_y = (int)state->cursor_y * DEMO_TILE - (int)state->camera.y;
    int frame = (int)((state->time_ms / 260u) & 1u);

    if (state->anim != DEMO_ANIM_NONE) {
        return;
    }
    if (state->mode == TAC_UI_ACTION_MENU || state->mode == TAC_UI_ITEM_LIST ||
        state->mode == TAC_UI_RESULT) {
        return;
    }
    tac_gfx_draw_sprite(state->cursor, frame * DEMO_TILE, 0, DEMO_TILE, DEMO_TILE,
                        dst_x, dst_y, state->colors.white);
}

static void demo_draw_effects(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    uint32_t elapsed_all;
    int i;

    if (state->anim != DEMO_ANIM_EFFECTS) {
        return;
    }
    elapsed_all = state->time_ms - state->anim_start_ms;
    for (i = 0; i < (int)state->fx_count; i++) {
        const demo_fx *fx = &state->fx[i];
        uint32_t elapsed;
        int sx;
        int sy;

        if (elapsed_all < (uint32_t)fx->delay_ms) {
            continue;
        }
        elapsed = elapsed_all - (uint32_t)fx->delay_ms;
        sx = (int)fx->x * DEMO_TILE - (int)state->camera.x;
        sy = (int)fx->y * DEMO_TILE - (int)state->camera.y;
        if (fx->kind == DEMO_FX_FLASH) {
            if (elapsed < DEMO_FLASH_MS) {
                tac_gfx_draw_rect(sx, sy, DEMO_TILE, DEMO_TILE, c->flash);
            }
        } else if (elapsed < DEMO_FLOAT_MS) {
            char text[24];
            uint16_t color = c->float_damage;
            int rise = (int)((elapsed * 10u) / DEMO_FLOAT_MS);
            int width;

            switch ((demo_fx_kind)fx->kind) {
            case DEMO_FX_FLOAT_DAMAGE:
                snprintf(text, sizeof(text), fx->crit ? "-%d!" : "-%d", (int)fx->value);
                color = fx->crit ? c->gold_bright : c->float_damage;
                break;
            case DEMO_FX_FLOAT_MISS:
                snprintf(text, sizeof(text), "MISS");
                color = c->float_miss;
                break;
            case DEMO_FX_FLOAT_HEAL:
                snprintf(text, sizeof(text), "+%d", (int)fx->value);
                color = c->hp_green;
                break;
            case DEMO_FX_FLOAT_LEVEL:
                snprintf(text, sizeof(text), "LEVEL UP");
                color = c->teal;
                break;
            case DEMO_FX_FLOAT_BREAK:
                snprintf(text, sizeof(text), "BROKEN");
                color = c->warning;
                break;
            default:
                text[0] = '\0';
                break;
            }
            if (text[0] != '\0') {
                width = tac_gfx_text_width(&state->font, text);
                tac_gfx_draw_text(&state->font, sx + DEMO_TILE / 2 - width / 2,
                                  sy - 6 - rise, text, tac_gfx_color(10, 12, 18, 255));
                tac_gfx_draw_text(&state->font, sx + DEMO_TILE / 2 - width / 2,
                                  sy - 7 - rise, text, color);
            }
        }
    }
}

/* ---- Panel drawing ---- */

static void demo_panel_header(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_rect *panel = &state->layout.panel;

    tac_gfx_draw_rect(panel->x, panel->y, panel->w, panel->h, c->panel_bg);
    tac_gfx_draw_rect(panel->x, panel->y, panel->w, 34, c->panel_top);
    tac_gfx_draw_rect(panel->x, 33, panel->w, 1, c->gold);
    demo_text(state, panel->x + 8, 6, "TACTICA", c->gold_bright);
    demo_text(state, panel->x + 8, 17, "THE HOLLOW WATCH", c->muted);
}

static void demo_panel_bottom(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_rect *panel = &state->layout.panel;
    char line[32];

    tac_gfx_draw_rect(panel->x, 248, panel->w, 24, c->panel_bottom);
    tac_gfx_draw_rect(panel->x, 248, panel->w, 1, c->border);
    snprintf(line, sizeof(line), "CAM %02d,%02d", (int)state->camera.x,
             (int)state->camera.y);
    demo_text(state, panel->x + 8, 256, line, c->muted);
    demo_text_right(state, panel->x + panel->w - 8, 256, "MAP 24x16", c->muted);
}

static void demo_panel_turn_line(const demo_state *state, int y)
{
    const tac_battle *battle = state->battle;
    char line[40];

    snprintf(line, sizeof(line), "TURN %u  %s PHASE", (unsigned)battle->turn,
             battle->phase == TAC_PHASE_PLAYER ? "PLAYER" : "ENEMY");
    demo_text(state, state->layout.panel.x + 8, y, line, state->colors.text);
}

static void demo_draw_unit_card(const demo_state *state, int index, int y)
{
    const demo_colors *c = &state->colors;
    const tac_battle *battle = state->battle;
    const tac_unit *unit = &battle->units[index];
    const tac_class_def *cls = &state->defs.classes[unit->class_index];
    const tac_rect *panel = &state->layout.panel;
    const tac_terrain_def *terrain =
        tac_battle_terrain(battle, state->cursor_x, state->cursor_y);
    int left = panel->x + 8;
    int bar_w = panel->w - 24;
    int filled;
    int weapon_index;
    char line[48];

    demo_text(state, left, y, unit_name(state, index), c->text);
    snprintf(line, sizeof(line), "%s  Lv%u", cls->name, (unsigned)unit->level);
    demo_text(state, left, y + 10, line, c->muted);
    demo_text(state, left, y + 20,
              unit->team == TAC_TEAM_PLAYER ? "TEAM  PLAYER" : "TEAM  ENEMY",
              ownership_color(state, unit->team));
    snprintf(line, sizeof(line), "HP %d/%d  XP %u", (int)unit->hp,
             (int)unit->stats[TAC_STAT_HP], (unsigned)unit->xp);
    demo_text(state, left, y + 31, line, c->hp_green);
    tac_gfx_draw_rect(left, y + 42, bar_w, 6, c->hp_bg);
    filled = unit->stats[TAC_STAT_HP] > 0
                 ? (bar_w * (int)unit->hp) / (int)unit->stats[TAC_STAT_HP]
                 : 0;
    if (filled > bar_w) {
        filled = bar_w;
    }
    if (filled > 0) {
        tac_gfx_draw_rect(left, y + 42, filled, 6, c->hp_green);
    }
    snprintf(line, sizeof(line), "STR %02d  DEF %02d", (int)unit->stats[TAC_STAT_STRENGTH],
             (int)unit->stats[TAC_STAT_DEFENSE]);
    demo_text(state, left, y + 53, line, c->text);
    snprintf(line, sizeof(line), "MAG %02d  RES %02d", (int)unit->stats[TAC_STAT_MAGIC],
             (int)unit->stats[TAC_STAT_RESISTANCE]);
    demo_text(state, left, y + 63, line, c->text);
    snprintf(line, sizeof(line), "SKL %02d  SPD %02d", (int)unit->stats[TAC_STAT_SKILL],
             (int)unit->stats[TAC_STAT_SPEED]);
    demo_text(state, left, y + 73, line, c->text);
    snprintf(line, sizeof(line), "LCK %02d  MOV %02d", (int)unit->stats[TAC_STAT_LUCK],
             (int)unit->stats[TAC_STAT_MOVEMENT]);
    demo_text(state, left, y + 83, line, c->text);

    weapon_index = tac_unit_equipped_weapon_index(battle->defs, unit);
    if (weapon_index >= 0) {
        const tac_weapon_def *weapon = &state->defs.weapons[unit->inv_def[weapon_index]];

        demo_text(state, left, y + 96, weapon->name, c->text);
        snprintf(line, sizeof(line), "Uses %u/%u  Rng %u-%u",
                 (unsigned)unit->inv_uses[weapon_index], (unsigned)weapon->uses,
                 (unsigned)weapon->min_range, (unsigned)weapon->max_range);
        demo_text(state, left, y + 106, line, c->muted);
    } else {
        demo_text(state, left, y + 96, "Unarmed", c->muted);
    }
    if (terrain != NULL) {
        snprintf(line, sizeof(line), "%s  Def +%u", terrain->name,
                 (unsigned)terrain->defense_bonus);
        demo_text(state, left, y + 118, line, c->muted);
    }
    demo_text(state, left, y + 130, unit->acted ? "ACTED" : "READY",
              unit->acted ? c->warning : c->teal);
}

static char terrain_cost_char(uint8_t cost)
{
    return cost == 0u ? '-' : (char)('0' + cost);
}

static void demo_draw_terrain_card(const demo_state *state, int y)
{
    const demo_colors *c = &state->colors;
    const tac_terrain_def *terrain =
        tac_battle_terrain(state->battle, state->cursor_x, state->cursor_y);
    const tac_rect *panel = &state->layout.panel;
    int left = panel->x + 8;
    int move_type = TAC_MOVE_FOOT;
    char line[48];
    char costs[16];

    if (terrain == NULL) {
        demo_text(state, left, y, "Unknown terrain", c->muted);
        return;
    }
    if (state->mode == TAC_UI_MOVE_SELECT && state->active_unit >= 0) {
        move_type = state->defs.classes[state->battle->units[state->active_unit].class_index]
                        .movement_type;
    }
    demo_text(state, left, y, terrain->name, c->text);
    snprintf(line, sizeof(line), "Def +%u  Res +%u", (unsigned)terrain->defense_bonus,
             (unsigned)terrain->resistance_bonus);
    demo_text(state, left, y + 12, line, c->muted);
    snprintf(costs, sizeof(costs), "%c %c %c %c",
             terrain_cost_char(terrain->move_costs[0]),
             terrain_cost_char(terrain->move_costs[1]),
             terrain_cost_char(terrain->move_costs[2]),
             terrain_cost_char(terrain->move_costs[3]));
    snprintf(line, sizeof(line), "Cost F%c H%c C%c Y%c",
             terrain_cost_char(terrain->move_costs[0]),
             terrain_cost_char(terrain->move_costs[1]),
             terrain_cost_char(terrain->move_costs[2]),
             terrain_cost_char(terrain->move_costs[3]));
    demo_text(state, left, y + 26, line, c->text);
    if (terrain->move_costs[move_type] == 0u) {
        demo_text(state, left, y + 38, "Impassable here", c->warning);
    } else {
        snprintf(line, sizeof(line), "Move cost here: %u",
                 (unsigned)terrain->move_costs[move_type]);
        demo_text(state, left, y + 38, line, c->teal);
    }
    demo_text(state, left, y + 54, terrain->note, c->muted);
    (void)costs;
}

static void demo_draw_panel_field(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_battle *battle = state->battle;
    const tac_rect *panel = &state->layout.panel;
    int left = panel->x + 8;
    int hover = tac_battle_unit_at(battle, state->cursor_x, state->cursor_y);
    char line[48];

    demo_panel_header(state);
    demo_panel_turn_line(state, 42);
    if (state->mode == TAC_UI_MOVE_SELECT && state->active_unit >= 0) {
        snprintf(line, sizeof(line), "MOVING %.16s", unit_name(state, state->active_unit));
        demo_text(state, left, 54, line, c->teal);
    } else {
        demo_text(state, left, 54, "CURSOR", c->muted);
        demo_text(state, left, 64, "Free move", c->text);
    }
    tac_gfx_draw_rect(left, 77, panel->w - 16, 1, c->border);
    snprintf(line, sizeof(line), "TILE %02u,%02u", (unsigned)state->cursor_x,
             (unsigned)state->cursor_y);
    demo_text(state, left, 84, line, c->gold);

    if (state->mode == TAC_UI_MOVE_SELECT) {
        demo_draw_terrain_card(state, 98);
        tac_gfx_draw_rect(left, 170, 8, 8, c->overlay_move);
        tac_gfx_draw_rect(left, 170, 8, 1, c->overlay_move_edge);
        demo_text(state, left + 12, 170, "Move range", c->muted);
        tac_gfx_draw_rect(left, 183, 8, 8, c->overlay_threat);
        demo_text(state, left + 12, 183, "Attack threat", c->muted);
        demo_text(state, left, 202, "CROSS  Confirm tile", c->text);
        demo_text(state, left, 213, "CIRCLE  Back", c->text);
    } else if (hover >= 0) {
        demo_draw_unit_card(state, hover, 96);
        if (state->danger_on) {
            demo_text(state, left, 236, "Danger range ON", c->warning);
        }
    } else {
        demo_draw_terrain_card(state, 98);
        if (state->danger_on) {
            demo_text(state, left, 236, "Danger range ON", c->warning);
        }
    }
    demo_panel_bottom(state);
}

static void demo_draw_panel_action(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_battle *battle = state->battle;
    const tac_rect *panel = &state->layout.panel;
    const tac_unit *unit = &battle->units[state->active_unit];
    int left = panel->x + 8;
    int weapon_index = tac_unit_equipped_weapon_index(battle->defs, unit);
    static const char *const DESCRIPTIONS[TAC_CMD_COUNT] = {
        "Attack a target in range", "Use a healing item", "End this unit's action.",
        "Undo the move."
    };
    char line[48];
    int command;

    demo_panel_header(state);
    demo_panel_turn_line(state, 42);
    snprintf(line, sizeof(line), "%.13s  HP %d/%d", unit_name(state, state->active_unit),
             (int)unit->hp, (int)unit->stats[TAC_STAT_HP]);
    demo_text(state, left, 54, line, c->text);
    if (weapon_index >= 0) {
        snprintf(line, sizeof(line), "%.18s x%u",
                 state->defs.weapons[unit->inv_def[weapon_index]].name,
                 (unsigned)unit->inv_uses[weapon_index]);
        demo_text(state, left, 66, line, c->muted);
    } else {
        demo_text(state, left, 66, "Unarmed", c->muted);
    }
    tac_gfx_draw_rect(left, 82, panel->w - 16, 1, c->border);
    demo_text(state, left, 94, "ACTIONS", c->muted);

    for (command = 0; command < TAC_CMD_COUNT; command++) {
        int row_y = 112 + command * 17;
        int enabled = tac_ui_command_enabled(battle, state->active_unit, command);
        uint16_t color = enabled ? c->text : c->disabled;

        if (command == state->command) {
            tac_gfx_draw_rect(panel->x + 4, row_y - 3, panel->w - 8, 14, c->row_hi);
            tac_gfx_draw_rect(panel->x + 4, row_y - 3, 2, 14, c->gold_bright);
            color = enabled ? c->gold_bright : c->disabled;
        }
        snprintf(line, sizeof(line), "%s%s", command == state->command ? "> " : "  ",
                 tac_ui_command_label(command));
        demo_text(state, left, row_y, line, color);
    }
    tac_gfx_draw_rect(left, 186, panel->w - 16, 1, c->border);
    demo_text(state, left, 193, DESCRIPTIONS[state->command], c->muted);
    if (!tac_ui_command_enabled(battle, state->active_unit, state->command)) {
        demo_text(state, left, 206, "Unavailable now.", c->warning);
    }
    demo_panel_bottom(state);
}

static void demo_draw_panel_items(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_battle *battle = state->battle;
    const tac_rect *panel = &state->layout.panel;
    const tac_unit *unit = &battle->units[state->active_unit];
    int left = panel->x + 8;
    int count = tac_ui_usable_item_count(battle, state->active_unit);
    char line[48];
    int row;

    demo_panel_header(state);
    demo_panel_turn_line(state, 42);
    snprintf(line, sizeof(line), "%.13s  HP %d/%d", unit_name(state, state->active_unit),
             (int)unit->hp, (int)unit->stats[TAC_STAT_HP]);
    demo_text(state, left, 54, line, c->hp_green);
    tac_gfx_draw_rect(left, 76, panel->w - 16, 1, c->border);
    demo_text(state, left, 90, "ITEMS", c->muted);

    for (row = 0; row < count && row < TAC_MAX_INVENTORY; row++) {
        int inv = tac_ui_inventory_for_item_row(battle, state->active_unit, row);
        const tac_item_def *item = tac_inventory_item_def(battle->defs, unit, inv);
        int row_y = 110 + row * 17;

        if (item == NULL) {
            continue;
        }
        if (row == state->item_row) {
            tac_gfx_draw_rect(panel->x + 4, row_y - 3, panel->w - 8, 14, c->row_hi);
            tac_gfx_draw_rect(panel->x + 4, row_y - 3, 2, 14, c->gold_bright);
        }
        snprintf(line, sizeof(line), "%s%.15s x%u", row == state->item_row ? "> " : "  ",
                 item->name, (unsigned)unit->inv_uses[inv]);
        demo_text(state, left, row_y, line,
                  row == state->item_row ? c->gold_bright : c->text);
    }
    {
        int inv = tac_ui_inventory_for_item_row(battle, state->active_unit, state->item_row);
        const tac_item_def *item = tac_inventory_item_def(battle->defs, unit, inv);

        if (item != NULL) {
            tac_gfx_draw_rect(left, 162, panel->w - 16, 1, c->border);
            demo_text(state, left, 170, item->name, c->text);
            snprintf(line, sizeof(line), "Heals up to %d HP.", (int)item->heal_amount);
            demo_text(state, left, 182, line, c->muted);
            snprintf(line, sizeof(line), "Uses left: %u",
                     inv >= 0 ? (unsigned)unit->inv_uses[inv] : 0u);
            demo_text(state, left, 194, line, c->muted);
        }
    }
    demo_panel_bottom(state);
}

static void demo_draw_panel_map_menu(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_rect *panel = &state->layout.panel;
    int left = panel->x + 8;
    int command;
    static const char *const DESCRIPTIONS[TAC_MAP_CMD_COUNT] = {
        "Close the menu.", "End the player phase."
    };
    char line[48];

    demo_panel_header(state);
    demo_panel_turn_line(state, 42);
    demo_text(state, left, 54, "Units act in any order.", c->muted);
    tac_gfx_draw_rect(left, 76, panel->w - 16, 1, c->border);
    demo_text(state, left, 90, "MENU", c->muted);
    for (command = 0; command < TAC_MAP_CMD_COUNT; command++) {
        int row_y = 110 + command * 17;

        if (command == state->map_command) {
            tac_gfx_draw_rect(panel->x + 4, row_y - 3, panel->w - 8, 14, c->row_hi);
            tac_gfx_draw_rect(panel->x + 4, row_y - 3, 2, 14, c->gold_bright);
        }
        snprintf(line, sizeof(line), "%s%s", command == state->map_command ? "> " : "  ",
                 tac_ui_map_command_label(command));
        demo_text(state, left, row_y, line,
                  command == state->map_command ? c->gold_bright : c->text);
    }
    tac_gfx_draw_rect(left, 150, panel->w - 16, 1, c->border);
    demo_text(state, left, 157, DESCRIPTIONS[state->map_command], c->muted);
    demo_text(state, left, 176, "End Turn readies all", c->muted);
    demo_text(state, left, 186, "units for the enemy.", c->muted);
    demo_panel_bottom(state);
}

static void demo_draw_panel_forecast(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_battle *battle = state->battle;
    const tac_rect *panel = &state->layout.panel;
    int attacker = (int)state->active_unit;
    int defender = tac_battle_unit_at(battle, state->cursor_x, state->cursor_y);
    int left = panel->x + 8;
    int col_a = left;
    int col_d = left + 98;
    tac_combat_preview preview;
    char line[40];

    demo_panel_header(state);
    demo_panel_turn_line(state, 42);

    if (attacker < 0 || defender < 0 || !tac_battle_can_attack(battle, attacker, defender) ||
        tac_combat_get_preview(battle, attacker, defender, &preview) != TAC_BATTLE_ERR_NONE ||
        !preview.valid) {
        demo_text(state, left, 58, "TARGET SELECT", c->gold_bright);
        if (attacker >= 0) {
            snprintf(line, sizeof(line), "%.22s attacks", unit_name(state, attacker));
            demo_text(state, left, 74, line, c->text);
        }
        demo_text(state, left, 92, "Move the cursor to a", c->muted);
        demo_text(state, left, 102, "pulsing enemy to see", c->muted);
        demo_text(state, left, 112, "the combat forecast.", c->muted);
        tac_gfx_draw_rect(left, 130, panel->w - 16, 1, c->border);
        demo_text(state, left, 138, "CROSS  Attack", c->gold_bright);
        demo_text(state, left, 150, "CIRCLE  Back", c->text);
        demo_panel_bottom(state);
        return;
    }

    {
        const tac_unit *ua = &battle->units[attacker];
        const tac_unit *ud = &battle->units[defender];
        const tac_weapon_def *wa = tac_unit_weapon_def(battle->defs, ua);
        const tac_weapon_def *wd = tac_unit_weapon_def(battle->defs, ud);

        demo_text(state, left, 56, "FORECAST", c->gold_bright);
        tac_gfx_draw_rect(left, 68, panel->w - 16, 1, c->border);
        demo_text(state, col_a, 75, "ATTACKER", c->muted);
        demo_text(state, col_d, 75, "DEFENDER", c->muted);
        demo_text(state, col_a, 87, unit_name(state, attacker), c->player);
        demo_text(state, col_d, 87, unit_name(state, defender), c->enemy);
        snprintf(line, sizeof(line), "HP %d/%d", (int)ua->hp, (int)ua->stats[TAC_STAT_HP]);
        demo_text(state, col_a, 99, line, c->hp_green);
        snprintf(line, sizeof(line), "HP %d/%d", (int)ud->hp, (int)ud->stats[TAC_STAT_HP]);
        demo_text(state, col_d, 99, line, c->hp_green);
        snprintf(line, sizeof(line), "DMG %d", (int)preview.damage);
        demo_text(state, col_a, 112, line, c->text);
        if (preview.has_counter) {
            snprintf(line, sizeof(line), "DMG %d", (int)preview.counter_damage);
            demo_text(state, col_d, 112, line, c->text);
        } else {
            demo_text(state, col_d, 112, "DMG --", c->disabled);
        }
        snprintf(line, sizeof(line), "HIT %d", (int)preview.hit);
        demo_text(state, col_a, 123, line, c->text);
        if (preview.has_counter) {
            snprintf(line, sizeof(line), "HIT %d", (int)preview.counter_hit);
            demo_text(state, col_d, 123, line, c->text);
        } else {
            demo_text(state, col_d, 123, "HIT --", c->disabled);
        }
        snprintf(line, sizeof(line), "CRIT %d", (int)preview.crit);
        demo_text(state, col_a, 134, line, c->text);
        if (preview.has_counter) {
            snprintf(line, sizeof(line), "CRIT %d", (int)preview.counter_crit);
            demo_text(state, col_d, 134, line, c->text);
        } else {
            demo_text(state, col_d, 134, "CRIT --", c->disabled);
        }
        if (preview.kills) {
            demo_text(state, col_a, 146, "KILLS", c->gold_bright);
        }
        if (preview.has_counter && preview.counter_kills) {
            demo_text(state, col_d, 146, "KILLS", c->gold_bright);
        }
        tac_gfx_draw_rect(left, 160, panel->w - 16, 1, c->border);
        if (preview.has_counter) {
            demo_text(state, left, 167, "Counter (if able)", c->gold);
        } else {
            demo_text(state, left, 167, "No counter", c->muted);
        }
        if (wa != NULL) {
            snprintf(line, sizeof(line), "%.16s", wa->name);
            demo_text(state, col_a, 181, line, c->text);
            snprintf(line, sizeof(line), "Uses %u", (unsigned)ua->inv_uses[ua->equipment]);
            demo_text(state, col_a, 192, line, c->muted);
        }
        if (wd != NULL) {
            snprintf(line, sizeof(line), "%.16s", wd->name);
            demo_text(state, col_d, 181, line, c->text);
            snprintf(line, sizeof(line), "Uses %u", (unsigned)ud->inv_uses[ud->equipment]);
            demo_text(state, col_d, 192, line, c->muted);
        }
        tac_gfx_draw_rect(left, 206, panel->w - 16, 1, c->border);
        demo_text(state, left, 213, "CROSS  Attack", c->gold_bright);
        demo_text(state, left, 225, "CIRCLE  Back", c->text);
    }
    demo_panel_bottom(state);
}

static void demo_draw_panel(const demo_state *state)
{
    if (state->mode == TAC_UI_RESULT) {
        return;
    }
    if (state->mode == TAC_UI_TARGET_SELECT ||
        (state->mode == TAC_UI_ACTION_MENU && 0)) {
        demo_draw_panel_forecast(state);
        return;
    }
    switch ((tac_ui_mode)state->mode) {
    case TAC_UI_ACTION_MENU:
        demo_draw_panel_action(state);
        break;
    case TAC_UI_ITEM_LIST:
        demo_draw_panel_items(state);
        break;
    case TAC_UI_MAP_MENU:
        demo_draw_panel_map_menu(state);
        break;
    default:
        demo_draw_panel_field(state);
        break;
    }
}

static void demo_draw_context(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_rect *strip = &state->layout.context;
    const char *hint;
    char pos[32];

    tac_gfx_draw_rect(strip->x, strip->y, strip->w, strip->h, c->strip_bg);
    tac_gfx_draw_rect(strip->x, strip->y, strip->w, 1, c->gold);

    switch ((tac_ui_mode)state->mode) {
    case TAC_UI_MOVE_SELECT:
        hint = "CROSS Move  CIRCLE Back";
        break;
    case TAC_UI_ACTION_MENU:
    case TAC_UI_MAP_MENU:
        hint = "CROSS Confirm  CIRCLE Back";
        break;
    case TAC_UI_TARGET_SELECT:
        hint = "CROSS Attack  CIRCLE Back";
        break;
    case TAC_UI_ITEM_LIST:
        hint = "CROSS Use  CIRCLE Back";
        break;
    case TAC_UI_FREE:
    default:
        hint = "CROSS Select  START Menu";
        break;
    }
    demo_text(state, strip->x + 8, strip->y + 4, hint, c->gold_bright);
    snprintf(pos, sizeof(pos), "TILE %02u,%02u", (unsigned)state->cursor_x,
             (unsigned)state->cursor_y);
    demo_text_right(state, strip->x + strip->w - 8, strip->y + 4, pos, c->text);
    demo_text(state, strip->x + 8, strip->y + 17, state->status, state->status_color);
}

static void demo_draw_banner(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_rect *map = &state->layout.map;
    int center_x = map->x + map->w / 2;
    int center_y = map->y + map->h / 2;

    if (state->anim != DEMO_ANIM_BANNER) {
        return;
    }
    tac_gfx_draw_rect(map->x, map->y, map->w, map->h, c->dim);
    tac_gfx_draw_rect(map->x + 48, center_y - 22, map->w - 96, 44,
                      tac_gfx_color(18, 23, 35, 235));
    tac_gfx_draw_rect(map->x + 48, center_y - 22, map->w - 96, 1, c->gold);
    tac_gfx_draw_rect(map->x + 48, center_y + 21, map->w - 96, 1, c->gold);
    demo_text_center(state, center_x, center_y - 14, state->banner_title,
                     state->banner_title[0] == 'E' ? c->enemy : c->gold_bright);
    demo_text_center(state, center_x, center_y + 4, state->banner_sub, c->text);
}

static void demo_draw_result_overlay(const demo_state *state)
{
    const demo_colors *c = &state->colors;
    const tac_battle *battle = state->battle;
    int victory = battle->result == TAC_RESULT_VICTORY;
    int box_x = 96;
    int box_y = 68;
    int box_w = 288;
    int box_h = 140;
    char line[48];

    tac_gfx_draw_rect(0, 0, TAC_SCREEN_WIDTH, TAC_SCREEN_HEIGHT, c->dim);
    tac_gfx_draw_rect(box_x, box_y, box_w, box_h, c->panel_bg);
    tac_gfx_draw_rect(box_x, box_y, box_w, 2, c->gold);
    tac_gfx_draw_rect(box_x, box_y + box_h - 2, box_w, 2, c->gold);
    tac_gfx_draw_rect(box_x, box_y, 2, box_h, c->gold);
    tac_gfx_draw_rect(box_x + box_w - 2, box_y, 2, box_h, c->gold);
    tac_gfx_draw_rect(box_x, box_y, box_w, 26, c->panel_top);
    demo_text_center(state, TAC_SCREEN_WIDTH / 2, box_y + 9, "BATTLE RESULT", c->muted);
    demo_text_center(state, TAC_SCREEN_WIDTH / 2, box_y + 38,
                     victory ? "VICTORY" : "DEFEAT", victory ? c->gold_bright : c->enemy);
    demo_text_center(state, TAC_SCREEN_WIDTH / 2, box_y + 58, state->map_def.name, c->text);
    snprintf(line, sizeof(line), "Turn %u", (unsigned)battle->turn);
    demo_text_center(state, TAC_SCREEN_WIDTH / 2, box_y + 72, line, c->muted);
    demo_text_center(state, TAC_SCREEN_WIDTH / 2, box_y + 86,
                     victory ? "All enemies are defeated." : "Your party has fallen.",
                     c->muted);
    tac_gfx_draw_rect(box_x + 24, box_y + 104, box_w - 48, 1, c->border);
    demo_text_center(state, TAC_SCREEN_WIDTH / 2, box_y + 116, "CROSS  New Battle",
                     c->teal);
}

static void demo_draw(void *user)
{
    demo_state *state = (demo_state *)user;
    const tac_rect *map = &state->layout.map;

    tac_gfx_set_scissor(map->x, map->y, map->w, map->h);
    demo_draw_tilemap(state);
    demo_draw_overlays(state);
    demo_draw_path(state);
    demo_draw_units(state);
    demo_draw_markers(state);
    demo_draw_effects(state);
    demo_draw_cursor(state);
    tac_gfx_reset_scissor();

    if (state->mode == TAC_UI_RESULT) {
        demo_draw_result_overlay(state);
        return;
    }
    demo_draw_banner(state);
    demo_draw_panel(state);
    if (state->mode == TAC_UI_MAP_MENU) {
        tac_gfx_draw_rect(0, 240, state->layout.map.w, 32, state->colors.strip_bg);
    }
    if (state->mode != TAC_UI_MAP_MENU) {
        demo_draw_context(state);
    } else {
        demo_draw_context(state);
    }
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
    state.battle_arena = tac_mem_arena(TAC_ARENA_BATTLE);
    if (state.battle_arena == NULL || demo_start_battle(&state, DEMO_SEED) != 0) {
        printf("[boot] ERROR: battle setup failed\n");
        fflush(stdout);
        tac_gfx_shutdown();
        tac_mem_shutdown();
        return -5;
    }

    printf("[field] FIELD layout map=320x240 context=320x32 panel=160x272\n");
    printf("[field] map 24x16 at 16 px, 5 units, cursor start %u,%u, camera %d,%d\n",
           (unsigned)state.cursor_x, (unsigned)state.cursor_y, (int)state.camera.x,
           (int)state.camera.y);
    fflush(stdout);

    app.user = &state;
    app.update = demo_update;
    app.draw = demo_draw;
    result = tac_engine_run(&app, &state);

    tac_gfx_shutdown();
    tac_mem_shutdown();
    return result;
}
