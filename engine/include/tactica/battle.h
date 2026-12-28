#ifndef TACTICA_BATTLE_H
#define TACTICA_BATTLE_H

#include "tactica/defs.h"
#include "tactica/map.h"
#include "tactica/memory.h"
#include "tactica/units.h"

typedef enum {
    TAC_PHASE_PLAYER = 0,
    TAC_PHASE_ENEMY = 1
} tac_phase;

typedef enum {
    TAC_RESULT_ONGOING = 0,
    TAC_RESULT_VICTORY = 1,
    TAC_RESULT_DEFEAT = 2
} tac_result;

#define TAC_BATTLE_ERR_NONE 0
#define TAC_BATTLE_ERR_ARG (-1)
#define TAC_BATTLE_ERR_STATE (-2) /* wrong phase, battle frozen or already moved */
#define TAC_BATTLE_ERR_UNIT (-3)  /* unknown, dead or acted unit */
#define TAC_BATTLE_ERR_DEST (-4)  /* tile is not a reachable destination */
#define TAC_BATTLE_ERR_ITEM (-5)  /* item is not usable */
#define TAC_BATTLE_ERR_ARENA (-6)
#define TAC_BATTLE_ERR_RANGE (-7) /* no valid attack target */

#define TAC_OVERLAY_MOVE 0x01u   /* reachable tile */
#define TAC_OVERLAY_DEST 0x02u   /* reachable destination */
#define TAC_OVERLAY_THREAT 0x04u /* attack range from a reachable destination */

#define TAC_MAX_EVENTS 48

typedef enum {
    TAC_EV_ATTACK_START = 1,
    TAC_EV_STRIKE_START,
    TAC_EV_STRIKE_MISS,
    TAC_EV_STRIKE_HIT,
    TAC_EV_WEAPON_BROKEN,
    TAC_EV_UNIT_DEFEATED,
    TAC_EV_LEVEL_UP,
    TAC_EV_ATTACK_END,
    TAC_EV_ITEM_USED,
    TAC_EV_AI_ACTION_DONE,
    TAC_EV_PHASE_CHANGED
} tac_event_type;

#define TAC_EV_FLAG_CRIT 0x01u
#define TAC_EV_FLAG_ATTACKED 0x01u

typedef struct {
    uint8_t type;
    uint8_t actor;
    uint8_t target;
    uint8_t flags;        /* crit bit, attack flag, or stat gain bitmask */
    uint8_t weapon_index; /* inventory index at strike_start */
    uint8_t item_def;     /* weapon/item definition index */
    int16_t value;        /* damage, healed HP, new level or phase */
    int16_t extra;        /* HP after a hit, or turn after a phase change */
} tac_battle_event;

typedef struct tac_battle {
    const tac_battle_defs *defs;
    uint16_t width;
    uint16_t height;
    uint16_t tile_size;
    uint16_t turn;
    uint8_t phase;
    uint8_t result;
    uint32_t rng;
    uint8_t unit_count;
    uint8_t reach_unit;
    uint8_t overlay_valid;
    tac_unit units[TAC_MAX_UNITS];
    uint8_t cells[TAC_MAP_MAX_TILES];
    uint8_t tiles[TAC_MAP_MAX_TILES];
    uint8_t overlay[TAC_MAP_MAX_TILES];
    uint8_t scratch[TAC_MAP_MAX_TILES]; /* occupancy or source scratch */
    uint16_t field[TAC_MAP_MAX_TILES];
    tac_reach_map reach;
} tac_battle;

typedef struct {
    uint16_t turn;
    uint8_t phase;
    uint8_t result;
    uint8_t unit_count;
    uint8_t reserved;
    uint32_t rng;
    tac_unit units[TAC_MAX_UNITS];
} tac_battle_snapshot;

void tac_events_push(tac_battle_event *events, int event_cap, int *count,
                     tac_battle_event event);

uint32_t tac_battle_state_bytes(void);
/* Resets arena, allocates the battle state from it and initializes the battle. */
tac_battle *tac_battle_create(tac_arena *arena, const tac_battle_defs *defs,
                              uint32_t seed);
int tac_battle_init(tac_battle *battle, const tac_battle_defs *defs,
                    uint32_t seed);
tac_grid tac_battle_grid(const tac_battle *battle);

int tac_battle_terrain_index(const tac_battle *battle, int x, int y);
const tac_terrain_def *tac_battle_terrain(const tac_battle *battle, int x, int y);
int tac_battle_tile_index(const tac_battle *battle, int x, int y);
int tac_battle_unit_at(const tac_battle *battle, int x, int y);

void tac_battle_invalidate_overlay(tac_battle *battle);
/* Build reach, destinations and move/threat overlay flags for one unit. */
int tac_battle_refresh_reach(tac_battle *battle, int unit_index);
int tac_battle_can_move_to(tac_battle *battle, int unit_index, int x, int y);
int tac_battle_move_unit(tac_battle *battle, int unit_index, int x, int y);
int tac_battle_cancel_move(tac_battle *battle, int unit_index);
int tac_battle_wait(tac_battle *battle, int unit_index);

int tac_battle_usable_items(const tac_battle *battle, int unit_index,
                            int *out_inventory, int cap);
int tac_battle_use_item(tac_battle *battle, int unit_index, int inv_index,
                        tac_battle_event *events, int event_cap, int *io_count);

int tac_battle_valid_targets(const tac_battle *battle, int attacker,
                             int *out_units, int cap);
int tac_battle_can_attack(const tac_battle *battle, int attacker, int defender);

/* Defeat is checked before victory. Freezes the battle when the result changes. */
int tac_battle_check_objectives(tac_battle *battle);
int tac_battle_end_player_phase(tac_battle *battle, tac_battle_event *events,
                                int event_cap, int *io_count);
int tac_battle_start_player_phase(tac_battle *battle, tac_battle_event *events,
                                  int event_cap, int *io_count);
/* Lowest-index living enemy that has not acted, or -1. */
int tac_battle_next_enemy(const tac_battle *battle);

int tac_battle_snapshot_save(const tac_battle *battle, tac_battle_snapshot *out);
/* Applies a snapshot only when every record validates; otherwise state is unchanged. */
int tac_battle_snapshot_restore(tac_battle *battle, const tac_battle_snapshot *snap);

#endif
