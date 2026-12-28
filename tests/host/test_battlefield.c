#include <stdio.h>
#include <string.h>

#include "tactica/battlefield.h"
#include "tactica/layout.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "battlefield test failed: %s (line %d)\n",         \
                    (message), __LINE__);                                      \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static const tac_terrain_info TERRAINS[] = {
    { "Plain", "Open ground.", 0u, 0u, 1u },
    { "Forest", "Dense trees.", 1u, 1u, 2u },
    { "Hill", "High ground.", 2u, 2u, 2u },
    { "Water", "Too deep on foot.", 3u, 0u, 0u },
    { "Ruin Wall", "Blocks movement.", 4u, 0u, 0u }
};

static const tac_bf_unit UNITS[5] = {
    { "Rin", "Wayfinder", TAC_TEAM_PLAYER, 1u, 4u, 12u, 20u, 20u, 6u, 4u, 7u, 5u, 0u },
    { "Toma", "Warden", TAC_TEAM_PLAYER, 1u, 4u, 13u, 25u, 25u, 8u, 7u, 4u, 4u, 1u },
    { "Hollow Raider", "Raider", TAC_TEAM_ENEMY, 1u, 13u, 4u, 17u, 17u, 6u, 3u, 5u, 5u, 2u },
    { "Hollow Raider", "Raider", TAC_TEAM_ENEMY, 1u, 17u, 5u, 17u, 17u, 6u, 3u, 5u, 5u, 2u },
    { "Tower Archer", "Archer", TAC_TEAM_ENEMY, 1u, 21u, 8u, 16u, 16u, 5u, 3u, 7u, 4u, 3u }
};

static uint8_t g_cells[24 * 16];
static uint8_t g_tiles[24 * 16];
static tac_map_desc g_map;

static void build_map(void)
{
    int x;
    int y;

    for (y = 0; y < 16; y++) {
        for (x = 0; x < 24; x++) {
            int boundary = (x == 0 || x == 23 || y == 0 || y == 15);
            g_cells[y * 24 + x] = boundary ? 4u : 0u;
            g_tiles[y * 24 + x] = boundary ? 4u : 0u;
        }
    }
    g_cells[2 * 24 + 5] = 1u; /* forest */
    g_tiles[2 * 24 + 5] = 1u;
    g_tiles[12 * 24 + 4] = 5u; /* patrol path visual on plain terrain */
    g_cells[8 * 24 + 8] = 3u;  /* water */
    g_tiles[8 * 24 + 8] = 3u;

    memset(&g_map, 0, sizeof(g_map));
    g_map.width = 24u;
    g_map.height = 16u;
    g_map.tile_size = 16u;
    g_map.viewport_w = 320u;
    g_map.viewport_h = 240u;
    g_map.cells = g_cells;
    g_map.tiles = g_tiles;
    g_map.terrains = TERRAINS;
    g_map.terrain_count = (uint8_t)(sizeof(TERRAINS) / sizeof(TERRAINS[0]));
}

static int tap_on(tac_input *input, const tac_map_desc *map,
                  tac_battlefield *field, uint32_t button)
{
    tac_raw_pad raw;
    int events;

    raw.buttons = button;
    raw.lx = 128u;
    raw.ly = 128u;
    tac_input_update(input, &raw, 16u);
    events = tac_bf_handle_input(field, map, UNITS, 5u, input);

    raw.buttons = 0u;
    tac_input_update(input, &raw, 16u);
    return events;
}

static int tap(tac_input *input, tac_battlefield *field, uint32_t button)
{
    return tap_on(input, &g_map, field, button);
}

