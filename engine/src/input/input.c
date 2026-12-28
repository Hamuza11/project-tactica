#include "tactica/input.h"

#include <string.h>

#define TAC_REPEAT_DELAY_MS 250u
#define TAC_REPEAT_INTERVAL_MS 90u
#define TAC_ANALOG_LOW 64
#define TAC_ANALOG_HIGH 192

static const uint32_t ACTION_BITS[TAC_ACTION_COUNT] = {
    TAC_PAD_UP,
    TAC_PAD_DOWN,
    TAC_PAD_LEFT,
    TAC_PAD_RIGHT,
    TAC_PAD_CONFIRM,
    TAC_PAD_CANCEL,
    TAC_PAD_MENU,
    TAC_PAD_DANGER
};

static int is_direction(int action)
{
    return action >= TAC_ACTION_UP && action <= TAC_ACTION_RIGHT;
}

static int abs_int(int value)
{
    return value < 0 ? -value : value;
}

void tac_input_reset(tac_input *input)
{
    int action;

    if (input == NULL) {
        return;
    }
    memset(input, 0, sizeof(*input));
    input->active_dir = -1;
    for (action = 0; action < TAC_ACTION_COUNT; action++) {
        input->next_repeat_ms[action] = TAC_REPEAT_DELAY_MS;
    }
}

void tac_input_update(tac_input *input, const tac_raw_pad *raw, uint32_t dt_ms)
{
    uint32_t buttons;
    uint32_t previous_held;
    uint32_t triggered;
    uint32_t due_mask;
    int dx;
    int dy;
    int active;
    int active_candidate;
    int action;

    if (input == NULL || raw == NULL) {
        return;
    }

    buttons = raw->buttons;
    dx = 0;
    dy = 0;
    if (raw->lx < TAC_ANALOG_LOW) {
        dx = -1;
    } else if (raw->lx > TAC_ANALOG_HIGH) {
        dx = 1;
    }
    if (raw->ly < TAC_ANALOG_LOW) {
        dy = -1;
    } else if (raw->ly > TAC_ANALOG_HIGH) {
        dy = 1;
    }

    /* One analog axis wins. Horizontal wins an exact tie. */
    if (dx != 0 && dy != 0) {
        int ax = abs_int((int)raw->lx - 128);
        int ay = abs_int((int)raw->ly - 128);
        if (ax >= ay) {
            dy = 0;
        } else {
            dx = 0;
        }
    }
    if (dx < 0) {
        buttons |= TAC_PAD_LEFT;
    } else if (dx > 0) {
        buttons |= TAC_PAD_RIGHT;
    }
    if (dy < 0) {
        buttons |= TAC_PAD_UP;
    } else if (dy > 0) {
        buttons |= TAC_PAD_DOWN;
    }

    previous_held = input->held;
    input->held = buttons;
    input->pressed = buttons & ~previous_held;
    input->released = previous_held & ~buttons;

    triggered = 0u;
    due_mask = 0u;
    active_candidate = -1;

    for (action = 0; action < TAC_ACTION_COUNT; action++) {
        uint32_t bit = ACTION_BITS[action];

        if (is_direction(action)) {
            if ((input->pressed & bit) != 0u) {
                input->held_ms[action] = 0u;
                input->next_repeat_ms[action] = TAC_REPEAT_DELAY_MS;
                input->press_counter++;
                input->press_order[action] = input->press_counter;
                active_candidate = action;
            } else if ((input->held & bit) != 0u) {
                if (input->held_ms[action] <= 0x7FFFFFFFu - dt_ms) {
                    input->held_ms[action] += dt_ms;
                } else {
                    input->held_ms[action] = 0x7FFFFFFFu;
                }
                if (input->held_ms[action] >= input->next_repeat_ms[action]) {
                    due_mask |= bit;
                    do {
                        input->next_repeat_ms[action] += TAC_REPEAT_INTERVAL_MS;
                    } while (input->next_repeat_ms[action] <= input->held_ms[action]);
                }
            } else {
                input->held_ms[action] = 0u;
                input->next_repeat_ms[action] = TAC_REPEAT_DELAY_MS;
            }
        } else {
            if ((input->held & bit) != 0u) {
                input->held_ms[action] += dt_ms;
            } else {
                input->held_ms[action] = 0u;
            }
            if ((input->pressed & bit) != 0u) {
                triggered |= bit;
            }
        }
    }

    active = input->active_dir;
    if (active_candidate >= 0) {
        active = active_candidate;
    } else if (active < 0 || (input->held & ACTION_BITS[active]) == 0u) {
        uint32_t best_order = 0u;

        active = -1;
        for (action = TAC_ACTION_UP; action <= TAC_ACTION_RIGHT; action++) {
            uint32_t bit = ACTION_BITS[action];
            if ((input->held & bit) != 0u && input->press_order[action] > best_order) {
                best_order = input->press_order[action];
                active = action;
            }
        }
    }

    if (active >= 0) {
        uint32_t bit = ACTION_BITS[active];
        if ((input->pressed & bit) != 0u || (due_mask & bit) != 0u) {
            triggered |= bit;
        }
    }

    input->triggered = triggered;
    input->move_x = 0;
    input->move_y = 0;
    if ((triggered & TAC_PAD_LEFT) != 0u) {
        input->move_x = -1;
    } else if ((triggered & TAC_PAD_RIGHT) != 0u) {
        input->move_x = 1;
    }
    if ((triggered & TAC_PAD_UP) != 0u) {
        input->move_y = -1;
    } else if ((triggered & TAC_PAD_DOWN) != 0u) {
        input->move_y = 1;
    }
    input->active_dir = (int8_t)active;
}

int tac_input_held(const tac_input *input, tac_action action)
{
    if (input == NULL || (int)action < 0 || action >= TAC_ACTION_COUNT) {
        return 0;
    }
    return (input->held & ACTION_BITS[action]) != 0u;
}

int tac_input_pressed(const tac_input *input, tac_action action)
{
    if (input == NULL || (int)action < 0 || action >= TAC_ACTION_COUNT) {
        return 0;
    }
    return (input->pressed & ACTION_BITS[action]) != 0u;
}

int tac_input_triggered(const tac_input *input, tac_action action)
{
    if (input == NULL || (int)action < 0 || action >= TAC_ACTION_COUNT) {
        return 0;
    }
    return (input->triggered & ACTION_BITS[action]) != 0u;
}
