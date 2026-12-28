#include <stdio.h>
#include <string.h>

#include "m2_fixture.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "ai test failed: %s (line %d)\n", (message),       \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

/* Runtime unit indices in the fixture battle. */
#define U_RIN 0
#define U_TOMA 1
#define U_RAIDER_A 2
#define U_RAIDER_B 3
#define U_ARCHER 4

static tac_battle g_battle;
static uint8_t g_cells[FX_TILES];
static uint8_t g_tiles[FX_TILES];

static int fresh_enemy_phase(void)
{
    int i;

    if (fx_init(&g_battle, g_cells, g_tiles) != 0) {
        return -1;
    }
    g_battle.phase = TAC_PHASE_ENEMY;
    for (i = 0; i < (int)g_battle.unit_count; i++) {
        g_battle.units[i].acted = 0u;
    }
    return 0;
}

static void put_terrain(int x, int y, uint8_t terrain)
{
    g_cells[y * FX_WIDTH + x] = terrain;
    g_battle.cells[y * FX_WIDTH + x] = terrain;
    g_battle.tiles[y * FX_WIDTH + x] = terrain;
}

static void place_pair(int rin_x, int rin_y, int toma_x, int toma_y)
{
    fx_place(&g_battle, U_RIN, rin_x, rin_y);
    fx_place(&g_battle, U_TOMA, toma_x, toma_y);
}

/* Move unused enemies to the top-right corner and mark them acted. */
static void park_other_enemies(int active)
{
    static const int park_y[5] = { 0, 1, 2, 3, 4 };
    int i;

    for (i = U_RAIDER_A; i <= U_ARCHER; i++) {
        if (i == active) {
            continue;
        }
        fx_place(&g_battle, i, 15, park_y[i]);
        g_battle.units[i].acted = 1u;
    }
}

