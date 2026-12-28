#ifndef TACTICA_INPUT_H
#define TACTICA_INPUT_H

#include <stdint.h>

#define TAC_PAD_UP      (1u << 0)
#define TAC_PAD_DOWN    (1u << 1)
#define TAC_PAD_LEFT    (1u << 2)
#define TAC_PAD_RIGHT   (1u << 3)
#define TAC_PAD_CONFIRM (1u << 4)
#define TAC_PAD_CANCEL  (1u << 5)
#define TAC_PAD_MENU    (1u << 6)
#define TAC_PAD_DANGER  (1u << 7)

typedef enum {
    TAC_ACTION_UP = 0,
    TAC_ACTION_DOWN,
    TAC_ACTION_LEFT,
    TAC_ACTION_RIGHT,
    TAC_ACTION_CONFIRM,
    TAC_ACTION_CANCEL,
    TAC_ACTION_MENU,
    TAC_ACTION_DANGER,
    TAC_ACTION_COUNT
} tac_action;

typedef struct {
    uint32_t buttons;   /* TAC_PAD_* bits */
    uint8_t lx;         /* analog stick X, 0..255, center 128 */
    uint8_t ly;         /* analog stick Y, 0..255, center 128 */
} tac_raw_pad;

typedef struct {
    uint32_t held;
    uint32_t pressed;
    uint32_t released;
    uint32_t triggered;
    uint32_t held_ms[TAC_ACTION_COUNT];
    uint32_t next_repeat_ms[TAC_ACTION_COUNT];
    uint32_t press_order[TAC_ACTION_COUNT];
    uint32_t press_counter;
    int8_t active_dir;
    int8_t move_x;
    int8_t move_y;
} tac_input;

void tac_input_reset(tac_input *input);
void tac_input_update(tac_input *input, const tac_raw_pad *raw, uint32_t dt_ms);
int tac_input_held(const tac_input *input, tac_action action);
int tac_input_pressed(const tac_input *input, tac_action action);
int tac_input_triggered(const tac_input *input, tac_action action);

/* Implemented by the platform input backend. Reads the pad once per call. */
void tac_input_poll(tac_input *input, uint32_t dt_ms);

#endif
