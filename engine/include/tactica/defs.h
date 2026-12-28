#ifndef TACTICA_DEFS_H
#define TACTICA_DEFS_H

#include <stdint.h>

#define TAC_MAX_UNITS 32
#define TAC_MAX_INVENTORY 8
#define TAC_MAP_MAX_WIDTH 64
#define TAC_MAP_MAX_HEIGHT 64
#define TAC_MAP_MAX_TILES (TAC_MAP_MAX_WIDTH * TAC_MAP_MAX_HEIGHT)
#define TAC_NO_INDEX (-1)

typedef enum {
    TAC_STAT_HP = 0,
    TAC_STAT_STRENGTH,
    TAC_STAT_MAGIC,
    TAC_STAT_SKILL,
    TAC_STAT_SPEED,
    TAC_STAT_LUCK,
    TAC_STAT_DEFENSE,
    TAC_STAT_RESISTANCE,
    TAC_STAT_MOVEMENT,
    TAC_STAT_COUNT
} tac_stat;

#define TAC_GROWTH_STAT_COUNT 8

typedef enum {
    TAC_MOVE_FOOT = 0,
    TAC_MOVE_HEAVY,
    TAC_MOVE_CAVALRY,
    TAC_MOVE_FLYER,
    TAC_MOVE_TYPE_COUNT
} tac_move_type;

typedef enum {
    TAC_DAMAGE_PHYSICAL = 0,
    TAC_DAMAGE_MAGIC = 1
} tac_damage_type;

typedef enum {
    TAC_INV_WEAPON = 0,
    TAC_INV_ITEM = 1
} tac_inv_kind;

typedef enum {
    TAC_VICTORY_DEFEAT_ALL_ENEMIES = 0,
    TAC_VICTORY_DEFEAT_ENEMY_COMMANDER = 1
} tac_victory_condition;

typedef enum {
    TAC_DEFEAT_ALL_PLAYERS_DEFEATED = 0,
    TAC_DEFEAT_PLAYER_COMMANDER_DEFEATED = 1
} tac_defeat_condition;

typedef struct {
    const char *id;
    const char *name;
    const char *note;
    uint8_t tile_index;
    uint8_t defense_bonus;
    uint8_t resistance_bonus;
    uint8_t move_costs[TAC_MOVE_TYPE_COUNT]; /* 0 is impassable */
} tac_terrain_def;

typedef struct {
    const char *id;
    const char *name;
    uint8_t movement_type;
    int16_t base_stats[TAC_STAT_COUNT];
    uint8_t growths[TAC_STAT_COUNT]; /* first 8 stats are used */
    uint32_t weapon_types;           /* bit n set: weapon_type n is usable */
    uint8_t sprite_id;
} tac_class_def;

typedef struct {
    const char *id;
    const char *name;
    uint8_t weapon_type;
    uint8_t damage_type;
    int16_t might;
    int16_t hit;
    int16_t critical;
    uint8_t min_range;
    uint8_t max_range;
    uint8_t uses;
} tac_weapon_def;

typedef struct {
    const char *id;
    const char *name;
    int16_t heal_amount;
    uint8_t uses;
} tac_item_def;

typedef struct {
    const char *id;
    const char *name;
    uint8_t team;
    uint8_t class_index;
    uint8_t level;
    uint8_t experience;
    int16_t stat_modifiers[TAC_STAT_COUNT];
    uint8_t inv_count;
    uint8_t inv_kind[TAC_MAX_INVENTORY];
    uint8_t inv_def[TAC_MAX_INVENTORY];
    int8_t equipment; /* inventory index or TAC_NO_INDEX */
    uint8_t xp_reward;
    uint8_t sprite_id;
} tac_unit_def;

typedef struct {
    uint8_t unit_def;
    uint8_t x;
    uint8_t y;
    uint8_t commander;
} tac_deployment;

typedef struct {
    const char *id;
    const char *name;
    uint16_t width;
    uint16_t height;
    uint16_t tile_size;
    const uint8_t *cells; /* terrain index per tile; NULL terrain 0 */
    const uint8_t *tiles; /* visual tile per tile; NULL uses terrain tile */
    uint8_t victory;      /* tac_victory_condition */
    uint8_t defeat;       /* tac_defeat_condition */
    uint8_t deployment_count;
    const tac_deployment *deployments;
} tac_map_def;

typedef struct {
    const tac_terrain_def *terrains;
    uint8_t terrain_count;
    const tac_class_def *classes;
    uint8_t class_count;
    const tac_weapon_def *weapons;
    uint8_t weapon_count;
    const tac_item_def *items;
    uint8_t item_count;
    const tac_unit_def *units;
    uint8_t unit_count;
    const tac_map_def *map;
} tac_battle_defs;

#endif