static int test_attack_scoring_and_choice(void)
{
    tac_ai_plan plan;
    tac_combat_preview pv;
    uint32_t rng_before;

    /* Raider at 8,8. Rin at 4,8 and Toma at 11,8. */
    CHECK(fresh_enemy_phase() == 0, "init scoring scenario");
    place_pair(4, 8, 11, 8);
    fx_place(&g_battle, U_RAIDER_A, 8, 8);
    park_other_enemies(U_RAIDER_A);

    CHECK(tac_combat_preview_at(&g_battle, U_RAIDER_A, U_RIN, 5, 8, &pv) ==
              TAC_BATTLE_ERR_NONE,
          "preview vs Rin");
    CHECK(pv.valid && pv.damage == 10 && pv.hit == 65 && pv.crit == 0 &&
              pv.kills == 0,
          "Rin primary numbers: dmg 10 hit 65 crit 0 no kill");
    CHECK(pv.has_counter && pv.counter_damage == 8 && pv.counter_hit == 100,
          "Rin counter numbers: dmg 8 hit 100");
    CHECK(tac_combat_preview_at(&g_battle, U_RAIDER_A, U_TOMA, 10, 8, &pv) ==
              TAC_BATTLE_ERR_NONE,
          "preview vs Toma");
    CHECK(pv.valid && pv.damage == 7 && pv.hit == 73 && pv.kills == 0,
          "Toma primary numbers: dmg 7 hit 73");
    CHECK(pv.has_counter && pv.counter_damage == 13 && pv.counter_hit == 75,
          "Toma counter numbers: dmg 13 hit 75");

    /* Scores: Rin 4*6 - 3*8 = 0; Toma 4*5 - 3*9 = -7 -> Rin wins. */
    rng_before = g_battle.rng;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan scoring scenario");
    CHECK(g_battle.rng == rng_before, "planning does not change RNG");
    CHECK(plan.unit_index == U_RAIDER_A, "plan unit index");
    CHECK(plan.attacked == 1u, "raider attacks");
    CHECK(plan.target == U_RIN, "higher score target Rin selected");
    CHECK(plan.dest_x == 5u && plan.dest_y == 8u, "cheapest attack tile 5,8");
    CHECK(plan.path_len == 4u, "path 8,8 to 5,8 has 4 tiles");
    CHECK(plan.path_x[0] == 8u && plan.path_y[0] == 8u, "path starts at unit");
    CHECK(plan.path_x[3] == 5u && plan.path_y[3] == 8u, "path ends at destination");

    /* Kill preference: Toma at 6 HP turns the Toma candidate into a kill
       (score 20 + 1000 - 27 = 993 vs 0). */
    CHECK(fresh_enemy_phase() == 0, "init kill scenario");
    place_pair(4, 8, 11, 8);
    fx_place(&g_battle, U_RAIDER_A, 8, 8);
    park_other_enemies(U_RAIDER_A);
    g_battle.units[U_TOMA].hp = 6;
    CHECK(tac_combat_preview_at(&g_battle, U_RAIDER_A, U_TOMA, 10, 8, &pv) ==
              TAC_BATTLE_ERR_NONE,
          "preview kill target");
    CHECK(pv.valid && pv.kills == 1u, "Toma at 6 HP is a kill");
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan kill scenario");
    CHECK(plan.attacked == 1u && plan.target == U_TOMA,
          "kill bonus selects Toma");
    CHECK(plan.dest_x == 10u && plan.dest_y == 8u, "kill destination 10,8");
    CHECK(plan.path_len == 3u, "path 8,8 to 10,8 has 3 tiles");

    /* Counter penalty: make both targets identical on offense (dmg 10, hit 65)
       and unarm Rin so only Toma can counter. Scores: Rin 24, Toma 24 - 27. */
    CHECK(fresh_enemy_phase() == 0, "init counter-penalty scenario");
    place_pair(4, 8, 11, 8);
    fx_place(&g_battle, U_RAIDER_A, 8, 8);
    park_other_enemies(U_RAIDER_A);
    g_battle.units[U_RIN].equipment = TAC_NO_INDEX;
    g_battle.units[U_TOMA].stats[TAC_STAT_DEFENSE] = 4;
    g_battle.units[U_TOMA].stats[TAC_STAT_SPEED] = 7;
    g_battle.units[U_TOMA].stats[TAC_STAT_LUCK] = 4;
    CHECK(tac_combat_preview_at(&g_battle, U_RAIDER_A, U_RIN, 5, 8, &pv) ==
              TAC_BATTLE_ERR_NONE,
          "preview unarmed Rin");
    CHECK(pv.valid && pv.damage == 10 && pv.hit == 65 && pv.has_counter == 0u,
          "unarmed Rin has no counter");
    CHECK(tac_combat_preview_at(&g_battle, U_RAIDER_A, U_TOMA, 10, 8, &pv) ==
              TAC_BATTLE_ERR_NONE,
          "preview armed Toma");
    CHECK(pv.valid && pv.damage == 10 && pv.hit == 65 && pv.has_counter == 1u,
          "armed Toma has a counter with equal primary numbers");
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan counter-penalty scenario");
    CHECK(plan.attacked == 1u && plan.target == U_RIN,
          "target without counter is preferred");
    CHECK(plan.dest_x == 5u && plan.dest_y == 8u, "counter-penalty destination 5,8");
    return 0;
}

