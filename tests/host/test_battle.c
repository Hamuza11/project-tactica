#include <stdio.h>
#include <string.h>

#include "m2_fixture.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "battle test failed: %s (line %d)\n", (message),   \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static tac_battle g_battle;
static tac_battle g_backup;
static uint8_t g_cells[FX_TILES];
static uint8_t g_tiles[FX_TILES];
static tac_map_def g_map;
static tac_battle_defs g_defs;

static _Alignas(16) uint8_t g_arena_buf[512u * 1024u];
static uint8_t g_cells64[64 * 64];
static uint8_t g_tiles64[64 * 64];
static tac_deployment g_deps64[32];
static tac_map_def g_map64;
static tac_battle_defs g_defs64;

static int custom_init(tac_battle *battle, uint8_t *cells, const tac_deployment *deps,
                       uint8_t dep_count, uint8_t victory, uint8_t defeat)
{
    memset(cells, FX_PLAIN, FX_TILES);
    memset(g_tiles, 0, FX_TILES);
    g_map = fx_make_map(cells, g_tiles, FX_WIDTH, FX_HEIGHT, deps, dep_count);
    g_map.victory = victory;
    g_map.defeat = defeat;
    g_defs = fx_make_defs(&g_map);
    return tac_battle_init(battle, &g_defs, 7u);
}

static int overlay_has(const tac_battle *battle, int x, int y, uint8_t flag)
{
    return (battle->overlay[y * (int)battle->width + x] & flag) != 0u;
}

