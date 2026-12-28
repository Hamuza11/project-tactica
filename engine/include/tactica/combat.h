#ifndef TACTICA_COMBAT_H
#define TACTICA_COMBAT_H

#include "tactica/battle.h"

typedef struct {
    uint8_t valid;
    uint8_t kills;
    uint8_t has_counter;
    uint8_t counter_kills;
    int16_t damage;
    int16_t crit_damage;
    int16_t hit;
    int16_t crit;
    int16_t counter_damage;
    int16_t counter_crit_damage;
    int16_t counter_hit;
    int16_t counter_crit;
} tac_combat_preview;

uint32_t tac_rng_next(uint32_t *state);

/* Preview with the attacker placed on (ax, ay). Changes no state and no RNG. */
int tac_combat_preview_at(const tac_battle *battle, int attacker, int defender,
                          int ax, int ay, tac_combat_preview *out);
int tac_combat_get_preview(const tac_battle *battle, int attacker, int defender,
                           tac_combat_preview *out);
/* One attack: primary strike, optional counter, XP, acted flag, objectives.
   io_count may be NULL; otherwise events append and the count is updated. */
int tac_combat_resolve(tac_battle *battle, int attacker, int defender,
                       tac_battle_event *events, int event_cap, int *io_count);
int tac_unit_grant_xp(tac_battle *battle, int unit_index, int amount,
                      tac_battle_event *events, int event_cap, int *io_count);

#endif
