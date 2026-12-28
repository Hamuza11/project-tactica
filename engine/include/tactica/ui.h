#ifndef TACTICA_UI_H
#define TACTICA_UI_H

#include "tactica/battle.h"

typedef enum {
    TAC_UI_FREE = 0,
    TAC_UI_MOVE_SELECT,
    TAC_UI_ACTION_MENU,
    TAC_UI_TARGET_SELECT,
    TAC_UI_ITEM_LIST,
    TAC_UI_MAP_MENU,
    TAC_UI_RESULT
} tac_ui_mode;

typedef enum {
    TAC_CMD_ATTACK = 0,
    TAC_CMD_ITEM,
    TAC_CMD_WAIT,
    TAC_CMD_CANCEL,
    TAC_CMD_COUNT
} tac_command;

typedef enum {
    TAC_MAP_CMD_RESUME = 0,
    TAC_MAP_CMD_END_TURN,
    TAC_MAP_CMD_COUNT
} tac_map_command;

int tac_ui_command_enabled(const tac_battle *battle, int unit_index, int command);
int tac_ui_first_enabled_command(const tac_battle *battle, int unit_index);
/* Move the highlight by dir (+1/-1), skipping disabled rows, wrapping around. */
int tac_ui_step_command(const tac_battle *battle, int unit_index, int current, int dir);
const char *tac_ui_command_label(int command);
const char *tac_ui_map_command_label(int command);
int tac_ui_step_map_command(int current, int dir);
int tac_ui_usable_item_count(const tac_battle *battle, int unit_index);
/* Inventory index for item row 0..count-1, or -1. */
int tac_ui_inventory_for_item_row(const tac_battle *battle, int unit_index, int row);

#endif
