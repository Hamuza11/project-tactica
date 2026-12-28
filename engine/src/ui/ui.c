#include "tactica/ui.h"

#include <stddef.h>

int tac_ui_usable_item_count(const tac_battle *battle, int unit_index)
{
    return tac_battle_usable_items(battle, unit_index, NULL, 0);
}

int tac_ui_inventory_for_item_row(const tac_battle *battle, int unit_index, int row)
{
    int list[TAC_MAX_INVENTORY];
    int count;

    if (row < 0) {
        return -1;
    }
    count = tac_battle_usable_items(battle, unit_index, list, TAC_MAX_INVENTORY);
    if (row >= count) {
        return -1;
    }
    return list[row];
}

int tac_ui_command_enabled(const tac_battle *battle, int unit_index, int command)
{
    const tac_unit *unit;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return 0;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive || unit->acted || battle->result != TAC_RESULT_ONGOING) {
        return 0;
    }
    switch ((tac_command)command) {
    case TAC_CMD_ATTACK:
        return tac_battle_valid_targets(battle, unit_index, NULL, 0) > 0;
    case TAC_CMD_ITEM:
        return tac_ui_usable_item_count(battle, unit_index) > 0;
    case TAC_CMD_WAIT:
    case TAC_CMD_CANCEL:
        return 1;
    default:
        return 0;
    }
}

int tac_ui_first_enabled_command(const tac_battle *battle, int unit_index)
{
    int command;

    for (command = 0; command < TAC_CMD_COUNT; command++) {
        if (tac_ui_command_enabled(battle, unit_index, command)) {
            return command;
        }
    }
    return -1;
}

int tac_ui_step_command(const tac_battle *battle, int unit_index, int current, int dir)
{
    int step;
    int next;
    int i;

    if (dir == 0) {
        return current;
    }
    step = dir > 0 ? 1 : -1;
    next = current;
    if (next < 0 || next >= TAC_CMD_COUNT) {
        /* Start just before the first candidate in the step direction. */
        next = step > 0 ? TAC_CMD_COUNT - 1 : 0;
    }
    for (i = 0; i < TAC_CMD_COUNT; i++) {
        next = (next + step + TAC_CMD_COUNT) % TAC_CMD_COUNT;
        if (tac_ui_command_enabled(battle, unit_index, next)) {
            return next;
        }
    }
    return current;
}

const char *tac_ui_command_label(int command)
{
    switch ((tac_command)command) {
    case TAC_CMD_ATTACK:
        return "Attack";
    case TAC_CMD_ITEM:
        return "Item";
    case TAC_CMD_WAIT:
        return "Wait";
    case TAC_CMD_CANCEL:
        return "Cancel";
    default:
        return "";
    }
}

const char *tac_ui_map_command_label(int command)
{
    switch ((tac_map_command)command) {
    case TAC_MAP_CMD_RESUME:
        return "Resume";
    case TAC_MAP_CMD_END_TURN:
        return "End Turn";
    default:
        return "";
    }
}

int tac_ui_step_map_command(int current, int dir)
{
    if (dir == 0) {
        return current;
    }
    if (current < 0 || current >= TAC_MAP_CMD_COUNT) {
        return TAC_MAP_CMD_RESUME;
    }
    return (current + (dir > 0 ? 1 : -1) + TAC_MAP_CMD_COUNT) % TAC_MAP_CMD_COUNT;
}
