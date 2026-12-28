#ifndef TACTICA_LAYOUT_H
#define TACTICA_LAYOUT_H

typedef struct {
    int x;
    int y;
    int w;
    int h;
} tac_rect;

typedef struct {
    tac_rect map;     /* 0, 0, 320, 240 */
    tac_rect context; /* 0, 240, 320, 32 */
    tac_rect panel;   /* 320, 0, 160, 272 */
} tac_field_layout;

void tac_layout_field(tac_field_layout *layout);
void tac_layout_forecast(tac_field_layout *layout);

#endif
