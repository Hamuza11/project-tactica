#include "tactica/battle.h"

#include <stddef.h>
#include <string.h>

#include "tactica/combat.h"

void tac_events_push(tac_battle_event *events, int event_cap, int *count,
                     tac_battle_event event)
{
    if (events == NULL || count == NULL || *count < 0 || *count >= event_cap) {
        return;
    }
    events[*count] = event;
    (*count)++;
}

uint32_t tac_battle_state_bytes(void)
{
    return (uint32_t)sizeof(tac_battle);
}

tac_battle *tac_battle_create(tac_arena *arena, const tac_battle_defs *defs,
                              uint32_t seed)
{
    tac_battle *battle;

    if (arena == NULL) {
        return NULL;
    }
    tac_arena_reset(arena);
    battle = (tac_battle *)tac_arena_alloc(arena, (uint32_t)sizeof(tac_battle), 16u);
    if (battle == NULL) {
        return NULL;
    }
    if (tac_battle_init(battle, defs, seed) != TAC_BATTLE_ERR_NONE) {
        tac_arena_reset(arena);
        return NULL;
    }
    return battle;
}

int tac_battle_init(tac_battle *battle, const tac_battle_defs *defs, uint32_t seed)
{
    const tac_map_def *map;
    int width;
    int height;
    int count;
    int i;
    int j;

    if (battle == NULL || defs == NULL || defs->map == NULL ||
        defs->terrains == NULL || defs->classes == NULL || defs->units == NULL ||
        defs->terrain_count == 0u || defs->class_count == 0u ||
        defs->unit_count == 0u) {
        return TAC_BATTLE_ERR_ARG;
    }
    if (seed == 0u) {
        return TAC_BATTLE_ERR_ARG;
    }
    map = defs->map;
    width = (int)map->width;
    height = (int)map->height;
    if (width <= 0 || height <= 0 || width > TAC_MAP_MAX_WIDTH ||
        height > TAC_MAP_MAX_HEIGHT || map->tile_size == 0u ||
        map->deployment_count == 0u || map->deployment_count > TAC_MAX_UNITS ||
        map->deployments == NULL || map->cells == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }

    memset(battle, 0, sizeof(*battle));
    battle->defs = defs;
    battle->width = (uint16_t)width;
    battle->height = (uint16_t)height;
    battle->tile_size = map->tile_size;
    battle->turn = 1u;
    battle->phase = TAC_PHASE_PLAYER;
    battle->result = TAC_RESULT_ONGOING;
    battle->rng = seed;
    battle->reach_unit = 0xFFu;
    battle->overlay_valid = 0u;

    count = width * height;
    for (i = 0; i < count; i++) {
        uint8_t terrain = map->cells[i];

        if (terrain >= defs->terrain_count) {
            return TAC_BATTLE_ERR_ARG;
        }
        battle->cells[i] = terrain;
        battle->tiles[i] =
            map->tiles != NULL ? map->tiles[i] : defs->terrains[terrain].tile_index;
    }

    battle->unit_count = map->deployment_count;
    for (i = 0; i < (int)map->deployment_count; i++) {
        const tac_deployment *dep = &map->deployments[i];
        tac_unit *unit = &battle->units[i];
        const tac_class_def *cls;
        int terrain;

        if ((int)dep->x >= width || (int)dep->y >= height ||
            dep->unit_def >= defs->unit_count) {
            return TAC_BATTLE_ERR_ARG;
        }
        if (tac_units_init(unit, defs, dep->unit_def, dep->x, dep->y,
                           dep->commander) != 0) {
            return TAC_BATTLE_ERR_ARG;
        }
        cls = &defs->classes[unit->class_index];
        terrain = battle->cells[(int)dep->y * width + (int)dep->x];
        if (defs->terrains[terrain].move_costs[cls->movement_type] == 0u) {
            return TAC_BATTLE_ERR_ARG;
        }
        for (j = 0; j < i; j++) {
            if (battle->units[j].x == dep->x && battle->units[j].y == dep->y) {
                return TAC_BATTLE_ERR_ARG;
            }
        }
    }

    tac_battle_check_objectives(battle);
    return TAC_BATTLE_ERR_NONE;
}

