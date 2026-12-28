#include "tactica/ai.h"

#include <stddef.h>
#include <string.h>

#include "tactica/combat.h"

static int attack_candidate_better(int score, int target, int cost, int tile,
                                   int best_score, int best_target, int best_cost,
                                   int best_tile)
{
    if (score != best_score) {
        return score > best_score;
    }
    if (target != best_target) {
        return target < best_target;
    }
    if (cost != best_cost) {
        return cost < best_cost;
    }
    return tile < best_tile;
}

static int move_candidate_better(int field, int defense, int cost, int tile,
                                 int best_field, int best_defense, int best_cost,
                                 int best_tile)
{
    if (field != best_field) {
        return field < best_field;
    }
    if (defense != best_defense) {
        return defense > best_defense;
    }
    if (cost != best_cost) {
        return cost < best_cost;
    }
    return tile < best_tile;
}

int tac_ai_plan_action(tac_battle *battle, int enemy_index, tac_ai_plan *plan)
{
    tac_unit *unit;
    const tac_weapon_def *weapon;
    tac_grid grid;
    int width;
    int height;
    int count;
    int i;
    int t;
    int err;
    int found_attack = 0;
    int best_score = 0;
    int best_target = 0;
    int best_cost = 0;
    int best_tile = 0;
    int best_field = TAC_MAP_INF;
    int best_defense = 0;
    int steps;

    if (battle == NULL || plan == NULL || enemy_index < 0 ||
        enemy_index >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    memset(plan, 0, sizeof(*plan));
    plan->unit_index = (uint8_t)enemy_index;
    plan->target = TAC_AI_NO_TARGET;
    unit = &battle->units[enemy_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (battle->phase != TAC_PHASE_ENEMY || unit->team != TAC_TEAM_ENEMY ||
        unit->acted || battle->result != TAC_RESULT_ONGOING) {
        return TAC_BATTLE_ERR_STATE;
    }

    err = tac_battle_refresh_reach(battle, enemy_index);
    if (err != TAC_BATTLE_ERR_NONE) {
        return err;
    }
    width = (int)battle->width;
    height = (int)battle->height;
    count = width * height;

    weapon = tac_unit_weapon_def(battle->defs, unit);
    if (weapon != NULL) {
        for (i = 0; i < count; i++) {
            int px;
            int py;
            int cost;

            if ((battle->overlay[i] & TAC_OVERLAY_DEST) == 0u) {
                continue;
            }
            px = i % width;
            py = i / width;
            cost = (int)battle->reach.dist[i];
            for (t = 0; t < (int)battle->unit_count; t++) {
                const tac_unit *target = &battle->units[t];
                tac_combat_preview preview;
                int score;

                if (!target->alive || target->team != TAC_TEAM_PLAYER) {
                    continue;
                }
                if (!tac_map_attack_range(px, py, target->x, target->y,
                                           weapon->min_range, weapon->max_range)) {
                    continue;
                }
                if (tac_combat_preview_at(battle, enemy_index, t, px, py, &preview) !=
                        TAC_BATTLE_ERR_NONE ||
                    !preview.valid) {
                    continue;
                }
                if (preview.damage == 0 && !preview.kills) {
                    continue;
                }
                score = 4 * (((int)preview.damage * (int)preview.hit) / 100);
                if (preview.kills) {
                    score += 1000;
                }
                if (preview.has_counter) {
                    score -= 3 * (((int)preview.counter_damage *
                                   (int)preview.counter_hit) /
                                  100);
                }
                if (!found_attack ||
                    attack_candidate_better(score, t, cost, i, best_score,
                                            best_target, best_cost, best_tile)) {
                    found_attack = 1;
                    best_score = score;
                    best_target = t;
                    best_cost = cost;
                    best_tile = i;
                }
            }
        }
    }

    if (found_attack) {
        plan->attacked = 1u;
        plan->target = (uint8_t)best_target;
        plan->dest_x = (uint8_t)(best_tile % width);
        plan->dest_y = (uint8_t)(best_tile / width);
    } else {
        int found_move = 0;
        int move_tile = 0;

        memset(battle->scratch, 0, (size_t)count);
        for (i = 0; i < (int)battle->unit_count; i++) {
            const tac_unit *other = &battle->units[i];

            if (other->alive && other->team == TAC_TEAM_PLAYER) {
                battle->scratch[(int)other->y * width + (int)other->x] = 1u;
            }
        }
        grid = tac_battle_grid(battle);
        tac_map_distance_field(&grid, battle->scratch,
                               battle->defs->classes[unit->class_index].movement_type,
                               battle->field, &battle->reach.heap);
        for (i = 0; i < count; i++) {
            const tac_terrain_def *terrain;
            int defense;
            int field;
            int cost;

            if ((battle->overlay[i] & TAC_OVERLAY_DEST) == 0u) {
                continue;
            }
            terrain = tac_battle_terrain(battle, i % width, i / width);
            defense = terrain != NULL ? (int)terrain->defense_bonus : 0;
            field = (int)battle->field[i];
            cost = (int)battle->reach.dist[i];
            if (!found_move ||
                move_candidate_better(field, defense, cost, i, best_field,
                                      best_defense, best_cost, move_tile)) {
                found_move = 1;
                best_field = field;
                best_defense = defense;
                best_cost = cost;
                move_tile = i;
            }
        }
        if (!found_move) {
            return TAC_BATTLE_ERR_STATE;
        }
        plan->dest_x = (uint8_t)(move_tile % width);
        plan->dest_y = (uint8_t)(move_tile / width);
    }

    steps = tac_map_path(&battle->reach, width, height, unit->x, unit->y,
                         plan->dest_x, plan->dest_y, battle->field,
                         TAC_MAP_MAX_TILES);
    if (steps <= 0 || steps > TAC_AI_MAX_PATH) {
        return TAC_BATTLE_ERR_STATE;
    }
    plan->path_len = (uint8_t)steps;
    for (i = 0; i < steps; i++) {
        plan->path_x[i] = (uint8_t)(battle->field[i] % (uint16_t)width);
        plan->path_y[i] = (uint8_t)(battle->field[i] / (uint16_t)width);
    }
    return TAC_BATTLE_ERR_NONE;
}

int tac_ai_execute(tac_battle *battle, const tac_ai_plan *plan,
                   tac_battle_event *events, int event_cap, int *io_count)
{
    tac_unit *unit;
    int count = io_count != NULL ? *io_count : 0;
    int dest_x;
    int dest_y;
    int err;

    if (battle == NULL || plan == NULL ||
        plan->unit_index >= (uint8_t)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    unit = &battle->units[plan->unit_index];
    if (!unit->alive) {
        return TAC_BATTLE_ERR_UNIT;
    }
    if (battle->phase != TAC_PHASE_ENEMY || unit->team != TAC_TEAM_ENEMY ||
        unit->acted || battle->result != TAC_RESULT_ONGOING || plan->path_len == 0u) {
        return TAC_BATTLE_ERR_STATE;
    }
    if (plan->path_x[0] != unit->x || plan->path_y[0] != unit->y) {
        return TAC_BATTLE_ERR_STATE;
    }
    dest_x = (int)plan->path_x[plan->path_len - 1u];
    dest_y = (int)plan->path_y[plan->path_len - 1u];
    if (dest_x != (int)plan->dest_x || dest_y != (int)plan->dest_y) {
        return TAC_BATTLE_ERR_STATE;
    }
    if (plan->attacked) {
        tac_combat_preview preview;

        if (plan->target >= (uint8_t)battle->unit_count ||
            tac_combat_preview_at(battle, plan->unit_index, plan->target, dest_x,
                                  dest_y, &preview) != TAC_BATTLE_ERR_NONE ||
            !preview.valid) {
            return TAC_BATTLE_ERR_RANGE;
        }
    }

    if (dest_x != (int)unit->x || dest_y != (int)unit->y) {
        err = tac_battle_move_unit(battle, plan->unit_index, dest_x, dest_y);
        if (err != TAC_BATTLE_ERR_NONE) {
            return err;
        }
    }
    if (plan->attacked) {
        err = tac_combat_resolve(battle, plan->unit_index, plan->target, events,
                                 event_cap, &count);
    } else {
        err = tac_battle_wait(battle, plan->unit_index);
    }
    if (err != TAC_BATTLE_ERR_NONE) {
        if (io_count != NULL) {
            *io_count = count;
        }
        return err;
    }
    tac_events_push(events, event_cap, &count, (tac_battle_event){
        .type = TAC_EV_AI_ACTION_DONE,
        .actor = plan->unit_index,
        .target = plan->attacked ? plan->target : TAC_AI_NO_TARGET,
        .flags = plan->attacked ? TAC_EV_FLAG_ATTACKED : 0u
    });
    if (io_count != NULL) {
        *io_count = count;
    }
    return TAC_BATTLE_ERR_NONE;
}

int tac_ai_take_action(tac_battle *battle, int enemy_index, tac_ai_plan *plan,
                       tac_battle_event *events, int event_cap, int *io_count)
{
    int err;

    err = tac_ai_plan_action(battle, enemy_index, plan);
    if (err != TAC_BATTLE_ERR_NONE) {
        return err;
    }
    return tac_ai_execute(battle, plan, events, event_cap, io_count);
}
