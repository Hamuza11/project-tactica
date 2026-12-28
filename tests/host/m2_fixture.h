#ifndef M2_FIXTURE_H
#define M2_FIXTURE_H

#include <string.h>

#include "tactica/ai.h"
#include "tactica/battle.h"
#include "tactica/combat.h"
#include "tactica/layout.h"
#include "tactica/ui.h"

/* Shared Milestone 2 fixture definitions, matching docs/examples. */

#define FX_PLAIN 0
#define FX_FOREST 1
#define FX_HILL 2
#define FX_WATER 3
#define FX_WALL 4
#define FX_WIDTH 16
#define FX_HEIGHT 12
#define FX_TILES (FX_WIDTH * FX_HEIGHT)

#define FX_RIN 0
#define FX_TOMA 1
#define FX_RAIDER 2
#define FX_ARCHER 3

static const tac_terrain_def FX_TERRAINS[5] = {
    { "plain", "Plain", "Open ground.", 0u, 0u, 0u, { 1u, 1u, 1u, 1u } },
    { "forest", "Forest", "Dense trees.", 1u, 1u, 0u, { 2u, 2u, 3u, 1u } },
    { "hill", "Hill", "High ground.", 2u, 2u, 0u, { 2u, 3u, 3u, 1u } },
    { "water", "Water", "Too deep on foot.", 3u, 0u, 0u, { 0u, 0u, 0u, 1u } },
    { "wall", "Ruin Wall", "Blocks movement.", 4u, 0u, 0u, { 0u, 0u, 0u, 0u } }
};

static const tac_class_def FX_CLASSES[4] = {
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

static const tac_weapon_def FX_WEAPONS[3] = {
    { "sunsteel_sabre", "Sunsteel Sabre", 0u, TAC_DAMAGE_PHYSICAL, 5, 95, 5, 1u, 1u, 30u },
    { "oakwood_maul", "Oakwood Maul", 1u, TAC_DAMAGE_PHYSICAL, 8, 75, 0, 1u, 1u, 25u },
    { "shortbow", "Shortbow", 2u, TAC_DAMAGE_PHYSICAL, 4, 85, 5, 2u, 2u, 25u }
};

static const tac_item_def FX_ITEMS[1] = {
    { "field_tonic", "Field Tonic", 10, 2u }
};

/* stat_modifiers index: hp, strength, magic, skill, speed, luck, defense,
   resistance, movement. */
static const tac_unit_def FX_UNITS[4] = {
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

static const tac_deployment FX_DEPLOYMENTS[5] = {
    { FX_RIN, 4u, 8u, 1u },    /* Rin, commander */
    { FX_TOMA, 3u, 9u, 0u },   /* Toma */
    { FX_RAIDER, 12u, 3u, 0u },
    { FX_RAIDER, 13u, 4u, 0u },
    { FX_ARCHER, 14u, 6u, 0u }
};

static inline tac_map_def fx_make_map(uint8_t *cells, uint8_t *tiles, uint16_t width,
                                      uint16_t height, const tac_deployment *deployments,
                                      uint8_t deployment_count)
{
    tac_map_def map;

    memset(&map, 0, sizeof(map));
    map.id = "fixture_map";
    map.name = "Fixture Map";
    map.width = width;
    map.height = height;
    map.tile_size = 16u;
    map.cells = cells;
    map.tiles = tiles;
    map.victory = (uint8_t)TAC_VICTORY_DEFEAT_ALL_ENEMIES;
    map.defeat = (uint8_t)TAC_DEFEAT_ALL_PLAYERS_DEFEATED;
    map.deployment_count = deployment_count;
    map.deployments = deployments;
    return map;
}

static inline tac_battle_defs fx_make_defs(const tac_map_def *map)
{
    tac_battle_defs defs;

    memset(&defs, 0, sizeof(defs));
    defs.terrains = FX_TERRAINS;
    defs.terrain_count = 5u;
    defs.classes = FX_CLASSES;
    defs.class_count = 4u;
    defs.weapons = FX_WEAPONS;
    defs.weapon_count = 3u;
    defs.items = FX_ITEMS;
    defs.item_count = 1u;
    defs.units = FX_UNITS;
    defs.unit_count = 4u;
    defs.map = map;
    return defs;
}

/* Plain 16x12 map with the five default deployments, seed 7. */
static inline int fx_init(tac_battle *battle, uint8_t *cells, uint8_t *tiles)
{
    static tac_map_def map;
    static tac_battle_defs defs;

    memset(cells, FX_PLAIN, FX_TILES);
    memset(tiles, 0, FX_TILES);
    map = fx_make_map(cells, tiles, FX_WIDTH, FX_HEIGHT, FX_DEPLOYMENTS, 5u);
    defs = fx_make_defs(&map);
    return tac_battle_init(battle, &defs, 7u);
}

static inline void fx_set_cell(uint8_t *cells, uint8_t *tiles, int x, int y, uint8_t terrain)
{
    cells[y * FX_WIDTH + x] = terrain;
    tiles[y * FX_WIDTH + x] = terrain;
}

static inline void fx_place(tac_battle *battle, int unit, int x, int y)
{
    tac_unit *u = &battle->units[unit];

    u->x = (uint8_t)x;
    u->y = (uint8_t)y;
    u->origin_x = (uint8_t)x;
    u->origin_y = (uint8_t)y;
}

#endif