static int test_init(void)
{
    tac_deployment deps[33];
    tac_deployment dup[2];
    uint8_t one_cell[1] = { 0u };
    uint8_t one_tile[1] = { 0u };
    int i;

    memset(&g_battle, 0, sizeof(g_battle));
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "default init");
    CHECK(g_battle.turn == 1u, "turn starts at 1");
    CHECK(g_battle.phase == TAC_PHASE_PLAYER, "player phase first");
    CHECK(g_battle.result == TAC_RESULT_ONGOING, "battle starts ongoing");
    CHECK(g_battle.rng == 7u, "seed stored in rng");
    CHECK(g_battle.unit_count == 5u, "five deployed units");
    CHECK(g_battle.width == FX_WIDTH && g_battle.height == FX_HEIGHT, "map dims copied");
    CHECK(g_battle.cells != g_cells && g_battle.tiles != g_tiles, "grid is copied");
    CHECK(memcmp(g_battle.cells, g_cells, FX_TILES) == 0, "cells copied");
    CHECK(g_battle.units[0].stats[TAC_STAT_HP] == 20, "Rin resolved HP 20");
    CHECK(g_battle.units[0].stats[TAC_STAT_STRENGTH] == 6, "Rin strength 6");
    CHECK(g_battle.units[0].stats[TAC_STAT_MAGIC] == 1, "Rin magic 1");
    CHECK(g_battle.units[0].stats[TAC_STAT_SKILL] == 7, "Rin skill 7");
    CHECK(g_battle.units[0].stats[TAC_STAT_SPEED] == 7, "Rin speed 7");
    CHECK(g_battle.units[0].stats[TAC_STAT_LUCK] == 4, "Rin luck 4");
    CHECK(g_battle.units[0].stats[TAC_STAT_DEFENSE] == 4, "Rin defense 4");
    CHECK(g_battle.units[0].stats[TAC_STAT_RESISTANCE] == 2, "Rin resistance 2");
    CHECK(g_battle.units[0].stats[TAC_STAT_MOVEMENT] == 5, "Rin movement 5");
    CHECK(g_battle.units[0].hp == 20 && g_battle.units[0].level == 1, "Rin full HP level 1");
    CHECK(g_battle.units[0].inv_count == 2u && g_battle.units[0].equipment == 0,
          "Rin inventory and equipment");
    CHECK(g_battle.units[0].inv_uses[0] == 30u && g_battle.units[0].inv_uses[1] == 2u,
          "Rin inventory starts at full uses");
    CHECK(g_battle.units[0].xp_reward == 30u, "default xp reward 30");
    CHECK(g_battle.units[4].xp_reward == 35u, "archer xp reward 35");
    CHECK(g_battle.units[0].commander == 1u && g_battle.units[1].commander == 0u,
          "commander flag from deployment");
    CHECK(g_battle.units[0].alive == 1u && g_battle.units[0].acted == 0u &&
              g_battle.units[0].moved == 0u,
          "unit starts alive and ready");
    CHECK(g_battle.units[2].y == 3u && tac_battle_unit_at(&g_battle, 12, 3) == 2,
          "unit lookup on the grid");
    CHECK(tac_battle_terrain(&g_battle, 24, 0) == NULL, "terrain query out of bounds");
    CHECK(tac_battle_terrain_index(&g_battle, -1, 0) == -1, "terrain index out of bounds");
    CHECK(tac_battle_tile_index(&g_battle, 16, 0) == -1, "tile index out of bounds");

    /* tiles == NULL falls back to each terrain's tile_index */
    memset(g_cells, FX_PLAIN, FX_TILES);
    fx_set_cell(g_cells, g_tiles, 5, 5, FX_FOREST);
    fx_set_cell(g_cells, g_tiles, 6, 5, FX_HILL);
    memset(g_tiles, 0, FX_TILES);
    g_map = fx_make_map(g_cells, g_tiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
    g_map.tiles = NULL;
    g_defs = fx_make_defs(&g_map);
    CHECK(tac_battle_init(&g_battle, &g_defs, 7u) == TAC_BATTLE_ERR_NONE,
          "init without visual tiles");
    CHECK(tac_battle_tile_index(&g_battle, 5, 5) == 1, "forest fallback tile 1");
    CHECK(tac_battle_tile_index(&g_battle, 6, 5) == 2, "hill fallback tile 2");
    CHECK(tac_battle_tile_index(&g_battle, 2, 2) == 0, "plain fallback tile 0");

    CHECK(tac_battle_init(NULL, &g_defs, 7u) == TAC_BATTLE_ERR_ARG, "null battle rejected");
    CHECK(tac_battle_init(&g_battle, NULL, 7u) == TAC_BATTLE_ERR_ARG, "null defs rejected");
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "re-init default");
    CHECK(tac_battle_init(&g_battle, g_battle.defs, 0u) == TAC_BATTLE_ERR_ARG,
          "zero seed rejected");

    /* empty map */
    g_map = fx_make_map(one_cell, one_tile, 0u, 0u, FX_DEPLOYMENTS, 5u);
    g_defs = fx_make_defs(&g_map);
    CHECK(tac_battle_init(&g_battle, &g_defs, 7u) == TAC_BATTLE_ERR_ARG, "empty map rejected");

    /* map wider than 64 */
    g_map = fx_make_map(g_cells, g_tiles, 65u, 8u, FX_DEPLOYMENTS, 5u);
    g_defs = fx_make_defs(&g_map);
    CHECK(tac_battle_init(&g_battle, &g_defs, 7u) == TAC_BATTLE_ERR_ARG, "65-wide map rejected");

    /* more than 32 deployments */
    for (i = 0; i < 33; i++) {
        deps[i].unit_def = (i % 2 == 0) ? FX_RIN : FX_RAIDER;
        deps[i].x = (uint8_t)(i % 16);
        deps[i].y = (uint8_t)(1 + (i / 16));
        deps[i].commander = 0u;
    }
    CHECK(custom_init(&g_battle, g_cells, deps, 33u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_ARG,
          "33 deployments rejected");

    /* duplicate deployment tile */
    dup[0] = FX_DEPLOYMENTS[0];
    dup[1] = FX_DEPLOYMENTS[0];
    dup[1].unit_def = FX_TOMA;
    CHECK(custom_init(&g_battle, g_cells, dup, 2u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_ARG,
          "duplicate tile rejected");

    /* deployment on impassable terrain */
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "re-init for wall");
    memset(g_cells, FX_PLAIN, FX_TILES);
    memset(g_tiles, 0, FX_TILES);
    fx_set_cell(g_cells, g_tiles, 12, 3, FX_WALL);
    memset(g_tiles, 0, FX_TILES);
    g_map = fx_make_map(g_cells, g_tiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
    g_defs = fx_make_defs(&g_map);
    CHECK(tac_battle_init(&g_battle, &g_defs, 7u) == TAC_BATTLE_ERR_ARG,
          "deployment on wall rejected");

    /* deployment out of bounds and bad unit index */
    dup[0] = FX_DEPLOYMENTS[0];
    dup[1] = FX_DEPLOYMENTS[1];
    dup[0].x = (uint8_t)FX_WIDTH;
    CHECK(custom_init(&g_battle, g_cells, dup, 2u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_ARG,
          "deployment x out of bounds rejected");
    dup[0] = FX_DEPLOYMENTS[0];
    dup[0].y = (uint8_t)FX_HEIGHT;
    CHECK(custom_init(&g_battle, g_cells, dup, 2u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_ARG,
          "deployment y out of bounds rejected");
    dup[0] = FX_DEPLOYMENTS[0];
    dup[0].unit_def = 4u;
    CHECK(custom_init(&g_battle, g_cells, dup, 2u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_ARG,
          "unknown unit def rejected");

    /* objective check runs at init: enemies only means all players are defeated */
    dup[0] = FX_DEPLOYMENTS[2];
    dup[1] = FX_DEPLOYMENTS[3];
    CHECK(custom_init(&g_battle, g_cells, dup, 2u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_NONE,
          "all-enemy deployments build");
    CHECK(g_battle.result == TAC_RESULT_DEFEAT, "init objective check gives defeat");

    /* invalid terrain index in cells */
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "re-init cells");
    {
        static tac_map_def bad_map;
        static tac_battle_defs bad_defs;
        static uint8_t bad_cells[FX_TILES];
        memset(bad_cells, FX_PLAIN, FX_TILES);
        bad_cells[3] = 9u;
        bad_map = fx_make_map(bad_cells, g_tiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
        bad_defs = fx_make_defs(&bad_map);
        CHECK(tac_battle_init(&g_battle, &bad_defs, 7u) == TAC_BATTLE_ERR_ARG,
              "invalid terrain index rejected");
    }

    /* invalid unit definition fields */
    {
        static tac_unit_def bad_units[4];
        static tac_battle_defs bad_defs;
        static tac_map_def bad_map;
        static uint8_t ucells[FX_TILES];
        static uint8_t utiles[FX_TILES];

        memset(ucells, FX_PLAIN, sizeof(ucells));
        memset(utiles, 0, sizeof(utiles));
        bad_map = fx_make_map(ucells, utiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
        memcpy(bad_units, FX_UNITS, sizeof(bad_units));
        bad_defs = fx_make_defs(&bad_map);
        bad_defs.units = bad_units;
        bad_units[0].experience = 100u;
        CHECK(tac_battle_init(&g_battle, &bad_defs, 7u) == TAC_BATTLE_ERR_ARG,
              "starting xp above 99 rejected");
        bad_units[0].experience = 0u;
        bad_units[0].team = 2u;
        CHECK(tac_battle_init(&g_battle, &bad_defs, 7u) == TAC_BATTLE_ERR_ARG,
              "unknown team rejected");
    }
    return 0;
}

static int test_overlay_reach(void)
{
    int i;
    int count;
    int threat_ok = 0;

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init overlay");
    CHECK(tac_battle_refresh_reach(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "refresh reach");
    CHECK(g_battle.overlay_valid == 1u && g_battle.reach_unit == 0u, "reach cache recorded");
    CHECK(overlay_has(&g_battle, 4, 8, TAC_OVERLAY_MOVE), "start tile is reachable");
    CHECK(overlay_has(&g_battle, 4, 8, TAC_OVERLAY_DEST), "start tile is a destination");
    CHECK(g_battle.reach.dist[8 * FX_WIDTH + 4] == 0u, "start distance is 0");
    /* Toma stands at (3,9): allied, passable, reachable, but not a destination */
    CHECK(overlay_has(&g_battle, 3, 9, TAC_OVERLAY_MOVE), "allied tile is reachable");
    CHECK(!overlay_has(&g_battle, 3, 9, TAC_OVERLAY_DEST), "allied tile is not a destination");
    CHECK(g_battle.reach.dist[9 * FX_WIDTH + 3] == 2u, "diagonal ally costs 2");
    /* (9,8) costs 5 on plain: reachable, but not a threat tile */
    CHECK(overlay_has(&g_battle, 9, 8, TAC_OVERLAY_MOVE), "tile at 5 steps reachable");
    CHECK(overlay_has(&g_battle, 9, 8, TAC_OVERLAY_DEST), "tile at 5 steps is destination");
    /* (10,8) is 6 steps away: outside blue, inside red from (9,8) */
    CHECK(!overlay_has(&g_battle, 10, 8, TAC_OVERLAY_MOVE), "tile at 6 steps is not reachable");
    CHECK(overlay_has(&g_battle, 10, 8, TAC_OVERLAY_THREAT), "tile at 6 steps is attack threat");
    /* Enemy tiles far away are neither reachable nor destinations */
    CHECK(!overlay_has(&g_battle, 12, 3, TAC_OVERLAY_MOVE), "enemy tile is not reachable");
    CHECK(!overlay_has(&g_battle, 12, 3, TAC_OVERLAY_DEST), "enemy tile is not a destination");
    /* Blocks of terrain above Rin's tile at (4, 8) */
    count = 0;
    for (i = 0; i < FX_TILES; i++) {
        uint8_t flags = g_battle.overlay[i];

        if ((flags & TAC_OVERLAY_MOVE) != 0u && (flags & TAC_OVERLAY_DEST) == 0u) {
            count++;
        }
        if ((flags & TAC_OVERLAY_THREAT) != 0u) {
            threat_ok = 1;
            CHECK((flags & TAC_OVERLAY_MOVE) == 0u, "threat never overlaps move");
        }
        CHECK((flags & TAC_OVERLAY_DEST) == 0u || (flags & TAC_OVERLAY_MOVE) != 0u,
              "destination is always reachable");
        if ((flags & TAC_OVERLAY_THREAT) != 0u) {
            CHECK((flags & TAC_OVERLAY_DEST) == 0u, "threat never overlaps a destination");
        }
    }
    CHECK(count == 1, "exactly one reachable non-destination tile (Toma)");
    CHECK(threat_ok, "threat tiles exist");

    /* Blocked tile: put a wall at (6,8), it must not be reachable */
    fx_set_cell(g_cells, g_tiles, 6, 8, FX_WALL);
    g_map = fx_make_map(g_cells, g_tiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
    g_defs = fx_make_defs(&g_map);
    CHECK(tac_battle_init(&g_battle, &g_defs, 7u) == TAC_BATTLE_ERR_NONE, "init with wall");
    CHECK(tac_battle_refresh_reach(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "refresh with wall");
    CHECK(!overlay_has(&g_battle, 6, 8, TAC_OVERLAY_MOVE), "wall tile is not reachable");

    /* Movement above 255 clamps to 255 instead of wrapping. */
    g_battle.units[0].stats[TAC_STAT_MOVEMENT] = 300;
    CHECK(tac_battle_refresh_reach(&g_battle, 0) == TAC_BATTLE_ERR_NONE,
          "refresh with movement 300");
    CHECK(g_battle.reach.mov == 255u, "movement clamps to 255");
    CHECK(overlay_has(&g_battle, 15, 11, TAC_OVERLAY_MOVE),
          "clamped movement still reaches the far corner");
    g_battle.units[0].stats[TAC_STAT_MOVEMENT] = 256;
    CHECK(tac_battle_refresh_reach(&g_battle, 0) == TAC_BATTLE_ERR_NONE,
          "refresh with movement 256");
    CHECK(g_battle.reach.mov == 255u && overlay_has(&g_battle, 5, 8, TAC_OVERLAY_MOVE),
          "movement 256 does not wrap to zero");
    g_battle.units[0].stats[TAC_STAT_MOVEMENT] = 5;
    CHECK(tac_battle_refresh_reach(&g_battle, 0) == TAC_BATTLE_ERR_NONE,
          "refresh with movement restored");

    /* Acted unit cannot build a reach overlay */
    g_battle.result = TAC_RESULT_ONGOING;
    g_battle.units[0].acted = 1u;
    CHECK(tac_battle_refresh_reach(&g_battle, 0) == TAC_BATTLE_ERR_STATE,
          "acted unit refresh rejected");
    for (i = 0; i < FX_TILES; i++) {
        CHECK(g_battle.overlay[i] == 0u, "overlay cleared on failed refresh");
    }
    CHECK(g_battle.overlay_valid == 0u, "overlay cache cleared on failed refresh");
    CHECK(tac_battle_refresh_reach(&g_battle, 9) == TAC_BATTLE_ERR_ARG, "bad unit index");
    CHECK(tac_battle_refresh_reach(&g_battle, -1) == TAC_BATTLE_ERR_ARG, "negative unit index");
    CHECK(tac_battle_refresh_reach(NULL, 0) == TAC_BATTLE_ERR_ARG, "null battle refresh");
    {
        static tac_battle zeroed;
        memset(&zeroed, 0, sizeof(zeroed));
        CHECK(tac_battle_refresh_reach(&zeroed, 0) == TAC_BATTLE_ERR_ARG,
              "refresh without defs rejected");
    }
    return 0;
}

static int test_move_and_cancel(void)
{
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init move");
    CHECK(tac_battle_move_unit(&g_battle, 0, 9, 8) == TAC_BATTLE_ERR_NONE,
          "move five tiles east");
    CHECK(g_battle.units[0].x == 9u && g_battle.units[0].y == 8u, "unit at new tile");
    CHECK(g_battle.units[0].origin_x == 4u && g_battle.units[0].origin_y == 8u,
          "origin recorded");
    CHECK(g_battle.units[0].moved == 1u && g_battle.units[0].acted == 0u,
          "moved flag set, acted not set");
    CHECK(g_battle.overlay_valid == 0u, "overlay invalidated after move");
    CHECK(tac_battle_unit_at(&g_battle, 4, 8) == -1, "old tile is empty");
    CHECK(tac_battle_unit_at(&g_battle, 9, 8) == 0, "new tile holds the unit");
    CHECK(tac_battle_move_unit(&g_battle, 0, 9, 7) == TAC_BATTLE_ERR_STATE,
          "second move in one action rejected");
    CHECK(g_battle.units[0].x == 9u && g_battle.units[0].y == 8u, "unit did not move again");
    CHECK(tac_battle_cancel_move(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "cancel move");
    CHECK(g_battle.units[0].x == 4u && g_battle.units[0].y == 8u, "cancel restores tile");
    CHECK(g_battle.units[0].moved == 0u && g_battle.units[0].acted == 0u,
          "cancel clears moved and acted");
    CHECK(tac_battle_can_move_to(&g_battle, 0, 9, 8) == TAC_BATTLE_ERR_NONE,
          "can move again after cancel");
    CHECK(tac_battle_can_move_to(&g_battle, 0, 3, 9) == TAC_BATTLE_ERR_DEST,
          "allied tile is not a valid destination");
    CHECK(tac_battle_can_move_to(&g_battle, 0, 10, 8) == TAC_BATTLE_ERR_DEST,
          "too far tile is not a destination");
    CHECK(tac_battle_move_unit(&g_battle, 0, 3, 9) == TAC_BATTLE_ERR_DEST,
          "move onto ally rejected");
    CHECK(tac_battle_move_unit(&g_battle, 0, 10, 8) == TAC_BATTLE_ERR_DEST,
          "move too far rejected");
    CHECK(tac_battle_move_unit(&g_battle, 0, 16, 8) == TAC_BATTLE_ERR_DEST,
          "move out of bounds rejected");
    CHECK(tac_battle_move_unit(&g_battle, 0, -1, 8) == TAC_BATTLE_ERR_DEST,
          "negative destination rejected");
    CHECK(g_battle.units[0].x == 4u && g_battle.units[0].y == 8u && g_battle.units[0].moved == 0u,
          "failed moves leave unit unchanged");

    /* staying is a valid destination */
    CHECK(tac_battle_move_unit(&g_battle, 0, 4, 8) == TAC_BATTLE_ERR_NONE, "stay is allowed");
    CHECK(g_battle.units[0].moved == 1u && g_battle.units[0].x == 4u &&
              g_battle.units[0].y == 8u && g_battle.units[0].acted == 0u,
          "stay sets moved only");
    CHECK(tac_battle_move_unit(&g_battle, 0, 5, 8) == TAC_BATTLE_ERR_STATE,
          "cannot extend a stay move");
    CHECK(tac_battle_cancel_move(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "cancel stay");
    CHECK(g_battle.units[0].moved == 0u, "stay cancelled");

    CHECK(tac_battle_move_unit(&g_battle, 0, 6, 8) == TAC_BATTLE_ERR_NONE, "move two tiles");
    CHECK(tac_battle_wait(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "wait after move");
    CHECK(g_battle.units[0].acted == 1u && g_battle.units[0].moved == 0u, "wait marks acted");
    CHECK(tac_battle_move_unit(&g_battle, 0, 7, 8) == TAC_BATTLE_ERR_STATE, "acted unit move");
    CHECK(tac_battle_cancel_move(&g_battle, 0) == TAC_BATTLE_ERR_STATE, "acted unit cancel");
    CHECK(g_battle.units[0].x == 6u && g_battle.units[0].y == 8u, "acted unit stayed put");

    g_battle.units[2].alive = 0u;
    CHECK(tac_battle_move_unit(&g_battle, 2, 11, 3) == TAC_BATTLE_ERR_UNIT, "dead unit move");
    CHECK(tac_battle_cancel_move(&g_battle, 2) == TAC_BATTLE_ERR_UNIT, "dead unit cancel");
    CHECK(tac_battle_move_unit(&g_battle, -1, 0, 0) == TAC_BATTLE_ERR_ARG, "negative index move");
    CHECK(tac_battle_move_unit(&g_battle, 5, 0, 0) == TAC_BATTLE_ERR_ARG, "bad index move");
    CHECK(tac_battle_move_unit(NULL, 0, 0, 0) == TAC_BATTLE_ERR_ARG, "null battle move");
    CHECK(tac_battle_can_move_to(NULL, 0, 0, 0) == TAC_BATTLE_ERR_ARG, "null can move");
    CHECK(tac_battle_cancel_move(&g_battle, 5) == TAC_BATTLE_ERR_ARG, "bad index cancel");

    /* frozen battle rejects moves */
    g_battle.result = TAC_RESULT_VICTORY;
    CHECK(tac_battle_move_unit(&g_battle, 1, 4, 9) == TAC_BATTLE_ERR_STATE, "frozen move rejected");
    CHECK(tac_battle_can_move_to(&g_battle, 1, 4, 9) == TAC_BATTLE_ERR_STATE,
          "frozen can move rejected");
    return 0;
}

static int test_wait(void)
{
    int events_ok;

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init wait");
    CHECK(tac_battle_move_unit(&g_battle, 0, 5, 8) == TAC_BATTLE_ERR_NONE, "pre-move");
    CHECK(tac_battle_wait(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "wait works");
    CHECK(g_battle.units[0].acted == 1u && g_battle.units[0].moved == 0u, "wait state");
    CHECK(g_battle.units[0].x == 5u && g_battle.units[0].y == 8u, "wait keeps tile");
    CHECK(tac_battle_wait(&g_battle, 0) == TAC_BATTLE_ERR_STATE, "second wait rejected");
    g_battle.units[3].alive = 0u;
    CHECK(tac_battle_wait(&g_battle, 3) == TAC_BATTLE_ERR_UNIT, "dead unit wait rejected");
    CHECK(tac_battle_wait(&g_battle, -1) == TAC_BATTLE_ERR_ARG, "negative wait index");
    CHECK(tac_battle_wait(&g_battle, 5) == TAC_BATTLE_ERR_ARG, "bad wait index");
    CHECK(tac_battle_wait(NULL, 0) == TAC_BATTLE_ERR_ARG, "null wait");
    events_ok = (tac_battle_wait(&g_battle, 1) == TAC_BATTLE_ERR_NONE);
    CHECK(events_ok, "Toma waits");
    g_battle.units[2].alive = 0u;
    g_battle.units[3].alive = 0u;
    g_battle.units[4].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_VICTORY, "victory reached");
    g_battle.units[2].alive = 1u;
    CHECK(tac_battle_wait(&g_battle, 2) == TAC_BATTLE_ERR_STATE, "frozen battle wait rejected");
    return 0;
}

static int test_items(void)
{
    tac_battle_event events[8];
    int n;
    int list[8];

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init items");
    g_battle.units[0].hp = 8;
    CHECK(tac_battle_usable_items(&g_battle, 0, list, 8) == 1, "one usable item");
    CHECK(list[0] == 1, "usable item is inventory slot 1");
    CHECK(tac_battle_usable_items(&g_battle, 0, NULL, 0) == 1, "item count without buffer");
    CHECK(tac_battle_usable_items(&g_battle, 0, list, 0) == 1, "item count with zero cap");
    CHECK(tac_ui_inventory_for_item_row(&g_battle, 0, 0) == 1, "item row maps to slot 1");
    CHECK(tac_ui_inventory_for_item_row(&g_battle, 0, 1) == -1, "second row missing");
    CHECK(tac_ui_inventory_for_item_row(&g_battle, 0, -1) == -1, "negative row");
    CHECK(tac_battle_usable_items(&g_battle, 1, list, 8) == 0, "Toma has no items");

    memset(events, 0, sizeof(events));
    n = 0;
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_NONE,
          "use tonic");
    CHECK(g_battle.units[0].hp == 18, "healed 10 to 18");
    CHECK(g_battle.units[0].inv_uses[1] == 1u, "one use left");
    CHECK(g_battle.units[0].inv_count == 2u, "item still in inventory");
    CHECK(g_battle.units[0].acted == 1u && g_battle.units[0].moved == 0u, "item marks acted");
    CHECK(n == 1, "one item event");
    CHECK(events[0].type == TAC_EV_ITEM_USED, "item event type");
    CHECK(events[0].actor == 0u && events[0].item_def == 0u, "item event unit and def");
    CHECK(events[0].value == 10 && events[0].extra == 18, "item event heal and HP");
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_STATE,
          "acted unit cannot use item");
    CHECK(g_battle.units[0].hp == 18 && n == 1, "failed use changes nothing");

    /* capped heal consumes last use and removes the item */
    g_battle.units[0].acted = 0u;
    g_battle.units[0].hp = 19;
    n = 0;
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_NONE,
          "use last tonic at 19 HP");
    CHECK(g_battle.units[0].hp == 20, "heal capped at max HP");
    CHECK(g_battle.units[0].inv_count == 1u, "empty item removed");
    CHECK(g_battle.units[0].equipment == 0, "equipment index unchanged");
    CHECK(g_battle.units[0].inv_kind[0] == TAC_INV_WEAPON &&
              g_battle.units[0].inv_uses[0] == 30u,
          "weapon remains after item removal");
    CHECK(n == 1 && events[0].value == 1 && events[0].extra == 20, "capped heal event");

    /* full HP: no usable items and use rejected */
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "re-init items");
    CHECK(tac_battle_usable_items(&g_battle, 0, list, 8) == 0, "no items at full HP");
    n = 0;
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_ITEM,
          "full HP item rejected");
    CHECK(n == 0 && g_battle.units[0].inv_uses[1] == 2u, "rejected item consumes nothing");

    g_battle.units[0].hp = 8;
    CHECK(tac_battle_use_item(&g_battle, 0, 0, events, 8, &n) == TAC_BATTLE_ERR_ITEM,
          "weapon cannot be used as an item");
    CHECK(tac_battle_use_item(&g_battle, 0, 2, events, 8, &n) == TAC_BATTLE_ERR_ITEM,
          "out-of-range inventory index");
    CHECK(tac_battle_use_item(&g_battle, 0, -1, events, 8, &n) == TAC_BATTLE_ERR_ITEM,
          "negative inventory index");
    g_battle.units[0].hp = 8;
    g_battle.units[0].inv_kind[1] = 7u;
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_ITEM,
          "bad inventory kind rejected");
    CHECK(tac_battle_use_item(&g_battle, 0, 1, NULL, 0, NULL) == TAC_BATTLE_ERR_ITEM,
          "null event buffer still validates");
    g_battle.units[0].inv_kind[1] = TAC_INV_ITEM;

    g_battle.units[1].hp = 10;
    g_battle.units[1].inv_kind[0] = TAC_INV_ITEM;
    g_battle.units[1].inv_def[0] = 0u;
    g_battle.units[1].inv_uses[0] = 2u;
    g_battle.units[1].equipment = TAC_NO_INDEX;
    g_battle.units[1].inv_count = 1u;
    n = 0;
    CHECK(tac_battle_use_item(&g_battle, 1, 0, NULL, 0, NULL) == TAC_BATTLE_ERR_NONE,
          "item use works without an event buffer");
    CHECK(g_battle.units[1].hp == 20 && g_battle.units[1].inv_uses[0] == 1u,
          "event-less item use applied");

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "re-init errors");
    g_battle.units[0].hp = 8;
    g_battle.units[2].hp = 5;
    g_battle.units[2].alive = 0u;
    CHECK(tac_battle_use_item(&g_battle, 2, 0, events, 8, &n) == TAC_BATTLE_ERR_UNIT,
          "dead unit item rejected");
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_NONE,
          "valid item for frozen test");
    g_battle.units[0].acted = 0u;
    g_battle.units[0].hp = 8;
    g_battle.result = TAC_RESULT_DEFEAT;
    CHECK(tac_battle_use_item(&g_battle, 0, 1, events, 8, &n) == TAC_BATTLE_ERR_STATE,
          "frozen battle item rejected");
    CHECK(tac_battle_use_item(&g_battle, -1, 0, events, 8, &n) == TAC_BATTLE_ERR_ARG,
          "bad unit index item");
    CHECK(tac_battle_use_item(&g_battle, 5, 0, events, 8, &n) == TAC_BATTLE_ERR_ARG,
          "out-of-range unit item");
    CHECK(tac_battle_use_item(NULL, 0, 0, events, 8, &n) == TAC_BATTLE_ERR_ARG,
          "null battle item");
    return 0;
}

static int test_objectives(void)
{
    tac_deployment deps[4];

    /* default conditions */
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init objectives");
    g_battle.units[0].alive = 0u;
    g_battle.units[1].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_DEFEAT, "all players dead -> defeat");
    CHECK(g_battle.result == TAC_RESULT_DEFEAT, "result frozen to defeat");

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init victory");
    g_battle.units[2].alive = 0u;
    g_battle.units[3].alive = 0u;
    g_battle.units[4].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_VICTORY, "all enemies dead -> victory");
    g_battle.units[0].alive = 0u;
    g_battle.units[1].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_VICTORY,
          "frozen result does not flip after victory");

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init defeat-first");
    g_battle.units[0].alive = 0u;
    g_battle.units[1].alive = 0u;
    g_battle.units[2].alive = 0u;
    g_battle.units[3].alive = 0u;
    g_battle.units[4].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_DEFEAT,
          "defeat is checked before victory");

    /* enemy commander objective */
    deps[0] = FX_DEPLOYMENTS[0];
    deps[1] = FX_DEPLOYMENTS[1];
    deps[2] = FX_DEPLOYMENTS[2];
    deps[2].commander = 1u;
    deps[3] = FX_DEPLOYMENTS[3];
    CHECK(custom_init(&g_battle, g_cells, deps, 4u, TAC_VICTORY_DEFEAT_ENEMY_COMMANDER,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_NONE,
          "init enemy commander map");
    g_battle.units[3].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_ONGOING,
          "non-commander death keeps battle ongoing");
    g_battle.units[2].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_VICTORY,
          "enemy commander death -> victory");

    deps[2].commander = 0u;
    CHECK(custom_init(&g_battle, g_cells, deps, 4u, TAC_VICTORY_DEFEAT_ENEMY_COMMANDER,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED) == TAC_BATTLE_ERR_NONE,
          "init map with no enemy commander");
    g_battle.units[2].alive = 0u;
    g_battle.units[3].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_ONGOING,
          "no enemy commander: killing all enemies is not victory");

    deps[0] = FX_DEPLOYMENTS[0];
    deps[0].commander = 1u;
    deps[1] = FX_DEPLOYMENTS[1];
    deps[2] = FX_DEPLOYMENTS[2];
    deps[3] = FX_DEPLOYMENTS[3];
    CHECK(custom_init(&g_battle, g_cells, deps, 4u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_PLAYER_COMMANDER_DEFEATED) == TAC_BATTLE_ERR_NONE,
          "init player commander map");
    g_battle.units[1].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_ONGOING,
          "non-commander player death is ongoing");
    g_battle.units[0].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_DEFEAT,
          "player commander death -> defeat with ally alive");

    /* no player commander: defeat condition never triggers */
    deps[0] = FX_DEPLOYMENTS[0];
    deps[0].commander = 0u;
    deps[1] = FX_DEPLOYMENTS[1];
    deps[2] = FX_DEPLOYMENTS[2];
    CHECK(custom_init(&g_battle, g_cells, deps, 3u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_PLAYER_COMMANDER_DEFEATED) == TAC_BATTLE_ERR_NONE,
          "init map with no player commander");
    g_battle.units[0].alive = 0u;
    g_battle.units[1].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_ONGOING,
          "no player commander: all players dead is not defeat");

    /* player commander defeated AND all enemies defeated -> defeat first */
    deps[0] = FX_DEPLOYMENTS[0];
    deps[0].commander = 1u;
    deps[1] = FX_DEPLOYMENTS[1];
    deps[2] = FX_DEPLOYMENTS[2];
    deps[3] = FX_DEPLOYMENTS[3];
    CHECK(custom_init(&g_battle, g_cells, deps, 4u, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_PLAYER_COMMANDER_DEFEATED) == TAC_BATTLE_ERR_NONE,
          "init commander defeat-first map");
    g_battle.units[0].alive = 0u;
    g_battle.units[2].alive = 0u;
    g_battle.units[3].alive = 0u;
    CHECK(tac_battle_check_objectives(&g_battle) == TAC_RESULT_DEFEAT,
          "defeat first for commander conditions");

    CHECK(tac_battle_check_objectives(NULL) == TAC_RESULT_ONGOING, "null objective check");
    return 0;
}

