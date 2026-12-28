#ifndef TACTICA_CORE_H
#define TACTICA_CORE_H

#include <stdint.h>

#include "tactica/input.h"

typedef struct {
    void *user;
    void (*update)(void *user, const tac_input *input, uint32_t tick_ms);
    void (*draw)(void *user);
} tac_app;

/* Runs the 60 Hz frame loop until the platform requests exit. Returns 0 on exit. */
int tac_engine_run(const tac_app *app, void *user);

/* Print the fixed-arena and heap boot report for the current platform. */
void tac_core_log_memory(void);

#endif
