#ifndef TACTICA_BATTLEFIELD_H
#define TACTICA_BATTLEFIELD_H

#include <stdint.h>

#include "tactica/input.h"
#include "tactica/map.h"

#define TAC_BF_MAX_UNITS 32
#define TAC_BF_NO_UNIT (-1)

typedef enum {
    TAC_TEAM_PLAYER = 0,
    TAC_TEAM_ENEMY = 1
} tac_team;

typedef struct {
    const char *name;
    const char *note;
    uint8_t tile_index;      /* default visual tile */
    uint8_t defense_bonus;
    uint8_t move_cost;       /* 0 means impassable on foot */
} tac_terrain_info;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t tile_size;
    uint16_t viewport_w;
    uint16_t viewport_h;
    const uint8_t *cells;    /* terrain index per tile, width * height */
    const uint8_t *tiles;    /* optional visual tile override, same size */
    const tac_terrain_info *terrains;
    uint8_t terrain_count;
} tac_map_desc;

typedef struct {
    const char *name;
    const char *class_name;
    tac_team team;
    uint8_t level;
    uint8_t x;
    uint8_t y;
    uint8_t hp;
    uint8_t max_hp;
    uint8_t strength;
    uint8_t defense;
    uint8_t speed;
    uint8_t movement;
    uint8_t sprite_id;
} tac_bf_unit;

typedef enum {
    TAC_BF_STATUS_NONE = 0,
    TAC_BF_STATUS_SELECTED,
    TAC_BF_STATUS_DESELECTED,
    TAC_BF_STATUS_NO_UNIT,
    TAC_BF_STATUS_NOT_PLAYER
} tac_bf_status;

typedef struct {
    tac_camera camera;
    uint8_t cursor_x;
    uint8_t cursor_y;
    int16_t selected;        /* unit index or TAC_BF_NO_UNIT */
    int16_t status_unit;     /* unit related to the last status, or -1 */
    uint8_t status;          /* tac_bf_status */
} tac_battlefield;

enum {
    TAC_BF_EVENT_MOVED = 1,
    TAC_BF_EVENT_SELECTED = 2,
    TAC_BF_EVENT_DESELECTED = 4,
    TAC_BF_EVENT_REFUSED = 8
};

void tac_bf_init(tac_battlefield *field, const tac_map_desc *map,
                 uint8_t cursor_x, uint8_t cursor_y);
int tac_bf_handle_input(tac_battlefield *field, const tac_map_desc *map,
                        const tac_bf_unit *units, uint8_t unit_count,
                        const tac_input *input);
int tac_bf_terrain_index_at(const tac_map_desc *map, int x, int y);
int tac_bf_tile_index_at(const tac_map_desc *map, int x, int y);
const tac_terrain_info *tac_bf_terrain_at(const tac_map_desc *map, int x, int y);
int tac_bf_unit_at(const tac_bf_unit *units, uint8_t unit_count, int x, int y);

#endif