static int test_tie_breaks(void)
{
    tac_ai_plan plan;

    /* Tie-break 1: lower target runtime index. Both targets identical, both
       adjacent to the raider's own tile (stay destination, cost 0). */
    CHECK(fresh_enemy_phase() == 0, "init target-index tie");
    place_pair(4, 8, 4, 10);
    fx_place(&g_battle, U_RAIDER_A, 4, 9);
    park_other_enemies(U_RAIDER_A);
    g_battle.units[U_RIN].equipment = TAC_NO_INDEX;
    g_battle.units[U_TOMA].equipment = TAC_NO_INDEX;
    g_battle.units[U_TOMA].stats[TAC_STAT_DEFENSE] = 4;
    g_battle.units[U_TOMA].stats[TAC_STAT_SPEED] = 7;
    g_battle.units[U_TOMA].stats[TAC_STAT_LUCK] = 4;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan target-index tie");
    CHECK(plan.attacked == 1u && plan.target == U_RIN,
          "lower target runtime index wins identical score");
    CHECK(plan.dest_x == 4u && plan.dest_y == 9u, "stay destination on target tie");
    CHECK(plan.path_len == 1u && plan.path_x[0] == 4u && plan.path_y[0] == 9u,
          "stay path is the unit tile");

    /* Tie-break 2: lower move cost to P. Archer (bow range exactly 2) at 8,8
       attacks Toma at 8,5 from range-2 tiles. Reachable attack tiles are
       8,7 (cost 2), 7,6 (cost 3), 9,6 (cost 3): 8,7 is cheapest. */
    CHECK(fresh_enemy_phase() == 0, "init cost tie");
    place_pair(14, 1, 8, 5);
    fx_place(&g_battle, U_ARCHER, 8, 8);
    park_other_enemies(U_ARCHER);
    g_battle.units[U_ARCHER].acted = 0u;
    CHECK(tac_ai_plan_action(&g_battle, U_ARCHER, &plan) == TAC_BATTLE_ERR_NONE,
          "plan cost tie");
    CHECK(plan.attacked == 1u && plan.target == U_TOMA, "archer attacks Toma");
    CHECK(plan.dest_x == 8u && plan.dest_y == 7u, "lowest move cost tile 8,7");
    CHECK(plan.path_len == 2u, "path 8,8 to 8,7 has 2 tiles");
    CHECK(plan.path_x[0] == 8u && plan.path_y[0] == 8u, "cost path starts at unit");
    CHECK(plan.path_x[1] == 8u && plan.path_y[1] == 7u, "cost path ends at 8,7");

    /* Tie-break 3: lower destination tile index. Blocking 8,7 leaves 7,6
       (tile index 103) and 9,6 (tile index 105) at equal cost 3 and score. */
    CHECK(fresh_enemy_phase() == 0, "init tile-index tie");
    place_pair(14, 1, 8, 5);
    fx_place(&g_battle, U_ARCHER, 8, 8);
    park_other_enemies(U_ARCHER);
    g_battle.units[U_ARCHER].acted = 0u;
    put_terrain(8, 7, FX_WATER);
    CHECK(tac_ai_plan_action(&g_battle, U_ARCHER, &plan) == TAC_BATTLE_ERR_NONE,
          "plan tile-index tie");
    CHECK(plan.attacked == 1u && plan.target == U_TOMA, "archer still attacks Toma");
    CHECK(plan.dest_x == 7u && plan.dest_y == 6u,
          "lower tile index 7,6 wins over 9,6");
    CHECK(plan.path_len == 4u, "path 8,8 to 7,6 has 4 tiles");
    CHECK(plan.path_x[0] == 8u && plan.path_y[0] == 8u, "tile path starts at unit");
    CHECK(plan.path_x[3] == 7u && plan.path_y[3] == 6u, "tile path ends at 7,6");
    return 0;
}