static int test_turn_flow(void)
{
    tac_battle_event events[8];
    int n;

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init turn flow");
    n = 0;
    CHECK(tac_battle_move_unit(&g_battle, 0, 5, 8) == TAC_BATTLE_ERR_NONE, "Rin moves");
    CHECK(tac_battle_end_player_phase(&g_battle, events, 8, &n) == TAC_BATTLE_ERR_NONE,
          "end player phase");
    CHECK(n == 1 && events[0].type == TAC_EV_PHASE_CHANGED, "phase event emitted");
    CHECK(events[0].value == TAC_PHASE_ENEMY && events[0].extra == 1, "enemy phase event data");
    CHECK(g_battle.phase == TAC_PHASE_ENEMY, "phase is enemy");
    CHECK(g_battle.turn == 1u, "turn stays 1 in enemy phase");
    CHECK(g_battle.units[0].acted == 1u && g_battle.units[0].moved == 0u,
          "living player marked acted on end turn");
    CHECK(g_battle.units[1].acted == 1u, "second player marked acted");
    CHECK(g_battle.units[2].acted == 0u && g_battle.units[3].acted == 0u &&
              g_battle.units[4].acted == 0u,
          "enemies not acted at phase start");
    n = 0;
    CHECK(tac_battle_end_player_phase(&g_battle, events, 8, &n) == TAC_BATTLE_ERR_STATE,
          "end turn rejected in enemy phase");
    CHECK(n == 0, "rejected end turn emits no event");

    /* enemy order: living, not acted, runtime index order */
    CHECK(tac_battle_next_enemy(&g_battle) == 2, "first enemy is raider 2");
    g_battle.units[2].acted = 1u;
    CHECK(tac_battle_next_enemy(&g_battle) == 3, "second enemy is raider 3");
    g_battle.units[3].alive = 0u;
    CHECK(tac_battle_next_enemy(&g_battle) == 4, "dead raider skipped, archer next");
    g_battle.units[4].acted = 1u;
    CHECK(tac_battle_next_enemy(&g_battle) == -1, "no living unacted enemy left");
    g_battle.units[3].alive = 1u;
    g_battle.units[3].acted = 1u;
    CHECK(tac_battle_next_enemy(&g_battle) == -1, "all enemies acted -> -1");

    /* next player phase */
    g_battle.units[1].alive = 0u;
    g_battle.units[1].acted = 1u;
    n = 0;
    CHECK(tac_battle_start_player_phase(&g_battle, events, 8, &n) == TAC_BATTLE_ERR_NONE,
          "start player phase");
    CHECK(n == 1 && events[0].type == TAC_EV_PHASE_CHANGED, "player phase event");
    CHECK(events[0].value == TAC_PHASE_PLAYER && events[0].extra == 2,
          "player phase event turn 2");
    CHECK(g_battle.turn == 2u && g_battle.phase == TAC_PHASE_PLAYER, "turn 2 player phase");
    CHECK(g_battle.units[0].acted == 0u && g_battle.units[2].acted == 0u &&
              g_battle.units[3].acted == 0u && g_battle.units[4].acted == 0u,
          "acted reset for living units");
    CHECK(g_battle.units[1].acted == 1u, "dead unit record untouched");
    CHECK(g_battle.units[4].moved == 0u, "moved reset for living units");
    CHECK(tac_battle_next_enemy(&g_battle) == -1, "next_enemy is -1 in player phase");
    CHECK(tac_battle_start_player_phase(&g_battle, events, 8, &n) == TAC_BATTLE_ERR_STATE,
          "start player phase rejected in player phase");
    CHECK(tac_battle_end_player_phase(&g_battle, NULL, 0, NULL) == TAC_BATTLE_ERR_NONE,
          "end turn works without event buffer");
    CHECK(g_battle.phase == TAC_PHASE_ENEMY, "phase enemy without buffer");

    /* objective check runs when entering the next player phase */
    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init phase objective");
    g_battle.phase = TAC_PHASE_ENEMY;
    g_battle.units[2].alive = 0u;
    g_battle.units[3].alive = 0u;
    g_battle.units[4].alive = 0u;
    n = 0;
    CHECK(tac_battle_start_player_phase(&g_battle, events, 8, &n) == TAC_BATTLE_ERR_NONE,
          "player phase starts with objective change");
    CHECK(g_battle.result == TAC_RESULT_VICTORY, "objective checked on player phase entry");
    CHECK(g_battle.turn == 2u, "turn incremented even when result freezes");
    CHECK(tac_battle_next_enemy(&g_battle) == -1, "frozen battle has no next enemy");

    CHECK(tac_battle_end_player_phase(NULL, events, 8, &n) == TAC_BATTLE_ERR_ARG,
          "null end turn");
    CHECK(tac_battle_start_player_phase(NULL, events, 8, &n) == TAC_BATTLE_ERR_ARG,
          "null start phase");
    CHECK(tac_battle_next_enemy(NULL) == -1, "null next enemy");
    return 0;
}

