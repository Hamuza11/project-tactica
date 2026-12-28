#include <pspctrl.h>

#include <string.h>

#include "tactica/input.h"

void tac_input_poll(tac_input *input, uint32_t dt_ms)
{
    static int sampling_ready;
    SceCtrlData pad;
    tac_raw_pad raw;

    if (!sampling_ready) {
        sceCtrlSetSamplingCycle(0);
        sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sampling_ready = 1;
    }

    memset(&pad, 0, sizeof(pad));
    pad.Lx = 128u;
    pad.Ly = 128u;

    raw.buttons = 0u;
    if (sceCtrlReadBufferPositive(&pad, 1) > 0) {
        if ((pad.Buttons & PSP_CTRL_UP) != 0u) {
            raw.buttons |= TAC_PAD_UP;
        }
        if ((pad.Buttons & PSP_CTRL_DOWN) != 0u) {
            raw.buttons |= TAC_PAD_DOWN;
        }
        if ((pad.Buttons & PSP_CTRL_LEFT) != 0u) {
            raw.buttons |= TAC_PAD_LEFT;
        }
        if ((pad.Buttons & PSP_CTRL_RIGHT) != 0u) {
            raw.buttons |= TAC_PAD_RIGHT;
        }
        if ((pad.Buttons & PSP_CTRL_CROSS) != 0u) {
            raw.buttons |= TAC_PAD_CONFIRM;
        }
        if ((pad.Buttons & PSP_CTRL_CIRCLE) != 0u) {
            raw.buttons |= TAC_PAD_CANCEL;
        }
        if ((pad.Buttons & PSP_CTRL_START) != 0u) {
            raw.buttons |= TAC_PAD_MENU;
        }
        if ((pad.Buttons & PSP_CTRL_TRIANGLE) != 0u) {
            raw.buttons |= TAC_PAD_DANGER;
        }
    }
    raw.lx = pad.Lx;
    raw.ly = pad.Ly;
    tac_input_update(input, &raw, dt_ms);
}
