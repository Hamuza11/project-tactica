#ifndef TACTICA_MAP_H
#define TACTICA_MAP_H

#include <stdint.h>

typedef struct {
    int32_t x;
    int32_t y;
    int32_t max_x;
    int32_t max_y;
} tac_camera;

void tac_camera_init(tac_camera *camera, int32_t map_px_w, int32_t map_px_h,
                     int32_t viewport_w, int32_t viewport_h);
void tac_camera_clamp(tac_camera *camera, int32_t map_px_w, int32_t map_px_h,
                      int32_t viewport_w, int32_t viewport_h);
int tac_camera_follow(tac_camera *camera, int32_t tile_x, int32_t tile_y,
                      int32_t tile_size, int32_t map_px_w, int32_t map_px_h,
                      int32_t viewport_w, int32_t viewport_h);

#endif