static int snapshot_restore_unchanged(tac_battle_snapshot *snap, const char *message)
{
    int err;

    memcpy(&g_backup, &g_battle, sizeof(g_battle));
    err = tac_battle_snapshot_restore(&g_battle, snap);
    CHECK(err != TAC_BATTLE_ERR_NONE, message);
    CHECK(memcmp(&g_battle, &g_backup, sizeof(g_battle)) == 0,
          "rejected snapshot leaves battle unchanged");
    return 0;
}

static int test_snapshot(void)
{
    tac_battle_snapshot snap;
    tac_battle_snapshot bad;
    int i;

    CHECK(fx_init(&g_battle, g_cells, g_tiles) == TAC_BATTLE_ERR_NONE, "init snapshot");
    CHECK(tac_battle_snapshot_save(NULL, &snap) == TAC_BATTLE_ERR_ARG, "save null battle");
    CHECK(tac_battle_snapshot_save(&g_battle, NULL) == TAC_BATTLE_ERR_ARG, "save null out");
    CHECK(tac_battle_snapshot_restore(&g_battle, NULL) == TAC_BATTLE_ERR_ARG, "restore null");
    CHECK(tac_battle_snapshot_restore(NULL, &snap) == TAC_BATTLE_ERR_ARG, "restore null battle");
    {
        static tac_battle zeroed;
        memset(&zeroed, 0, sizeof(zeroed));
        CHECK(tac_battle_snapshot_restore(&zeroed, &snap) == TAC_BATTLE_ERR_ARG,
              "restore into an uninitialized battle rejected");
    }

    /* build some non-trivial state and save it */
    CHECK(tac_battle_move_unit(&g_battle, 0, 6, 8) == TAC_BATTLE_ERR_NONE, "Rin moves");
    g_battle.units[0].hp = 13;
    g_battle.units[1].hp = 15;
    g_battle.units[2].acted = 1u;
    g_battle.rng = 0x1234567u;
    CHECK(tac_battle_snapshot_save(&g_battle, &snap) == TAC_BATTLE_ERR_NONE, "snapshot saved");
    CHECK(snap.turn == 1u && snap.phase == TAC_PHASE_PLAYER && snap.result == TAC_RESULT_ONGOING,
          "snapshot header fields");
    CHECK(snap.unit_count == 5u && snap.rng == 0x1234567u, "snapshot count and rng");
    CHECK(memcmp(snap.units, g_battle.units, sizeof(snap.units)) == 0, "snapshot units copy");

    /* mutate through the API, then restore */
    CHECK(tac_battle_cancel_move(&g_battle, 0) == TAC_BATTLE_ERR_NONE, "cancel move");
    g_battle.units[0].hp = 8;
    CHECK(tac_battle_use_item(&g_battle, 0, 1, NULL, 0, NULL) == TAC_BATTLE_ERR_NONE,
          "use item after snapshot");
    CHECK(tac_battle_end_player_phase(&g_battle, NULL, 0, NULL) == TAC_BATTLE_ERR_NONE,
          "end phase after snapshot");
    g_battle.rng = 99u;
    CHECK(tac_battle_snapshot_restore(&g_battle, &snap) == TAC_BATTLE_ERR_NONE,
          "valid snapshot restores");
    CHECK(g_battle.turn == snap.turn && g_battle.phase == snap.phase &&
              g_battle.result == snap.result && g_battle.rng == snap.rng &&
              g_battle.unit_count == snap.unit_count,
          "restored header matches snapshot");
    CHECK(memcmp(g_battle.units, snap.units, sizeof(snap.units)) == 0,
          "restored unit records match snapshot");
    CHECK(g_battle.units[0].x == 6u && g_battle.units[0].moved == 1u &&
              g_battle.units[0].hp == 13 && g_battle.units[0].inv_uses[1] == 2u &&
              g_battle.units[0].acted == 0u,
          "Rin state restored");
    CHECK(g_battle.units[2].acted == 1u, "enemy acted flag restored");
    CHECK(g_battle.overlay_valid == 0u, "restore invalidates overlay");

    /* rejections: every corrupt snapshot leaves the battle byte-identical */
    bad = snap;
    bad.unit_count = 4u;
    if (snapshot_restore_unchanged(&bad, "wrong unit_count rejected")) return 1;
    bad = snap;
    bad.phase = 2u;
    if (snapshot_restore_unchanged(&bad, "bad phase rejected")) return 1;
    bad = snap;
    bad.result = 3u;
    if (snapshot_restore_unchanged(&bad, "bad result rejected")) return 1;
    bad = snap;
    bad.turn = 0u;
    if (snapshot_restore_unchanged(&bad, "zero turn rejected")) return 1;
    bad = snap;
    bad.rng = 0u;
    if (snapshot_restore_unchanged(&bad, "zero rng rejected")) return 1;

    bad = snap;
    bad.units[0].level = 0u;
    if (snapshot_restore_unchanged(&bad, "level 0 rejected")) return 1;
    bad = snap;
    bad.units[0].level = 21u;
    if (snapshot_restore_unchanged(&bad, "level 21 rejected")) return 1;
    bad = snap;
    bad.units[0].xp = 100u;
    if (snapshot_restore_unchanged(&bad, "xp 100 rejected")) return 1;
    bad = snap;
    bad.units[0].hp = 21;
    if (snapshot_restore_unchanged(&bad, "hp above max rejected")) return 1;
    bad = snap;
    bad.units[0].hp = -1;
    if (snapshot_restore_unchanged(&bad, "negative hp rejected")) return 1;
    bad = snap;
    bad.units[0].hp = 0;
    if (snapshot_restore_unchanged(&bad, "living unit with 0 HP rejected")) return 1;
    bad = snap;
    bad.units[0].x = (uint8_t)FX_WIDTH;
    if (snapshot_restore_unchanged(&bad, "tile x out of bounds rejected")) return 1;
    bad = snap;
    bad.units[0].origin_y = (uint8_t)FX_HEIGHT;
    if (snapshot_restore_unchanged(&bad, "origin tile out of bounds rejected")) return 1;
    bad = snap;
    bad.units[1].x = bad.units[0].x;
    bad.units[1].y = bad.units[0].y;
    if (snapshot_restore_unchanged(&bad, "duplicate living positions rejected")) return 1;
    bad = snap;
    bad.units[0].commander = 2u;
    if (snapshot_restore_unchanged(&bad, "bad commander flag rejected")) return 1;

    bad = snap;
    bad.units[1].inv_count = 0u;
    if (snapshot_restore_unchanged(&bad, "empty inventory rejected")) return 1;
    bad = snap;
    bad.units[0].inv_count = 9u;
    if (snapshot_restore_unchanged(&bad, "inventory count 9 rejected")) return 1;
    bad = snap;
    bad.units[0].inv_kind[0] = 7u;
    if (snapshot_restore_unchanged(&bad, "bad inventory kind rejected")) return 1;
    bad = snap;
    bad.units[0].equipment = 5;
    if (snapshot_restore_unchanged(&bad, "equipment out of range rejected")) return 1;
    bad = snap;
    bad.units[0].equipment = 1;
    if (snapshot_restore_unchanged(&bad, "equipment pointing at item rejected")) return 1;
    bad = snap;
    bad.units[0].equipment = -2;
    if (snapshot_restore_unchanged(&bad, "negative non-sentinel equipment rejected")) return 1;
    bad = snap;
    bad.units[0].equipment = 0;
    bad.units[0].inv_def[0] = 1u; /* maul is not usable by the wayfinder class */
    if (snapshot_restore_unchanged(&bad, "incompatible equipped weapon rejected")) return 1;
    bad = snap;
    bad.units[0].inv_def[0] = 9u;
    if (snapshot_restore_unchanged(&bad, "unknown weapon def rejected")) return 1;
    bad = snap;
    bad.units[0].inv_def[1] = 4u;
    if (snapshot_restore_unchanged(&bad, "unknown item def rejected")) return 1;
    bad = snap;
    bad.units[0].inv_uses[0] = 0u;
    if (snapshot_restore_unchanged(&bad, "weapon with 0 uses rejected")) return 1;
    bad = snap;
    bad.units[0].inv_uses[0] = 31u;
    if (snapshot_restore_unchanged(&bad, "weapon uses above max rejected")) return 1;
    bad = snap;
    bad.units[0].inv_uses[1] = 3u;
    if (snapshot_restore_unchanged(&bad, "item uses above max rejected")) return 1;

    bad = snap;
    bad.units[0].class_index = 1u;
    if (snapshot_restore_unchanged(&bad, "class mismatch rejected")) return 1;
    bad = snap;
    bad.units[0].team = TAC_TEAM_ENEMY;
    if (snapshot_restore_unchanged(&bad, "team mismatch rejected")) return 1;
    bad = snap;
    bad.units[2].team = 2u;
    if (snapshot_restore_unchanged(&bad, "invalid team value rejected")) return 1;
    bad = snap;
    bad.units[0].def_index = 4u;
    if (snapshot_restore_unchanged(&bad, "unknown unit def rejected")) return 1;
    bad = snap;
    bad.units[0].alive = 2u;
    if (snapshot_restore_unchanged(&bad, "invalid alive flag rejected")) return 1;

    /* an unarmed unit is valid */
    bad = snap;
    bad.units[0].equipment = (int8_t)TAC_NO_INDEX;
    CHECK(tac_battle_snapshot_restore(&g_battle, &bad) == TAC_BATTLE_ERR_NONE,
          "unarmed unit snapshot accepted");
    CHECK(g_battle.units[0].equipment == TAC_NO_INDEX, "unarmed equipment restored");
    CHECK(tac_battle_snapshot_restore(&g_battle, &snap) == TAC_BATTLE_ERR_NONE,
          "armed snapshot restores after unarmed");

    /* dead units are allowed with 0 HP and an acted flag */
    bad = snap;
    bad.units[2].alive = 0u;
    bad.units[2].hp = 0;
    bad.units[2].acted = 1u;
    CHECK(tac_battle_snapshot_restore(&g_battle, &bad) == TAC_BATTLE_ERR_NONE,
          "defeated unit snapshot accepted");
    CHECK(g_battle.units[2].alive == 0u && g_battle.units[2].hp == 0, "defeated unit restored");
    CHECK(tac_battle_unit_at(&g_battle, 12, 3) == -1, "defeated unit removed from grid");
    CHECK(tac_battle_snapshot_restore(&g_battle, &snap) == TAC_BATTLE_ERR_NONE,
          "original snapshot restores again");
    for (i = 0; i < 5; i++) {
        CHECK(memcmp(&g_battle.units[i], &snap.units[i], sizeof(tac_unit)) == 0,
              "unit record round-trip");
    }
    return 0;
}