static int test_useless_attack_ignored(void)
{
    tac_ai_plan plan;
    tac_combat_preview pv;
    uint32_t rng_before = 0u;

    CHECK(fresh_enemy_phase() == 0, "init useless attack");
    place_pair(7, 8, 15, 11);
    fx_place(&g_battle, U_RAIDER_A, 8, 8);
    park_other_enemies(U_RAIDER_A);
    g_battle.units[U_RIN].stats[TAC_STAT_DEFENSE] = 50;

    CHECK(tac_combat_preview_at(&g_battle, U_RAIDER_A, U_RIN, 8, 8, &pv) ==
              TAC_BATTLE_ERR_NONE,
          "preview zero-damage attack");
    CHECK(pv.valid && pv.damage == 0 && pv.kills == 0u,
          "zero damage and no kill is a useless attack");
    rng_before = g_battle.rng;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan falls back to movement");
    CHECK(g_battle.rng == rng_before, "fallback plan keeps RNG");
    CHECK(plan.attacked == 0u && plan.target == TAC_AI_NO_TARGET,
          "useless attack is not chosen");
    /* Staying at 8,8 has distance 1 to Rin and move cost 0; every tile with
       distance 1 has the same terrain and a higher or equal move cost. */
    CHECK(plan.dest_x == 8u && plan.dest_y == 8u, "stays at best distance-field tile");
    CHECK(plan.path_len == 1u, "stay path has one tile");
    return 0;
}

static int test_distance_field_movement(void)
{
    tac_ai_plan plan;
    uint32_t rng_before;

    /* Plain map. Raider at 4,3, Rin at 7,7, Toma far away. With move 5 the
       smallest reachable distance-field value toward Rin is 2, reached at
       cost 5 by 4,8 (index 132), 5,7 (117), 6,6 (102) and 7,5 (87). */
    CHECK(fresh_enemy_phase() == 0, "init distance-field move");
    place_pair(7, 7, 13, 11);
    fx_place(&g_battle, U_RAIDER_A, 4, 3);
    park_other_enemies(U_RAIDER_A);
    rng_before = g_battle.rng;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan distance-field move");
    CHECK(g_battle.rng == rng_before, "movement plan keeps RNG");
    CHECK(plan.attacked == 0u && plan.target == TAC_AI_NO_TARGET,
          "no attack chosen when out of range");
    CHECK(plan.dest_x == 7u && plan.dest_y == 5u,
          "lowest tile index among equal distance and cost: 7,5");
    CHECK(plan.path_len == 6u, "path 4,3 to 7,5 has 6 tiles");
    CHECK(plan.path_x[0] == 4u && plan.path_y[0] == 3u, "path starts at unit");
    CHECK(plan.path_x[5] == 7u && plan.path_y[5] == 5u, "path ends at 7,5");
    CHECK(g_battle.field[7 * FX_WIDTH + 7] == 0u, "field is zero on a player tile");
    CHECK(g_battle.field[3 * FX_WIDTH + 4] == 7u, "field at start is 7");
    CHECK(g_battle.field[5 * FX_WIDTH + 7] == 2u, "field at 7,5 is 2");

    /* Distance field uses terrain move costs: a forest at 7,8 costs 2 to
       enter on foot. From Rin at 10,8: 9,8 = 1, 8,8 = 2, 7,8 = 4, 6,8 = 5. */
    CHECK(fresh_enemy_phase() == 0, "init terrain-cost field");
    place_pair(10, 8, 15, 11);
    fx_place(&g_battle, U_RAIDER_A, 5, 5);
    park_other_enemies(U_RAIDER_A);
    put_terrain(7, 8, FX_FOREST);
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan terrain-cost field");
    CHECK(g_battle.field[8 * FX_WIDTH + 10] == 0u, "field zero at Rin");
    CHECK(g_battle.field[8 * FX_WIDTH + 9] == 1u, "field plain step is 1");
    CHECK(g_battle.field[8 * FX_WIDTH + 8] == 2u, "field two plain steps is 2");
    CHECK(g_battle.field[8 * FX_WIDTH + 7] == 4u, "forest entry adds cost 2");
    CHECK(g_battle.field[8 * FX_WIDTH + 6] == 5u, "field after forest is 5");
    return 0;
}

