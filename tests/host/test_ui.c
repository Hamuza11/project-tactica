#include <stdio.h>
#include <string.h>

#include "m2_fixture.h"
#include "tactica/layout.h"
#include "tactica/ui.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "ui test failed: %s (line %d)\n", (message),       \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static tac_battle g_battle;
static uint8_t g_cells[FX_TILES];
static uint8_t g_tiles[FX_TILES];

static int test_command_availability(void)
{
    tac_battle *b = &g_battle;

    CHECK(fx_init(b, g_cells, g_tiles) == 0, "fixture battle initializes");
    CHECK(b->units[0].hp == b->units[0].stats[TAC_STAT_HP], "Rin starts at full HP");

    /* No target in range and full HP: only Wait and Cancel are enabled. */
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ATTACK) == 0,
          "attack is disabled with no target");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ITEM) == 0,
          "item is disabled at full HP");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_WAIT) == 1, "wait is enabled");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_CANCEL) == 1, "cancel is enabled");
    CHECK(tac_ui_first_enabled_command(b, 0) == TAC_CMD_WAIT,
          "first enabled command is Wait");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_WAIT, 1) == TAC_CMD_CANCEL,
          "down moves from Wait to Cancel");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_CANCEL, 1) == TAC_CMD_WAIT,
          "down wraps past disabled Attack and Item back to Wait");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_WAIT, -1) == TAC_CMD_CANCEL,
          "up from Wait wraps to Cancel");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_CANCEL, -1) == TAC_CMD_WAIT,
          "up from Cancel skips disabled rows to Wait");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_WAIT, 0) == TAC_CMD_WAIT,
          "zero direction keeps the command");

    /* Adjacent raider enables Attack. */
    fx_place(b, 2, 5, 8);
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ATTACK) == 1,
          "attack is enabled with an adjacent target");
    CHECK(tac_ui_first_enabled_command(b, 0) == TAC_CMD_ATTACK,
          "first enabled command is Attack");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_ATTACK, 1) == TAC_CMD_WAIT,
          "down skips disabled Item");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_WAIT, 1) == TAC_CMD_CANCEL,
          "down goes to Cancel");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_WAIT, -1) == TAC_CMD_ATTACK,
          "up goes to Attack");
    CHECK(tac_ui_step_command(b, 0, 99, 1) == TAC_CMD_ATTACK,
          "step down from an invalid row lands on Attack");
    CHECK(tac_ui_step_command(b, 0, -1, -1) == TAC_CMD_CANCEL,
          "step up from an invalid row lands on Cancel");

    /* Wounded Rin enables Item. */
    b->units[0].hp = 8;
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ITEM) == 1,
          "item is enabled when wounded with a tonic");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_ATTACK, 1) == TAC_CMD_ITEM,
          "down from Attack lands on Item");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_ITEM, 1) == TAC_CMD_WAIT,
          "down from Item lands on Wait");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_WAIT, -1) == TAC_CMD_ITEM,
          "up from Wait lands on Item");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_ITEM, -1) == TAC_CMD_ATTACK,
          "up from Item lands on Attack");
    CHECK(tac_ui_usable_item_count(b, 0) == 1, "one usable item");
    CHECK(tac_ui_inventory_for_item_row(b, 0, 0) == 1,
          "tonic is inventory index 1");
    CHECK(tac_ui_inventory_for_item_row(b, 0, 1) == -1,
          "row past the list returns -1");
    CHECK(tac_ui_inventory_for_item_row(b, 0, -1) == -1,
          "negative row returns -1");

    /* A tonic without uses disappears from the list and disables Item. */
    b->units[0].inv_uses[1] = 0u;
    CHECK(tac_ui_usable_item_count(b, 0) == 0, "no uses means no usable item");
    CHECK(tac_ui_inventory_for_item_row(b, 0, 0) == -1,
          "empty item list has no rows");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ITEM) == 0,
          "item is disabled without uses");
    b->units[0].inv_uses[1] = 2u;

    /* Acted units have no enabled commands. */
    b->units[0].acted = 1u;
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ATTACK) == 0,
          "acted unit cannot attack");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ITEM) == 0,
          "acted unit cannot use an item");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_WAIT) == 0,
          "acted unit cannot wait");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_CANCEL) == 0,
          "acted unit cannot cancel");
    CHECK(tac_ui_first_enabled_command(b, 0) == -1,
          "acted unit has no first command");
    CHECK(tac_ui_step_command(b, 0, TAC_CMD_ATTACK, 1) == TAC_CMD_ATTACK,
          "step keeps current when nothing is enabled");
    CHECK(tac_ui_step_command(b, 0, 99, 1) == 99,
          "invalid row is returned unchanged when nothing is enabled");
    b->units[0].acted = 0u;

    /* A frozen battle disables every command. */
    b->result = (uint8_t)TAC_RESULT_VICTORY;
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_WAIT) == 0,
          "frozen battle disables wait");
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_CANCEL) == 0,
          "frozen battle disables cancel");
    CHECK(tac_ui_first_enabled_command(b, 0) == -1,
          "frozen battle has no enabled command");
    b->result = (uint8_t)TAC_RESULT_ONGOING;

    /* Dead units and invalid arguments are disabled. */
    b->units[1].alive = 0u;
    CHECK(tac_ui_command_enabled(b, 1, TAC_CMD_WAIT) == 0,
          "dead unit has no commands");
    CHECK(tac_ui_first_enabled_command(b, 1) == -1,
          "dead unit has no first command");
    CHECK(tac_ui_command_enabled(b, -1, TAC_CMD_WAIT) == 0,
          "negative unit index is disabled");
    CHECK(tac_ui_command_enabled(b, 99, TAC_CMD_WAIT) == 0,
          "large unit index is disabled");
    CHECK(tac_ui_command_enabled(b, 0, 42) == 0, "unknown command is disabled");
    CHECK(tac_ui_command_enabled(NULL, 0, TAC_CMD_WAIT) == 0,
          "NULL battle is disabled");

    /* Removing the target disables Attack again. */
    b->units[2].alive = 0u;
    CHECK(tac_ui_command_enabled(b, 0, TAC_CMD_ATTACK) == 0,
          "attack is disabled after the target is defeated");
    return 0;
}