static int test_arena_and_large_map(void)
{
    tac_arena arena;
    tac_arena small;
    tac_battle *battle;
    uint8_t small_buf[64];
    int i;
    uint32_t state_bytes = tac_battle_state_bytes();

    CHECK(state_bytes > 0u && state_bytes <= 512u * 1024u, "battle state under 512 KiB");

    memset(g_cells64, FX_PLAIN, sizeof(g_cells64));
    memset(g_tiles64, 0, sizeof(g_tiles64));
    /* 32 units on distinct tiles of a 64x64 map: 16 player (even) and 16 enemy (odd) */
    for (i = 0; i < 32; i++) {
        g_deps64[i].unit_def = (i % 2 == 0) ? (uint8_t)FX_RIN : (uint8_t)FX_RAIDER;
        g_deps64[i].x = (uint8_t)(i % 16);
        g_deps64[i].y = (uint8_t)((i / 16) * 2 + 1);
        g_deps64[i].commander = (i == 0) ? 1u : 0u;
    }
    g_map64 = fx_make_map(g_cells64, g_tiles64, 64u, 64u, g_deps64, 32u);
    g_defs64 = fx_make_defs(&g_map64);
    g_defs64.terrains = FX_TERRAINS;
    g_defs64.terrain_count = 5u;

    tac_arena_init(&arena, g_arena_buf, (uint32_t)sizeof(g_arena_buf), "battle");
    battle = tac_battle_create(&arena, &g_defs64, 11u);
    CHECK(battle != NULL, "64x64 map with 32 units fits the battle arena");
    CHECK(battle->unit_count == 32u, "32 units deployed");
    CHECK(battle->width == 64u && battle->height == 64u, "64x64 dims");
    CHECK(arena.used >= state_bytes, "arena used covers the battle state");
    CHECK(arena.used <= state_bytes + 15u, "arena used has only alignment slack");
    CHECK(arena.used <= 512u * 1024u, "arena used within 512 KiB");
    CHECK(tac_battle_unit_at(battle, 0, 1) == 0, "first unit at 0,1");
    CHECK(tac_battle_unit_at(battle, 15, 3) == 31, "last unit at 15,3");
    CHECK(tac_battle_refresh_reach(battle, 0) == TAC_BATTLE_ERR_NONE, "reach on 64x64 map");
    CHECK((battle->overlay[1 * 64 + 0] & (TAC_OVERLAY_MOVE | TAC_OVERLAY_DEST)) ==
              (TAC_OVERLAY_MOVE | TAC_OVERLAY_DEST),
          "start tile reachable on large map");
    CHECK((battle->overlay[2 * 64 + 0] & TAC_OVERLAY_DEST) != 0u,
          "free tile below is a destination");
    CHECK(tac_battle_move_unit(battle, 0, 0, 2) == TAC_BATTLE_ERR_NONE, "move on 64x64 map");
    CHECK(battle->units[0].x == 0u && battle->units[0].y == 2u, "unit moved on large map");
    CHECK(tac_battle_refresh_reach(battle, 31) == TAC_BATTLE_ERR_NONE,
          "enemy reach on large map");
    CHECK(tac_battle_move_unit(battle, 31, 15, 4) == TAC_BATTLE_ERR_NONE,
          "enemy moves on 64x64 map");
    CHECK(battle->units[31].x == 15u && battle->units[31].y == 4u, "enemy at 15,4");

    /* second create resets the arena and reuses it */
    battle = tac_battle_create(&arena, &g_defs64, 12u);
    CHECK(battle != NULL && battle->rng == 12u && battle->units[0].y == 1u,
          "re-create resets battle state in the arena");
    CHECK(arena.used <= state_bytes + 15u, "arena reused without growth");

    /* arena too small */
    tac_arena_init(&small, small_buf, (uint32_t)sizeof(small_buf), "small");
    CHECK(tac_battle_create(&small, &g_defs64, 11u) == NULL, "small arena rejected");
    CHECK(small.used == 0u, "failed create resets arena");

    /* map wider than 64 rejected against the 64-wide defs */
    g_map64.width = 65u;
    CHECK(tac_battle_init(&g_battle, &g_defs64, 11u) == TAC_BATTLE_ERR_ARG,
          "65-wide map rejected in large defs");
    g_map64.width = 64u;
    CHECK(tac_battle_init(&g_battle, &g_defs64, 0u) == TAC_BATTLE_ERR_ARG,
          "zero seed rejected in large defs");
    CHECK(tac_battle_init(&g_battle, &g_defs64, 11u) == TAC_BATTLE_ERR_NONE,
          "static init of 64x64 map succeeds");
    CHECK(g_battle.unit_count == 32u, "static 64x64 init unit count");
    return 0;
}

int main(void)
{
    if (test_init() != 0) {
        return 1;
    }
    if (test_overlay_reach() != 0) {
        return 1;
    }
    if (test_move_and_cancel() != 0) {
        return 1;
    }
    if (test_wait() != 0) {
        return 1;
    }
    if (test_items() != 0) {
        return 1;
    }
    if (test_objectives() != 0) {
        return 1;
    }
    if (test_turn_flow() != 0) {
        return 1;
    }
    if (test_snapshot() != 0) {
        return 1;
    }
    if (test_arena_and_large_map() != 0) {
        return 1;
    }
    printf("battle test ok (battle state %u B, cap 524288 B)\n",
           (unsigned)tac_battle_state_bytes());
    return 0;
}
