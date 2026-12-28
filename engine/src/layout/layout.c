#include "tactica/layout.h"

#include <stddef.h>

void tac_layout_field(tac_field_layout *layout)
{
    if (layout == NULL) {
        return;
    }
    layout->map.x = 0;
    layout->map.y = 0;
    layout->map.w = 320;
    layout->map.h = 240;

    layout->context.x = 0;
    layout->context.y = 240;
    layout->context.w = 320;
    layout->context.h = 32;

    layout->panel.x = 320;
    layout->panel.y = 0;
    layout->panel.w = 160;
    layout->panel.h = 272;
}

void tac_layout_forecast(tac_field_layout *layout)
{
    if (layout == NULL) {
        return;
    }
    layout->map.x = 0;
    layout->map.y = 0;
    layout->map.w = 288;
    layout->map.h = 240;

    layout->context.x = 0;
    layout->context.y = 240;
    layout->context.w = 288;
    layout->context.h = 32;

    layout->panel.x = 288;
    layout->panel.y = 0;
    layout->panel.w = 192;
    layout->panel.h = 272;
}