static int test_selection_and_queries(void)
{
    tac_battlefield field;
    tac_input input;
    int events;

    tac_input_reset(&input);
    tac_bf_init(&field, &g_map, 4u, 12u);
    CHECK(field.cursor_x == 4u && field.cursor_y == 12u, "cursor starts at 4,12");
    CHECK(field.camera.x == 0 && field.camera.y == 0, "camera starts at 0,0");
    CHECK(field.camera.max_x == 64 && field.camera.max_y == 16, "camera clamp bounds");
    CHECK(field.selected == TAC_BF_NO_UNIT, "no unit selected at start");
    CHECK(field.status == TAC_BF_STATUS_NONE, "status starts empty");
    CHECK(tac_bf_terrain_index_at(&g_map, 4, 12) == 0, "start tile is plain terrain");
    CHECK(tac_bf_tile_index_at(&g_map, 4, 12) == 5, "start tile uses path visual");
    CHECK(tac_bf_tile_index_at(&g_map, 5, 2) == 1, "forest tile visual override");
    CHECK(strcmp(tac_bf_terrain_at(&g_map, 5, 2)->name, "Forest") == 0,
          "terrain query at forest");
    CHECK(tac_bf_terrain_at(&g_map, 24, 0) == NULL, "out of bounds terrain is NULL");
    CHECK(tac_bf_tile_index_at(&g_map, -1, 0) == -1, "out of bounds tile is -1");
    CHECK(tac_bf_unit_at(UNITS, 5u, 4, 12) == 0, "Rin is at start tile");
    CHECK(tac_bf_unit_at(UNITS, 5u, 21, 8) == 4, "archer is at 21,8");
    CHECK(tac_bf_unit_at(UNITS, 5u, 9, 9) == TAC_BF_NO_UNIT, "empty tile has no unit");

    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_SELECTED, "confirm selects player unit");
    CHECK(field.selected == 0, "Rin is selected");
    CHECK(field.status == TAC_BF_STATUS_SELECTED && field.status_unit == 0,
          "selected status recorded");

    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_DESELECTED, "confirm again releases unit");
    CHECK(field.selected == TAC_BF_NO_UNIT, "selection cleared");
    CHECK(field.status == TAC_BF_STATUS_DESELECTED && field.status_unit == 0,
          "deselect status recorded");

    events = tap(&input, &field, TAC_PAD_DOWN);
    CHECK(events == TAC_BF_EVENT_MOVED, "down moves cursor");
    CHECK(field.cursor_x == 4u && field.cursor_y == 13u, "cursor moved onto Toma");
    CHECK(tac_bf_unit_at(UNITS, 5u, field.cursor_x, field.cursor_y) == 1,
          "Toma is under cursor");

    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_SELECTED && field.selected == 1, "Toma selected");
    CHECK(field.status_unit == 1, "Toma status unit");

    events = tap(&input, &field, TAC_PAD_UP);
    CHECK(events == TAC_BF_EVENT_MOVED, "cursor moves back to Rin");
    CHECK(field.selected == 1, "selection stays when cursor moves");
    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_SELECTED && field.selected == 0,
          "confirm on another player changes selection");

    /* Move to an empty tile and refuse. */
    events = tap(&input, &field, TAC_PAD_RIGHT);
    CHECK(field.cursor_x == 5u && field.selected == 0, "moved to empty tile");
    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_REFUSED, "empty tile is refused");
    CHECK(field.status == TAC_BF_STATUS_NO_UNIT && field.status_unit == TAC_BF_NO_UNIT,
          "no-unit refusal status");
    CHECK(field.selected == 0, "refusal keeps existing selection");
    return 0;
}

static int test_camera_scroll_and_clamp(void)
{
    tac_battlefield field;
    tac_input input;
    int i;
    int events;

    tac_input_reset(&input);
    tac_bf_init(&field, &g_map, 4u, 12u);

    for (i = 0; i < 16; i++) {
        events = tap(&input, &field, TAC_PAD_RIGHT);
        CHECK((events & TAC_BF_EVENT_MOVED) != 0, "right cursor step");
        if (field.cursor_x < 20u) {
            CHECK(field.camera.x == 0, "camera stays at left edge before x=20");
        }
    }
    CHECK(field.cursor_x == 20u, "cursor reached x=20");
    CHECK(field.camera.x == 16, "camera scrolls one tile at x=20");

    for (i = 0; i < 3; i++) {
        events = tap(&input, &field, TAC_PAD_RIGHT);
        CHECK(events == TAC_BF_EVENT_MOVED, "right edge cursor step");
    }
    CHECK(field.cursor_x == 23u, "cursor reaches right map edge");
    CHECK(field.camera.x == 64, "camera clamps at max x=64");

    events = tap(&input, &field, TAC_PAD_RIGHT);
    CHECK(events == 0, "right input at map edge does nothing");
    CHECK(field.cursor_x == 23u && field.camera.x == 64, "right edge is clamped");

    for (i = 0; i < 2; i++) {
        events = tap(&input, &field, TAC_PAD_DOWN);
        CHECK(events == TAC_BF_EVENT_MOVED, "down cursor step");
    }
    CHECK(field.cursor_y == 14u && field.camera.y == 0,
          "camera y stays 0 until last row would leave viewport");
    events = tap(&input, &field, TAC_PAD_DOWN);
    CHECK(events == TAC_BF_EVENT_MOVED, "down into last row");
    CHECK(field.cursor_y == 15u && field.camera.y == 16, "camera y scrolls to 16");
    events = tap(&input, &field, TAC_PAD_DOWN);
    CHECK(events == 0 && field.cursor_y == 15u && field.camera.y == 16,
          "bottom edge is clamped");

    /* Bottom-right corner is the ruin wall terrain. */
    CHECK(tac_bf_tile_index_at(&g_map, 23, 15) == 4, "corner tile is ruin wall");
    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_REFUSED, "wall tile has no unit");
    CHECK(field.status == TAC_BF_STATUS_NO_UNIT, "wall refusal status");

    /* Walk back to the top-left corner; camera clamps to zero. */
    for (i = 0; i < 23; i++) {
        events = tap(&input, &field, TAC_PAD_LEFT);
        CHECK(events == TAC_BF_EVENT_MOVED, "left cursor step");
    }
    CHECK(field.cursor_x == 0u, "cursor reaches x=0");
    CHECK(field.camera.x == 0, "camera clamps back to x=0");
    for (i = 0; i < 15; i++) {
        events = tap(&input, &field, TAC_PAD_UP);
        CHECK(events == TAC_BF_EVENT_MOVED, "up cursor step");
    }
    CHECK(field.cursor_y == 0u && field.camera.y == 0, "camera clamps back to y=0");
    CHECK(field.camera.x == 0, "camera x remains 0");
    events = tap(&input, &field, TAC_PAD_LEFT);
    CHECK(events == 0, "left input at left map edge does nothing");
    events = tap(&input, &field, TAC_PAD_UP);
    CHECK(events == 0, "up input at top map edge does nothing");
    return 0;
}