static int test_command_labels(void)
{
    CHECK(strcmp(tac_ui_command_label(TAC_CMD_ATTACK), "Attack") == 0,
          "attack label");
    CHECK(strcmp(tac_ui_command_label(TAC_CMD_ITEM), "Item") == 0, "item label");
    CHECK(strcmp(tac_ui_command_label(TAC_CMD_WAIT), "Wait") == 0, "wait label");
    CHECK(strcmp(tac_ui_command_label(TAC_CMD_CANCEL), "Cancel") == 0,
          "cancel label");
    CHECK(strcmp(tac_ui_command_label(TAC_CMD_COUNT), "") == 0,
          "unknown command label is empty");
    CHECK(strcmp(tac_ui_map_command_label(TAC_MAP_CMD_RESUME), "Resume") == 0,
          "resume label");
    CHECK(strcmp(tac_ui_map_command_label(TAC_MAP_CMD_END_TURN), "End Turn") == 0,
          "end turn label");
    CHECK(strcmp(tac_ui_map_command_label(TAC_MAP_CMD_COUNT), "") == 0,
          "unknown map command label is empty");
    return 0;
}

static int test_item_list_order(void)
{
    static tac_unit_def custom_units[4];
    static tac_battle_defs defs;
    static tac_map_def map;
    static tac_battle battle;
    static uint8_t cells[FX_TILES];
    static uint8_t tiles[FX_TILES];
    tac_unit *rin = &battle.units[0];

    memcpy(custom_units, FX_UNITS, sizeof(custom_units));
    custom_units[0].inv_count = 4u;
    custom_units[0].inv_kind[0] = TAC_INV_WEAPON;
    custom_units[0].inv_kind[1] = TAC_INV_ITEM;
    custom_units[0].inv_kind[2] = TAC_INV_ITEM;
    custom_units[0].inv_kind[3] = TAC_INV_WEAPON;
    custom_units[0].inv_def[0] = 0u; /* sunsteel_sabre */
    custom_units[0].inv_def[1] = 0u; /* field_tonic */
    custom_units[0].inv_def[2] = 0u; /* field_tonic */
    custom_units[0].inv_def[3] = 1u; /* oakwood_maul (not equipped) */
    custom_units[0].equipment = 0;

    memset(cells, FX_PLAIN, sizeof(cells));
    memset(tiles, 0, sizeof(tiles));
    map = fx_make_map(cells, tiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
    defs = fx_make_defs(&map);
    defs.units = custom_units;
    defs.unit_count = 4u;
    CHECK(tac_battle_init(&battle, &defs, 11u) == TAC_BATTLE_ERR_NONE,
          "custom inventory battle initializes");
    CHECK(rin->inv_count == 4u, "four inventory entries copied");
    CHECK(rin->inv_uses[1] == 2u && rin->inv_uses[2] == 2u,
          "tonics start with full uses");

    /* Full HP: nothing is listed, even though two items have uses. */
    CHECK(tac_ui_usable_item_count(&battle, 0) == 0, "full HP hides items");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 0) == -1,
          "no item row at full HP");

    rin->hp = 5;
    CHECK(tac_ui_usable_item_count(&battle, 0) == 2, "two tonics listed in order");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 0) == 1,
          "first row is first tonic at index 1");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 1) == 2,
          "second row is second tonic at index 2");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 2) == -1,
          "no third row");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, -1) == -1,
          "negative row is rejected");

    /* Weapons are never listed even with full uses. */
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 0) != 0 &&
              tac_ui_inventory_for_item_row(&battle, 0, 1) != 0 &&
              tac_ui_inventory_for_item_row(&battle, 0, 0) != 3,
          "weapon entries are skipped");
    CHECK(tac_ui_usable_item_count(&battle, 0) == 2, "weapon entries do not add count");

    /* An empty first tonic is skipped; the remaining tonic keeps its index. */
    rin->inv_uses[1] = 0u;
    CHECK(tac_ui_usable_item_count(&battle, 0) == 1, "empty tonic is skipped");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 0) == 2,
          "remaining tonic is still inventory index 2");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 1) == -1,
          "second row is gone");

    rin->inv_uses[2] = 0u;
    CHECK(tac_ui_usable_item_count(&battle, 0) == 0, "no items with uses left");
    CHECK(tac_ui_command_enabled(&battle, 0, TAC_CMD_ITEM) == 0,
          "item command disabled with no usable item");

    rin->inv_uses[2] = 1u;
    rin->hp = rin->stats[TAC_STAT_HP];
    CHECK(tac_ui_usable_item_count(&battle, 0) == 0, "full HP again hides items");
    rin->hp = 5;
    rin->acted = 1u;
    CHECK(tac_ui_usable_item_count(&battle, 0) == 0, "acted unit lists no items");
    CHECK(tac_ui_inventory_for_item_row(&battle, 0, 0) == -1,
          "acted unit has no item row");
    return 0;
}