static int test_blocked_map(void)
{
    tac_ai_plan plan;
    int y;

    /* Wall column at x=8 separates players (left) from enemies (right), so
       every reachable destination has distance-field value INF. */

    /* (a) Two forests, both INF field and defense bonus 1: lower move cost
       wins. Forest at 11,3 costs 2; forest at 10,3 costs 4. */
    CHECK(fresh_enemy_phase() == 0, "init blocked cost");
    for (y = 0; y < FX_HEIGHT; y++) {
        put_terrain(8, y, FX_WALL);
    }
    place_pair(4, 8, 3, 9);
    fx_place(&g_battle, U_RAIDER_A, 12, 3);
    park_other_enemies(U_RAIDER_A);
    put_terrain(11, 3, FX_FOREST);
    put_terrain(10, 3, FX_FOREST);
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan blocked cost");
    CHECK(plan.attacked == 0u && plan.target == TAC_AI_NO_TARGET,
          "blocked map has no attack");
    CHECK(g_battle.field[3 * FX_WIDTH + 12] == TAC_MAP_INF,
          "enemy region field is INF");
    CHECK(plan.dest_x == 11u && plan.dest_y == 3u,
          "equal field and defense: lower cost forest 11,3");
    CHECK(plan.path_len == 2u && plan.path_x[1] == 11u && plan.path_y[1] == 3u,
          "path to 11,3 has 2 tiles");

    /* (b) One forest at 10,3 (cost 3) beats staying on plain (cost 0, def 0)
       because defense bonus is compared before move cost. */
    CHECK(fresh_enemy_phase() == 0, "init blocked defense");
    for (y = 0; y < FX_HEIGHT; y++) {
        put_terrain(8, y, FX_WALL);
    }
    place_pair(4, 8, 3, 9);
    fx_place(&g_battle, U_RAIDER_A, 12, 3);
    park_other_enemies(U_RAIDER_A);
    put_terrain(10, 3, FX_FOREST);
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan blocked defense");
    CHECK(plan.dest_x == 10u && plan.dest_y == 3u,
          "highest defense forest 10,3 beats staying");
    CHECK(plan.path_len == 3u && plan.path_x[2] == 10u && plan.path_y[2] == 3u,
          "path to 10,3 has 3 tiles");

    /* (c) No terrain bonus anywhere: every destination ties on field INF and
       defense 0, so staying (cost 0) wins over moving. */
    CHECK(fresh_enemy_phase() == 0, "init blocked stay");
    for (y = 0; y < FX_HEIGHT; y++) {
        put_terrain(8, y, FX_WALL);
    }
    place_pair(4, 8, 3, 9);
    fx_place(&g_battle, U_RAIDER_A, 12, 3);
    park_other_enemies(U_RAIDER_A);
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan blocked stay");
    CHECK(plan.attacked == 0u, "no attack on blocked map");
    CHECK(plan.dest_x == 12u && plan.dest_y == 3u && plan.path_len == 1u,
          "staying wins on lowest move cost when field and defense tie");
    return 0;
}