tac_grid tac_battle_grid(const tac_battle *battle)
{
    tac_grid grid;

    memset(&grid, 0, sizeof(grid));
    if (battle == NULL || battle->defs == NULL) {
        return grid;
    }
    grid.width = battle->width;
    grid.height = battle->height;
    grid.cells = battle->cells;
    grid.terrains = battle->defs->terrains;
    grid.terrain_count = battle->defs->terrain_count;
    return grid;
}

int tac_battle_terrain_index(const tac_battle *battle, int x, int y)
{
    int index;

    if (battle == NULL || battle->defs == NULL ||
        !tac_map_in_bounds((int)battle->width, (int)battle->height, x, y)) {
        return -1;
    }
    index = (int)battle->cells[y * (int)battle->width + x];
    if (index < 0 || index >= (int)battle->defs->terrain_count) {
        return -1;
    }
    return index;
}

const tac_terrain_def *tac_battle_terrain(const tac_battle *battle, int x, int y)
{
    int index = tac_battle_terrain_index(battle, x, y);

    return index < 0 ? NULL : &battle->defs->terrains[index];
}

int tac_battle_tile_index(const tac_battle *battle, int x, int y)
{
    if (battle == NULL || !tac_map_in_bounds((int)battle->width, (int)battle->height, x, y)) {
        return -1;
    }
    return (int)battle->tiles[y * (int)battle->width + x];
}

int tac_battle_unit_at(const tac_battle *battle, int x, int y)
{
    int i;

    if (battle == NULL) {
        return -1;
    }
    for (i = 0; i < (int)battle->unit_count; i++) {
        const tac_unit *unit = &battle->units[i];

        if (unit->alive && (int)unit->x == x && (int)unit->y == y) {
            return i;
        }
    }
    return -1;
}

void tac_battle_invalidate_overlay(tac_battle *battle)
{
    if (battle == NULL) {
        return;
    }
    battle->overlay_valid = 0u;
    battle->reach_unit = 0xFFu;
    memset(battle->overlay, 0, (size_t)((int)battle->width * (int)battle->height));
}