static int test_map_menu_helpers(void)
{
    CHECK(tac_ui_step_map_command(TAC_MAP_CMD_RESUME, 1) == TAC_MAP_CMD_END_TURN,
          "map menu down moves to End Turn");
    CHECK(tac_ui_step_map_command(TAC_MAP_CMD_END_TURN, 1) == TAC_MAP_CMD_RESUME,
          "map menu down wraps to Resume");
    CHECK(tac_ui_step_map_command(TAC_MAP_CMD_RESUME, -1) == TAC_MAP_CMD_END_TURN,
          "map menu up wraps to End Turn");
    CHECK(tac_ui_step_map_command(TAC_MAP_CMD_END_TURN, -1) == TAC_MAP_CMD_RESUME,
          "map menu up moves to Resume");
    CHECK(tac_ui_step_map_command(TAC_MAP_CMD_END_TURN, 0) == TAC_MAP_CMD_END_TURN,
          "map menu zero direction keeps the row");
    CHECK(tac_ui_step_map_command(-5, 1) == TAC_MAP_CMD_RESUME,
          "invalid map menu row resets to Resume");
    CHECK(tac_ui_step_map_command(99, -1) == TAC_MAP_CMD_RESUME,
          "large invalid map menu row resets to Resume");
    return 0;
}

static int test_layouts(void)
{
    tac_field_layout layout;

    tac_layout_field(&layout);
    CHECK(layout.map.x == 0 && layout.map.y == 0 && layout.map.w == 320 &&
              layout.map.h == 240,
          "FIELD map rect");
    CHECK(layout.context.x == 0 && layout.context.y == 240 &&
              layout.context.w == 320 && layout.context.h == 32,
          "FIELD context rect");
    CHECK(layout.panel.x == 320 && layout.panel.y == 0 && layout.panel.w == 160 &&
              layout.panel.h == 272,
          "FIELD panel rect");

    tac_layout_forecast(&layout);
    CHECK(layout.map.x == 0 && layout.map.y == 0 && layout.map.w == 288 &&
              layout.map.h == 240,
          "FORECAST map rect");
    CHECK(layout.context.x == 0 && layout.context.y == 240 &&
              layout.context.w == 288 && layout.context.h == 32,
          "FORECAST context rect");
    CHECK(layout.panel.x == 288 && layout.panel.y == 0 && layout.panel.w == 192 &&
              layout.panel.h == 272,
          "FORECAST panel rect");
    CHECK(layout.map.w + layout.panel.w == 480, "FORECAST uses the full width");
    CHECK(layout.context.h + layout.map.h == 272, "FORECAST uses the full height");

    tac_layout_field(NULL);
    tac_layout_forecast(NULL);
    return 0;
}

int main(void)
{
    if (test_command_availability() != 0) {
        return 1;
    }
    if (test_command_labels() != 0) {
        return 1;
    }
    if (test_item_list_order() != 0) {
        return 1;
    }
    if (test_map_menu_helpers() != 0) {
        return 1;
    }
    if (test_layouts() != 0) {
        return 1;
    }
    printf("ui test ok\n");
    return 0;
}