static int test_boxed_in_wait(void)
{
    tac_ai_plan plan;
    tac_battle_event events[TAC_MAX_EVENTS];
    int count = 0;
    int err;
    uint32_t rng_before;

    CHECK(fresh_enemy_phase() == 0, "init boxed-in");
    place_pair(4, 8, 3, 9);
    fx_place(&g_battle, U_RAIDER_A, 10, 5);
    park_other_enemies(U_RAIDER_A);
    put_terrain(10, 4, FX_WALL);
    put_terrain(10, 6, FX_WALL);
    put_terrain(9, 5, FX_WALL);
    put_terrain(11, 5, FX_WATER);
    g_battle.units[U_RAIDER_A].stats[TAC_STAT_MOVEMENT] = 1;

    rng_before = g_battle.rng;
    err = tac_ai_take_action(&g_battle, U_RAIDER_A, &plan, events, TAC_MAX_EVENTS,
                             &count);
    CHECK(err == TAC_BATTLE_ERR_NONE, "boxed-in action succeeds");
    CHECK(g_battle.rng == rng_before, "boxed-in wait keeps RNG");
    CHECK(plan.attacked == 0u && plan.target == TAC_AI_NO_TARGET, "no attack plan");
    CHECK(plan.dest_x == 10u && plan.dest_y == 5u, "stays on current tile");
    CHECK(plan.path_len == 1u && plan.path_x[0] == 10u && plan.path_y[0] == 5u,
          "stay path is the current tile");
    CHECK(g_battle.units[U_RAIDER_A].acted == 1u, "boxed-in enemy is acted");
    CHECK(g_battle.units[U_RAIDER_A].x == 10u && g_battle.units[U_RAIDER_A].y == 5u,
          "boxed-in enemy did not move");
    CHECK(tac_battle_unit_at(&g_battle, 10, 5) == U_RAIDER_A, "unit still on its tile");
    CHECK(count == 1, "wait emits one event");
    CHECK(events[0].type == TAC_EV_AI_ACTION_DONE, "event is ai_action_done");
    CHECK(events[0].actor == U_RAIDER_A, "event actor is the enemy");
    CHECK(events[0].target == TAC_AI_NO_TARGET, "event has no target");
    CHECK(events[0].flags == 0u, "event flags clear for wait");
    return 0;
}

static int test_execute_attack(void)
{
    tac_ai_plan plan;
    tac_battle_event events[TAC_MAX_EVENTS];
    tac_unit units_before[TAC_MAX_UNITS];
    uint32_t rng_before;
    int count = 0;
    int i;
    int err;

    CHECK(fresh_enemy_phase() == 0, "init execute attack");
    place_pair(4, 8, 11, 8);
    fx_place(&g_battle, U_RAIDER_A, 8, 8);
    park_other_enemies(U_RAIDER_A);

    /* Planning only touches scratch state. */
    rng_before = g_battle.rng;
    memcpy(units_before, g_battle.units, sizeof(units_before));
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "plan before execute");
    CHECK(g_battle.rng == rng_before, "plan does not consume RNG");
    CHECK(memcmp(units_before, g_battle.units, sizeof(units_before)) == 0,
          "plan does not change unit records");
    CHECK(plan.attacked == 1u && plan.target == U_RIN && plan.dest_x == 5u &&
              plan.dest_y == 8u,
          "plan attacks Rin from 5,8");

    err = tac_ai_execute(&g_battle, &plan, events, TAC_MAX_EVENTS, &count);
    CHECK(err == TAC_BATTLE_ERR_NONE, "execute attack succeeds");
    CHECK(g_battle.rng != rng_before, "combat resolution consumes RNG");
    CHECK(g_battle.units[U_RAIDER_A].x == 5u && g_battle.units[U_RAIDER_A].y == 8u,
          "raider moved to 5,8");
    CHECK(g_battle.units[U_RAIDER_A].acted == 1u, "attacking enemy is acted");
    CHECK(count >= 6, "combat and ai done events recorded");
    CHECK(events[0].type == TAC_EV_ATTACK_START && events[0].actor == U_RAIDER_A &&
              events[0].target == U_RIN,
          "first event attack_start");
    CHECK(events[1].type == TAC_EV_STRIKE_START && events[1].actor == U_RAIDER_A &&
              events[1].target == U_RIN && events[1].weapon_index == 0u,
          "second event strike_start with equipped weapon index");
    CHECK(events[count - 1].type == TAC_EV_AI_ACTION_DONE, "last event ai_action_done");
    CHECK(events[count - 1].actor == U_RAIDER_A, "ai_action_done actor");
    CHECK(events[count - 1].target == U_RIN, "ai_action_done target");
    CHECK(events[count - 1].flags == TAC_EV_FLAG_ATTACKED, "ai_action_done attacked flag");
    for (i = 1; i < count - 1; i++) {
        CHECK(events[i].type != TAC_EV_AI_ACTION_DONE, "ai_action_done only at the end");
    }
    {
        int saw_end = 0;

        for (i = 0; i < count; i++) {
            if (events[i].type == TAC_EV_ATTACK_END) {
                saw_end = 1;
            }
        }
        CHECK(saw_end, "attack_end event present before ai_action_done");
    }
    return 0;
}

