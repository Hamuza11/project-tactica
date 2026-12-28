#ifndef TACTICA_UNITS_H
#define TACTICA_UNITS_H

#include "tactica/defs.h"
#include "tactica/types.h"

typedef struct {
    uint8_t def_index;   /* index into battle defs units */
    uint8_t class_index; /* copied from the unit definition */
    uint8_t team;
    uint8_t commander;
    uint8_t alive;
    uint8_t acted;
    uint8_t moved;
    uint8_t x;
    uint8_t y;
    uint8_t origin_x;
    uint8_t origin_y;
    uint8_t level; /* 1..20 */
    uint8_t xp;    /* 0..99 */
    int16_t hp;    /* 0..stats[HP] */
    int16_t stats[TAC_STAT_COUNT]; /* HP entry is max HP */
    int8_t equipment;              /* inventory index or TAC_NO_INDEX */
    uint8_t inv_count;
    uint8_t inv_kind[TAC_MAX_INVENTORY];
    uint8_t inv_def[TAC_MAX_INVENTORY];
    uint8_t inv_uses[TAC_MAX_INVENTORY];
    uint8_t sprite_id;
    uint8_t xp_reward;
} tac_unit;

/* Fill a runtime unit from its definition. Returns 0 or -1 for invalid data. */
int tac_units_init(tac_unit *unit, const tac_battle_defs *defs,
                   uint8_t unit_def_index, int x, int y, uint8_t commander);

/* Resolve class base stats plus modifiers into unit->stats and unit->hp. */
int tac_units_resolve(tac_unit *unit, const tac_battle_defs *defs);

int tac_unit_weapon_compatible(const tac_battle_defs *defs, const tac_unit *unit,
                               uint8_t weapon_def);
/* Inventory index of the equipped, compatible weapon, or -1. */
int tac_unit_equipped_weapon_index(const tac_battle_defs *defs, const tac_unit *unit);
const tac_weapon_def *tac_unit_weapon_def(const tac_battle_defs *defs,
                                          const tac_unit *unit);
const tac_item_def *tac_inventory_item_def(const tac_battle_defs *defs,
                                           const tac_unit *unit, int inv_index);
uint8_t tac_inventory_max_uses(const tac_battle_defs *defs, uint8_t kind,
                               uint8_t def_index);
/* Remove one inventory entry and fix the equipment index. */
int tac_inventory_remove(tac_unit *unit, int inv_index);

#endif
