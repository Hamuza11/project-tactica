#include <stdio.h>

#include "tactica/input.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "input test failed: %s (line %d)\n", (message),    \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static tac_raw_pad make_pad(uint32_t buttons, uint8_t lx, uint8_t ly)
{
    tac_raw_pad raw;
    raw.buttons = buttons;
    raw.lx = lx;
    raw.ly = ly;
    return raw;
}

static void step(tac_input *input, uint32_t buttons, uint8_t lx, uint8_t ly,
                 uint32_t dt_ms)
{
    tac_raw_pad raw = make_pad(buttons, lx, ly);
    tac_input_update(input, &raw, dt_ms);
}

static int test_direction_edge_and_repeat(void)
{
    tac_input input;
    int frame;
    int repeats = 0;

    tac_input_reset(&input);
    step(&input, 0u, 128u, 128u, 16u);
    CHECK(input.move_x == 0 && input.move_y == 0, "idle has no direction");

    step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u);
    CHECK(tac_input_pressed(&input, TAC_ACTION_RIGHT), "right press is an edge");
    CHECK(tac_input_triggered(&input, TAC_ACTION_RIGHT), "right press triggers");
    CHECK(input.move_x == 1 && input.move_y == 0, "right press moves right");

    for (frame = 0; frame < 15; frame++) {
        step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u);
        CHECK(!tac_input_triggered(&input, TAC_ACTION_RIGHT),
              "no repeat before 250 ms");
        CHECK(input.move_x == 0, "no movement before repeat delay");
    }
    step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u); /* held 256 ms */
    CHECK(tac_input_triggered(&input, TAC_ACTION_RIGHT), "first repeat at 250 ms");
    CHECK(input.move_x == 1, "repeat moves right");

    step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u); /* held 272 ms */
    CHECK(!tac_input_triggered(&input, TAC_ACTION_RIGHT), "repeat needs next interval");

    for (frame = 0; frame < 6; frame++) {
        step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u);
        if (tac_input_triggered(&input, TAC_ACTION_RIGHT)) {
            repeats++;
            CHECK(input.move_x == 1, "later repeat moves right");
        }
    }
    CHECK(repeats == 1, "one repeat in the 90 ms interval after the first repeat");

    step(&input, 0u, 128u, 128u, 16u);
    CHECK(tac_input_held(&input, TAC_ACTION_RIGHT) == 0, "release clears held");
    CHECK(tac_input_pressed(&input, TAC_ACTION_RIGHT) == 0, "release is not a press");
    CHECK(tac_input_triggered(&input, TAC_ACTION_RIGHT) == 0, "release does not move");
    CHECK(input.move_x == 0 && input.move_y == 0, "no movement on release");
    return 0;
}

static int test_confirm_edge_only(void)
{
    tac_input input;

    tac_input_reset(&input);
    step(&input, TAC_PAD_CONFIRM, 128u, 128u, 16u);
    CHECK(tac_input_pressed(&input, TAC_ACTION_CONFIRM), "confirm press edge");
    CHECK(tac_input_triggered(&input, TAC_ACTION_CONFIRM), "confirm triggers once");
    step(&input, TAC_PAD_CONFIRM, 128u, 128u, 400u);
    CHECK(tac_input_held(&input, TAC_ACTION_CONFIRM), "confirm stays held");
    CHECK(!tac_input_triggered(&input, TAC_ACTION_CONFIRM), "confirm does not repeat");
    step(&input, 0u, 128u, 128u, 16u);
    CHECK(!tac_input_triggered(&input, TAC_ACTION_CONFIRM), "confirm release is silent");
    step(&input, TAC_PAD_CONFIRM, 128u, 128u, 16u);
    CHECK(tac_input_triggered(&input, TAC_ACTION_CONFIRM), "confirm presses again");

    step(&input, TAC_PAD_MENU, 128u, 128u, 16u);
    CHECK(tac_input_triggered(&input, TAC_ACTION_MENU), "menu press edge");
    step(&input, TAC_PAD_MENU, 128u, 128u, 400u);
    CHECK(!tac_input_triggered(&input, TAC_ACTION_MENU), "menu does not repeat");
    return 0;
}

static int test_last_direction_wins(void)
{
    tac_input input;
    int frame;
    int right_resumed = 0;

    tac_input_reset(&input);
    step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u);
    CHECK(input.move_x == 1, "right starts");
    for (frame = 0; frame < 14; frame++) {
        step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u);
    }
    CHECK(!tac_input_triggered(&input, TAC_ACTION_RIGHT), "right not yet repeating");

    step(&input, TAC_PAD_RIGHT | TAC_PAD_UP, 128u, 128u, 16u);
    CHECK(tac_input_triggered(&input, TAC_ACTION_UP), "new up press wins");
    CHECK(input.move_y == -1 && input.move_x == 0, "only up moves");

    for (frame = 0; frame < 4; frame++) {
        step(&input, TAC_PAD_RIGHT | TAC_PAD_UP, 128u, 128u, 16u);
    }
    /* Up is still held; right's repeat timer must not move the cursor. */
    CHECK(input.move_y == 0 && input.move_x == 0, "held second direction is silent");

    for (frame = 0; frame < 6; frame++) {
        step(&input, TAC_PAD_RIGHT, 128u, 128u, 16u);
        if (tac_input_triggered(&input, TAC_ACTION_RIGHT)) {
            right_resumed++;
            CHECK(input.move_x == 1 && input.move_y == 0, "right resumes after up release");
        }
    }
    CHECK(right_resumed == 1, "right resumes once in the next repeat interval");
    return 0;
}

static int test_analog(void)
{
    tac_input input;

    tac_input_reset(&input);
    step(&input, 0u, 100u, 100u, 16u);
    CHECK(input.move_x == 0 && input.move_y == 0, "analog center deadzone");

    tac_input_reset(&input);
    step(&input, 0u, 32u, 128u, 16u);
    CHECK(tac_input_triggered(&input, TAC_ACTION_LEFT), "analog left triggers");
    CHECK(input.move_x == -1 && input.move_y == 0, "analog left move");

    tac_input_reset(&input);
    step(&input, 0u, 128u, 240u, 16u);
    CHECK(tac_input_triggered(&input, TAC_ACTION_DOWN), "analog down triggers");
    CHECK(input.move_x == 0 && input.move_y == 1, "analog down move");

    tac_input_reset(&input);
    step(&input, 0u, 40u, 40u, 16u);
    CHECK(input.move_x == -1 && input.move_y == 0, "analog tie picks horizontal");

    tac_input_reset(&input);
    step(&input, 0u, 40u, 10u, 16u);
    CHECK(input.move_x == 0 && input.move_y == -1, "analog dominant axis is vertical");
    return 0;
}

int main(void)
{
    if (test_direction_edge_and_repeat() != 0) {
        return 1;
    }
    if (test_confirm_edge_only() != 0) {
        return 1;
    }
    if (test_last_direction_wins() != 0) {
        return 1;
    }
    if (test_analog() != 0) {
        return 1;
    }
    printf("input test ok\n");
    return 0;
}