static int test_enemy_phase_loop(void)
{
    tac_ai_plan plan;
    tac_battle_event events[TAC_MAX_EVENTS];
    int order[3];
    int order_count = 0;
    int e;
    int i;
    uint32_t rng_before;

    CHECK(fresh_enemy_phase() == 0, "init phase loop");
    rng_before = g_battle.rng;
    while ((e = tac_battle_next_enemy(&g_battle)) >= 0) {
        int count = 0;
        int err = tac_ai_take_action(&g_battle, e, &plan, events, TAC_MAX_EVENTS,
                                     &count);

        CHECK(err == TAC_BATTLE_ERR_NONE, "enemy action succeeds");
        CHECK(plan.unit_index == e, "plan unit index matches next enemy");
        CHECK(order_count < 3, "no enemy acts twice");
        order[order_count++] = e;
        CHECK(count == 1, "movement-only action emits one event");
        CHECK(events[0].type == TAC_EV_AI_ACTION_DONE && events[0].actor == e,
              "ai_action_done for the acting enemy");
        CHECK(events[0].target == TAC_AI_NO_TARGET && events[0].flags == 0u,
              "movement-only ai_action_done fields");
    }
    CHECK(order_count == 3, "all three enemies acted");
    CHECK(order[0] == U_RAIDER_A && order[1] == U_RAIDER_B && order[2] == U_ARCHER,
          "enemies act in runtime index order");
    for (i = U_RAIDER_A; i <= U_ARCHER; i++) {
        CHECK(g_battle.units[i].acted == 1u, "every enemy acted once");
    }
    CHECK(g_battle.units[U_RIN].acted == 0u && g_battle.units[U_TOMA].acted == 0u,
          "player acted flags are untouched");
    CHECK(tac_battle_next_enemy(&g_battle) == -1, "next_enemy empty after phase loop");
    CHECK(g_battle.rng == rng_before, "no-attack enemy phase keeps RNG");

    /* Defeat stops the enemy phase: raider A is adjacent to commander Rin
       (1 HP) and always hits. Raider B must not act afterwards. */
    {
        static tac_battle local;
        static uint8_t cells[FX_TILES];
        static uint8_t tiles[FX_TILES];
        tac_deployment deps[4] = {
            { 0u, 5u, 5u, 1u },  /* Rin, commander, 1 HP */
            { 1u, 15u, 11u, 0u }, /* Toma, far away */
            { 2u, 6u, 5u, 0u },  /* Raider A, adjacent to Rin */
            { 2u, 10u, 10u, 0u } /* Raider B, far away */
        };
        tac_map_def map;
        tac_battle_defs defs;

        memset(cells, FX_PLAIN, sizeof(cells));
        memset(tiles, 0, sizeof(tiles));
        map = fx_make_map(cells, tiles, FX_WIDTH, FX_HEIGHT, deps, 4u);
        map.defeat = (uint8_t)TAC_DEFEAT_PLAYER_COMMANDER_DEFEATED;
        defs = fx_make_defs(&map);
        CHECK(tac_battle_init(&local, &defs, 7u) == TAC_BATTLE_ERR_NONE,
              "init defeat-stop battle");
        local.phase = TAC_PHASE_ENEMY;
        local.units[0].hp = 1;
        local.units[U_RAIDER_A].stats[TAC_STAT_SKILL] = 30;

        e = tac_battle_next_enemy(&local);
        CHECK(e == U_RAIDER_A, "raider A is the first enemy");
        {
            int count = 0;
            int err = tac_ai_take_action(&local, e, &plan, events, TAC_MAX_EVENTS,
                                         &count);

            CHECK(err == TAC_BATTLE_ERR_NONE, "lethal enemy action succeeds");
            CHECK(plan.attacked == 1u && plan.target == U_RIN,
                  "raider A attacks the commander");
            CHECK(local.result == TAC_RESULT_DEFEAT, "commander death sets defeat");
            CHECK(local.units[U_RIN].alive == 0u, "commander is defeated");
            CHECK(count > 0 && events[count - 1].type == TAC_EV_AI_ACTION_DONE &&
                      events[count - 1].actor == U_RAIDER_A &&
                      events[count - 1].flags == TAC_EV_FLAG_ATTACKED,
                  "ai_action_done still emitted when the battle ends");
        }
        CHECK(local.units[U_RAIDER_B].acted == 0u, "later enemy did not act");
        CHECK(tac_battle_next_enemy(&local) == -1,
              "enemy phase stops once the battle result is no longer ongoing");
    }
    return 0;
}