int tac_battle_refresh_reach(tac_battle *battle, int unit_index)
{
    tac_unit *unit;
    tac_grid grid;
    const tac_weapon_def *weapon;
    int width;
    int height;
    int count;
    int mov;
    int i;

    if (battle == NULL || battle->defs == NULL || unit_index < 0 ||
        unit_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    tac_battle_invalidate_overlay(battle);
    unit = &battle->units[unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (unit->acted || battle->result != TAC_RESULT_ONGOING ||
        unit->class_index >= battle->defs->class_count) {
        return TAC_BATTLE_ERR_STATE;
    }
    width = (int)battle->width;
    height = (int)battle->height;
    count = width * height;
    mov = (int)unit->stats[TAC_STAT_MOVEMENT];
    if (mov > 255) {
        mov = 255;
    }
    memset(battle->scratch, 0, (size_t)count);
    for (i = 0; i < (int)battle->unit_count; i++) {
        const tac_unit *other = &battle->units[i];
        int tile;

        if (i == unit_index || !other->alive) {
            continue;
        }
        tile = (int)other->y * width + (int)other->x;
        battle->scratch[tile] =
            (other->team == unit->team) ? TAC_TILE_ALLY : TAC_TILE_ENEMY;
    }

    grid = tac_battle_grid(battle);
    tac_map_reach(&grid, battle->scratch, unit->x, unit->y,
                  battle->defs->classes[unit->class_index].movement_type,
                  (uint8_t)mov, &battle->reach);

    for (i = 0; i < count; i++) {
        int x = i % width;
        int y = i / width;

        if (battle->reach.dist[i] == TAC_MAP_INF) {
            continue;
        }
        battle->overlay[i] |= TAC_OVERLAY_MOVE;
        if (tac_map_is_destination(&battle->reach, battle->scratch, width, height, x, y)) {
            battle->overlay[i] |= TAC_OVERLAY_DEST;
        }
    }

    weapon = tac_unit_weapon_def(battle->defs, unit);
    if (weapon != NULL) {
        memset(battle->scratch, 0, (size_t)count);
        for (i = 0; i < count; i++) {
            if ((battle->overlay[i] & TAC_OVERLAY_DEST) != 0u) {
                tac_map_attack_tiles(width, height, i % width, i / width,
                                     weapon->min_range, weapon->max_range,
                                     battle->scratch);
            }
        }
        for (i = 0; i < count; i++) {
            if (battle->scratch[i] != 0u &&
                (battle->overlay[i] & TAC_OVERLAY_MOVE) == 0u) {
                battle->overlay[i] |= TAC_OVERLAY_THREAT;
            }
        }
    }
    battle->reach_unit = (uint8_t)unit_index;
    battle->overlay_valid = 1u;
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_can_move_to(tac_battle *battle, int unit_index, int x, int y)
{
    tac_unit *unit;
    int err;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (unit->acted || unit->moved || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    if (!tac_map_in_bounds((int)battle->width, (int)battle->height, x, y)) {
        return TAC_BATTLE_ERR_DEST;
    }
    if (!battle->overlay_valid || battle->reach_unit != (uint8_t)unit_index) {
        err = tac_battle_refresh_reach(battle, unit_index);
        if (err != TAC_BATTLE_ERR_NONE) {
            return err;
        }
    }
    if ((battle->overlay[y * (int)battle->width + x] & TAC_OVERLAY_DEST) == 0u) {
        return TAC_BATTLE_ERR_DEST;
    }
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_move_unit(tac_battle *battle, int unit_index, int x, int y)
{
    tac_unit *unit;
    int err;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (unit->acted || unit->moved || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    err = tac_battle_refresh_reach(battle, unit_index);
    if (err != TAC_BATTLE_ERR_NONE) {
        return err;
    }
    if (!tac_map_in_bounds((int)battle->width, (int)battle->height, x, y) ||
        (battle->overlay[y * (int)battle->width + x] & TAC_OVERLAY_DEST) == 0u) {
        return TAC_BATTLE_ERR_DEST;
    }
    unit->origin_x = unit->x;
    unit->origin_y = unit->y;
    unit->x = (uint8_t)x;
    unit->y = (uint8_t)y;
    unit->moved = 1u;
    tac_battle_invalidate_overlay(battle);
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_cancel_move(tac_battle *battle, int unit_index)
{
    tac_unit *unit;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (unit->acted || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    if (unit->moved) {
        unit->x = unit->origin_x;
        unit->y = unit->origin_y;
        unit->moved = 0u;
    }
    unit->acted = 0u;
    tac_battle_invalidate_overlay(battle);
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_wait(tac_battle *battle, int unit_index)
{
    tac_unit *unit;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (unit->acted || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    unit->acted = 1u;
    unit->moved = 0u;
    tac_battle_invalidate_overlay(battle);
    tac_battle_check_objectives(battle);
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_usable_items(const tac_battle *battle, int unit_index,
                            int *out_inventory, int cap)
{
    const tac_unit *unit;
    int count = 0;
    int i;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return 0;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive || unit->acted || battle->result != TAC_RESULT_ONGOING ||
        unit->hp >= unit->stats[TAC_STAT_HP]) {
        return 0;
    }
    for (i = 0; i < (int)unit->inv_count; i++) {
        const tac_item_def *item;

        if (unit->inv_kind[i] != TAC_INV_ITEM || unit->inv_uses[i] == 0u) {
            continue;
        }
        item = tac_inventory_item_def(battle->defs, unit, i);
        if (item == NULL || item->heal_amount <= 0) {
            continue;
        }
        if (out_inventory != NULL && count < cap) {
            out_inventory[count] = i;
        }
        count++;
    }
    return count;
}

int tac_battle_use_item(tac_battle *battle, int unit_index, int inv_index,
                        tac_battle_event *events, int event_cap, int *io_count)
{
    tac_unit *unit;
    const tac_item_def *item;
    int healed;
    int event_count = io_count != NULL ? *io_count : 0;
    uint8_t item_def;

    if (battle == NULL || unit_index < 0 || unit_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    unit = &battle->units[unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (unit->acted || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    if (inv_index < 0 || inv_index >= (int)unit->inv_count ||
        unit->inv_kind[inv_index] != TAC_INV_ITEM || unit->inv_uses[inv_index] == 0u) {
        return TAC_BATTLE_ERR_ITEM;
    }
    item = tac_inventory_item_def(battle->defs, unit, inv_index);
    if (item == NULL || unit->hp >= unit->stats[TAC_STAT_HP]) {
        return TAC_BATTLE_ERR_ITEM;
    }
    healed = (int)item->heal_amount;
    if (healed > (int)unit->stats[TAC_STAT_HP] - (int)unit->hp) {
        healed = (int)unit->stats[TAC_STAT_HP] - (int)unit->hp;
    }
    if (healed <= 0) {
        return TAC_BATTLE_ERR_ITEM;
    }
    item_def = unit->inv_def[inv_index];
    unit->hp = (int16_t)(unit->hp + healed);
    unit->inv_uses[inv_index]--;
    if (unit->inv_uses[inv_index] == 0u) {
        tac_inventory_remove(unit, inv_index);
    }
    unit->acted = 1u;
    unit->moved = 0u;
    tac_battle_invalidate_overlay(battle);
    tac_events_push(events, event_cap, &event_count, (tac_battle_event){
        .type = TAC_EV_ITEM_USED,
        .actor = (uint8_t)unit_index,
        .item_def = item_def,
        .value = (int16_t)healed,
        .extra = unit->hp
    });
    if (io_count != NULL) {
        *io_count = event_count;
    }
    tac_battle_check_objectives(battle);
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_valid_targets(const tac_battle *battle, int attacker,
                             int *out_units, int cap)
{
    int found[TAC_MAX_UNITS];
    int count = 0;
    int i;
    int j;

    if (battle == NULL || attacker < 0 || attacker >= (int)battle->unit_count ||
        attacker >= TAC_MAX_UNITS) {
        return 0;
    }
    for (i = 0; i < (int)battle->unit_count; i++) {
        if (tac_battle_can_attack(battle, attacker, i)) {
            int key = (int)battle->units[i].y * (int)battle->width + (int)battle->units[i].x;

            j = count;
            while (j > 0) {
                int prev = found[j - 1];
                const tac_unit *pu = &battle->units[prev];
                int prev_key = (int)pu->y * (int)battle->width + (int)pu->x;

                if (prev_key <= key) {
                    break;
                }
                found[j] = found[j - 1];
                j--;
            }
            found[j] = i;
            count++;
        }
    }
    if (out_units != NULL) {
        for (i = 0; i < count && i < cap; i++) {
            out_units[i] = found[i];
        }
    }
    return count;
}

int tac_battle_can_attack(const tac_battle *battle, int attacker, int defender)
{
    tac_combat_preview preview;

    if (tac_combat_get_preview(battle, attacker, defender, &preview) != TAC_BATTLE_ERR_NONE) {
        return 0;
    }
    return preview.valid != 0u;
}

int tac_battle_check_objectives(tac_battle *battle)
{
    int i;
    int player_alive = 0;
    int enemy_alive = 0;
    int player_commanders = 0;
    int player_commander_dead = 0;
    int enemy_commanders = 0;
    int enemy_commander_alive = 0;
    int victory = 0;
    int defeat = 0;

    if (battle == NULL || battle->defs == NULL || battle->defs->map == NULL) {
        return TAC_RESULT_ONGOING;
    }
    if (battle->result != TAC_RESULT_ONGOING) {
        return (int)battle->result;
    }
    for (i = 0; i < (int)battle->unit_count; i++) {
        const tac_unit *unit = &battle->units[i];

        if (unit->team == TAC_TEAM_PLAYER) {
            if (unit->alive) {
                player_alive++;
            }
            if (unit->commander) {
                player_commanders++;
                if (!unit->alive) {
                    player_commander_dead = 1;
                }
            }
        } else {
            if (unit->alive) {
                enemy_alive++;
            }
            if (unit->commander) {
                enemy_commanders++;
                if (unit->alive) {
                    enemy_commander_alive = 1;
                }
            }
        }
    }

    switch ((tac_defeat_condition)battle->defs->map->defeat) {
    case TAC_DEFEAT_ALL_PLAYERS_DEFEATED:
        defeat = player_alive == 0;
        break;
    case TAC_DEFEAT_PLAYER_COMMANDER_DEFEATED:
        defeat = player_commanders > 0 && player_commander_dead;
        break;
    default:
        defeat = 0;
        break;
    }
    switch ((tac_victory_condition)battle->defs->map->victory) {
    case TAC_VICTORY_DEFEAT_ALL_ENEMIES:
        victory = enemy_alive == 0;
        break;
    case TAC_VICTORY_DEFEAT_ENEMY_COMMANDER:
        victory = enemy_commanders > 0 && !enemy_commander_alive;
        break;
    default:
        victory = 0;
        break;
    }

    if (defeat) {
        battle->result = TAC_RESULT_DEFEAT;
    } else if (victory) {
        battle->result = TAC_RESULT_VICTORY;
    }
    return (int)battle->result;
}

int tac_battle_end_player_phase(tac_battle *battle, tac_battle_event *events,
                                int event_cap, int *io_count)
{
    int i;
    int event_count = io_count != NULL ? *io_count : 0;

    if (battle == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }
    if (battle->phase != TAC_PHASE_PLAYER || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    for (i = 0; i < (int)battle->unit_count; i++) {
        tac_unit *unit = &battle->units[i];

        if (unit->alive && unit->team == TAC_TEAM_PLAYER) {
            unit->acted = 1u;
            unit->moved = 0u;
        }
    }
    tac_battle_invalidate_overlay(battle);
    if (tac_battle_check_objectives(battle) == TAC_RESULT_ONGOING) {
        battle->phase = TAC_PHASE_ENEMY;
        tac_events_push(events, event_cap, &event_count, (tac_battle_event){
            .type = TAC_EV_PHASE_CHANGED,
            .value = (int16_t)TAC_PHASE_ENEMY,
            .extra = (int16_t)battle->turn
        });
    }
    if (io_count != NULL) {
        *io_count = event_count;
    }
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_start_player_phase(tac_battle *battle, tac_battle_event *events,
                                  int event_cap, int *io_count)
{
    int i;
    int event_count = io_count != NULL ? *io_count : 0;

    if (battle == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }
    if (battle->phase != TAC_PHASE_ENEMY || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }
    battle->turn = (uint16_t)(battle->turn + 1u);
    battle->phase = TAC_PHASE_PLAYER;
    for (i = 0; i < (int)battle->unit_count; i++) {
        tac_unit *unit = &battle->units[i];

        if (unit->alive) {
            unit->acted = 0u;
            unit->moved = 0u;
        }
    }
    tac_battle_invalidate_overlay(battle);
    tac_battle_check_objectives(battle);
    tac_events_push(events, event_cap, &event_count, (tac_battle_event){
        .type = TAC_EV_PHASE_CHANGED,
        .value = (int16_t)TAC_PHASE_PLAYER,
        .extra = (int16_t)battle->turn
    });
    if (io_count != NULL) {
        *io_count = event_count;
    }
    return TAC_BATTLE_ERR_NONE;
}

int tac_battle_next_enemy(const tac_battle *battle)
{
    int i;

    if (battle == NULL || battle->phase != TAC_PHASE_ENEMY ||
        battle->result != TAC_RESULT_ONGOING) {
        return -1;
    }
    for (i = 0; i < (int)battle->unit_count; i++) {
        const tac_unit *unit = &battle->units[i];

        if (unit->alive && unit->team == TAC_TEAM_ENEMY && !unit->acted) {
            return i;
        }
    }
    return -1;
}

int tac_battle_snapshot_save(const tac_battle *battle, tac_battle_snapshot *out)
{
    if (battle == NULL || out == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }
    memset(out, 0, sizeof(*out));
    out->turn = battle->turn;
    out->phase = battle->phase;
    out->result = battle->result;
    out->unit_count = battle->unit_count;
    out->rng = battle->rng;
    memcpy(out->units, battle->units, sizeof(out->units));
    return TAC_BATTLE_ERR_NONE;
}

static int snapshot_unit_valid(const tac_battle *battle, const tac_unit *unit)
{
    const tac_battle_defs *defs = battle->defs;
    const tac_unit_def *def;
    int i;

    if (unit->def_index >= defs->unit_count ||
        unit->class_index >= defs->class_count || unit->alive > 1u ||
        unit->acted > 1u || unit->moved > 1u || unit->commander > 1u) {
        return 0;
    }
    def = &defs->units[unit->def_index];
    if (unit->class_index != def->class_index || unit->team != def->team ||
        unit->team > TAC_TEAM_ENEMY) {
        return 0;
    }
    if (unit->level < 1u || unit->level > 20u || unit->xp > 99u) {
        return 0;
    }
    if (!tac_map_in_bounds((int)battle->width, (int)battle->height, unit->x, unit->y) ||
        !tac_map_in_bounds((int)battle->width, (int)battle->height,
                           unit->origin_x, unit->origin_y)) {
        return 0;
    }
    for (i = 0; i < TAC_STAT_COUNT; i++) {
        int16_t value = unit->stats[i];

        if (value > 999 || value < 0) {
            return 0;
        }
        if ((i == TAC_STAT_HP || i == TAC_STAT_MOVEMENT) && value < 1) {
            return 0;
        }
    }
    if (unit->hp < 0 || unit->hp > unit->stats[TAC_STAT_HP] ||
        (unit->alive && unit->hp == 0)) {
        return 0;
    }
    if (unit->inv_count > TAC_MAX_INVENTORY) {
        return 0;
    }
    for (i = 0; i < (int)unit->inv_count; i++) {
        if (unit->inv_kind[i] == TAC_INV_WEAPON) {
            if (unit->inv_def[i] >= defs->weapon_count ||
                unit->inv_uses[i] == 0u ||
                unit->inv_uses[i] > defs->weapons[unit->inv_def[i]].uses) {
                return 0;
            }
        } else if (unit->inv_kind[i] == TAC_INV_ITEM) {
            if (unit->inv_def[i] >= defs->item_count ||
                unit->inv_uses[i] == 0u ||
                unit->inv_uses[i] > defs->items[unit->inv_def[i]].uses) {
                return 0;
            }
        } else {
            return 0;
        }
    }
    for (i = (int)unit->inv_count; i < TAC_MAX_INVENTORY; i++) {
        if (unit->inv_kind[i] != 0u || unit->inv_def[i] != 0u ||
            unit->inv_uses[i] != 0u) {
            return 0;
        }
    }
    if (unit->equipment != TAC_NO_INDEX) {
        int eq = (int)unit->equipment;

        if (eq < 0 || eq >= (int)unit->inv_count ||
            unit->inv_kind[eq] != TAC_INV_WEAPON ||
            !tac_unit_weapon_compatible(defs, unit, unit->inv_def[eq])) {
            return 0;
        }
    }
    return 1;
}

int tac_battle_snapshot_restore(tac_battle *battle, const tac_battle_snapshot *snap)
{
    int i;
    int j;

    if (battle == NULL || snap == NULL || battle->defs == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }
    if (snap->unit_count != battle->unit_count ||
        snap->phase > (uint8_t)TAC_PHASE_ENEMY ||
        snap->result > (uint8_t)TAC_RESULT_DEFEAT || snap->turn == 0u || snap->rng == 0u) {
        return TAC_BATTLE_ERR_STATE;
    }
    for (i = 0; i < (int)snap->unit_count; i++) {
        if (!snapshot_unit_valid(battle, &snap->units[i])) {
            return TAC_BATTLE_ERR_STATE;
        }
        if (snap->units[i].alive) {
            for (j = 0; j < i; j++) {
                if (snap->units[j].alive && snap->units[j].x == snap->units[i].x &&
                    snap->units[j].y == snap->units[i].y) {
                    return TAC_BATTLE_ERR_STATE;
                }
            }
        }
    }
    battle->turn = snap->turn;
    battle->phase = snap->phase;
    battle->result = snap->result;
    battle->rng = snap->rng;
    memcpy(battle->units, snap->units, sizeof(battle->units));
    tac_battle_invalidate_overlay(battle);
    return TAC_BATTLE_ERR_NONE;
}
