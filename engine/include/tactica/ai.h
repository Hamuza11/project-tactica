#ifndef TACTICA_AI_H
#define TACTICA_AI_H

#include "tactica/battle.h"

#define TAC_AI_MAX_PATH 64
#define TAC_AI_NO_TARGET 0xFFu

typedef struct {
    uint8_t unit_index;
    uint8_t target; /* unit index or TAC_AI_NO_TARGET */
    uint8_t attacked;
    uint8_t dest_x;
    uint8_t dest_y;
    uint8_t path_len; /* tiles from start to destination, inclusive */
    uint8_t path_x[TAC_AI_MAX_PATH];
    uint8_t path_y[TAC_AI_MAX_PATH];
} tac_ai_plan;

/* Compute the plan for one enemy without changing battle state (scratch only). */
int tac_ai_plan_action(tac_battle *battle, int enemy_index, tac_ai_plan *plan);
/* Apply a plan: move, attack or wait, then emit ai_action_done. */
int tac_ai_execute(tac_battle *battle, const tac_ai_plan *plan,
                   tac_battle_event *events, int event_cap, int *io_count);
int tac_ai_take_action(tac_battle *battle, int enemy_index, tac_ai_plan *plan,
                       tac_battle_event *events, int event_cap, int *io_count);

#endif