static int test_guard_cases(void)
{
    tac_ai_plan plan;
    tac_battle_event events[TAC_MAX_EVENTS];
    int count = 0;

    CHECK(fresh_enemy_phase() == 0, "init guards");
    place_pair(4, 8, 3, 9);
    fx_place(&g_battle, U_RAIDER_A, 12, 3);
    park_other_enemies(U_RAIDER_A);

    CHECK(tac_ai_plan_action(NULL, U_RAIDER_A, &plan) < 0, "NULL battle rejected");
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, NULL) < 0, "NULL plan rejected");
    CHECK(tac_ai_plan_action(&g_battle, -1, &plan) < 0, "negative index rejected");
    CHECK(tac_ai_plan_action(&g_battle, 99, &plan) < 0, "out-of-range index rejected");
    CHECK(tac_ai_plan_action(&g_battle, U_RIN, &plan) < 0, "player unit rejected");
    CHECK(tac_ai_plan_action(&g_battle, U_TOMA, &plan) < 0, "player unit 1 rejected");

    g_battle.units[U_RAIDER_B].alive = 0u;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_B, &plan) < 0, "dead enemy rejected");
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) == TAC_BATTLE_ERR_NONE,
          "live unacted enemy accepted");

    g_battle.units[U_RAIDER_A].acted = 1u;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) < 0, "acted enemy rejected");
    g_battle.units[U_RAIDER_A].acted = 0u;

    g_battle.phase = TAC_PHASE_PLAYER;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) < 0,
          "player phase rejected");
    g_battle.phase = TAC_PHASE_ENEMY;

    g_battle.result = TAC_RESULT_VICTORY;
    CHECK(tac_ai_plan_action(&g_battle, U_RAIDER_A, &plan) < 0,
          "finished battle rejected");
    g_battle.result = TAC_RESULT_ONGOING;

    CHECK(tac_ai_execute(&g_battle, NULL, events, TAC_MAX_EVENTS, &count) < 0,
          "NULL plan execute rejected");
    CHECK(tac_ai_take_action(&g_battle, U_RAIDER_A, NULL, events, TAC_MAX_EVENTS,
                             &count) < 0,
          "NULL plan take_action rejected");
    CHECK(g_battle.units[U_RAIDER_A].acted == 0u, "rejected calls leave state untouched");
    return 0;
}

int main(void)
{
    if (test_attack_scoring_and_choice() != 0) {
        return 1;
    }
    if (test_tie_breaks() != 0) {
        return 1;
    }
    if (test_useless_attack_ignored() != 0) {
        return 1;
    }
    if (test_distance_field_movement() != 0) {
        return 1;
    }
    if (test_blocked_map() != 0) {
        return 1;
    }
    if (test_boxed_in_wait() != 0) {
        return 1;
    }
    if (test_execute_attack() != 0) {
        return 1;
    }
    if (test_enemy_phase_loop() != 0) {
        return 1;
    }
    if (test_guard_cases() != 0) {
        return 1;
    }
    printf("ai test ok\n");
    return 0;
}