static int test_enemy_refusal(void)
{
    tac_battlefield field;
    tac_input input;
    int i;
    int events;

    tac_input_reset(&input);
    tac_bf_init(&field, &g_map, 4u, 13u);
    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_SELECTED && field.selected == 1,
          "Toma selected before moving to enemy");
    for (i = 0; i < 9; i++) {
        tap(&input, &field, TAC_PAD_RIGHT);
    }
    for (i = 0; i < 9; i++) {
        tap(&input, &field, TAC_PAD_UP);
    }
    CHECK(field.cursor_x == 13u && field.cursor_y == 4u, "cursor reached raider at 13,4");
    events = tap(&input, &field, TAC_PAD_CONFIRM);
    CHECK(events == TAC_BF_EVENT_REFUSED, "enemy selection refused");
    CHECK(field.status == TAC_BF_STATUS_NOT_PLAYER, "enemy refusal status");
    CHECK(field.status_unit == 2, "enemy status unit index");
    CHECK(field.selected == 1, "enemy refusal keeps the existing selection");
    return 0;
}

static int test_zero_size_map(void)
{
    tac_map_desc empty;
    tac_battlefield field;
    tac_input input;
    int events;

    memset(&empty, 0, sizeof(empty));
    memset(&field, 0, sizeof(field));
    tac_input_reset(&input);
    events = tap_on(&input, &empty, &field, TAC_PAD_RIGHT | TAC_PAD_CONFIRM);
    CHECK(events == 0, "zero-size map ignores input");
    CHECK(field.cursor_x == 0u && field.cursor_y == 0u,
          "zero-size map cursor stays put");
    return 0;
}

static int test_small_map_and_layout(void)
{
    uint8_t cells[8 * 8];
    tac_map_desc small;
    tac_battlefield field;
    tac_input input;
    tac_field_layout layout;
    int events;

    memset(cells, 0, sizeof(cells));
    memset(&small, 0, sizeof(small));
    small.width = 8u;
    small.height = 8u;
    small.tile_size = 16u;
    small.viewport_w = 320u;
    small.viewport_h = 240u;
    small.cells = cells;
    small.terrains = TERRAINS;
    small.terrain_count = 5u;

    tac_input_reset(&input);
    tac_bf_init(&field, &small, 4u, 4u);
    CHECK(field.camera.max_x == 0 && field.camera.max_y == 0,
          "small map has no camera range");
    events = tap_on(&input, &small, &field, TAC_PAD_RIGHT);
    CHECK(events == TAC_BF_EVENT_MOVED && field.cursor_x == 5u, "small map cursor moves");
    CHECK(field.camera.x == 0 && field.camera.y == 0, "small map camera stays 0,0");
    for (int i = 0; i < 3; i++) {
        tap_on(&input, &small, &field, TAC_PAD_RIGHT);
    }
    CHECK(field.cursor_x == 7u, "small map cursor clamps at width-1");
    events = tap_on(&input, &small, &field, TAC_PAD_RIGHT);
    CHECK(events == 0, "small map edge stops cursor");
    events = tap_on(&input, &small, &field, TAC_PAD_DOWN);
    CHECK(events == TAC_BF_EVENT_MOVED && field.cursor_y == 5u, "small map down");
    CHECK(field.camera.y == 0, "small map camera y stays 0");

    tac_layout_field(&layout);
    CHECK(layout.map.x == 0 && layout.map.y == 0 && layout.map.w == 320 && layout.map.h == 240,
          "FIELD map rect");
    CHECK(layout.context.x == 0 && layout.context.y == 240 &&
              layout.context.w == 320 && layout.context.h == 32,
          "FIELD context rect");
    CHECK(layout.panel.x == 320 && layout.panel.y == 0 &&
              layout.panel.w == 160 && layout.panel.h == 272,
          "FIELD panel rect");
    return 0;
}

int main(void)
{
    build_map();
    if (test_selection_and_queries() != 0) {
        return 1;
    }
    if (test_camera_scroll_and_clamp() != 0) {
        return 1;
    }
    if (test_enemy_refusal() != 0) {
        return 1;
    }
    if (test_zero_size_map() != 0) {
        return 1;
    }
    if (test_small_map_and_layout() != 0) {
        return 1;
    }
    printf("battlefield test ok\n");
    return 0;
}
