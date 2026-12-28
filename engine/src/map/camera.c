#include "tactica/map.h"

#include <stddef.h>

static int32_t max_zero(int32_t value)
{
    return value > 0 ? value : 0;
}

void tac_camera_clamp(tac_camera *camera, int32_t map_px_w, int32_t map_px_h,
                      int32_t viewport_w, int32_t viewport_h)
{
    if (camera == NULL) {
        return;
    }
    camera->max_x = max_zero(map_px_w - viewport_w);
    camera->max_y = max_zero(map_px_h - viewport_h);
    if (camera->x < 0) {
        camera->x = 0;
    } else if (camera->x > camera->max_x) {
        camera->x = camera->max_x;
    }
    if (camera->y < 0) {
        camera->y = 0;
    } else if (camera->y > camera->max_y) {
        camera->y = camera->max_y;
    }
}

void tac_camera_init(tac_camera *camera, int32_t map_px_w, int32_t map_px_h,
                     int32_t viewport_w, int32_t viewport_h)
{
    if (camera == NULL) {
        return;
    }
    camera->x = 0;
    camera->y = 0;
    tac_camera_clamp(camera, map_px_w, map_px_h, viewport_w, viewport_h);
}

int tac_camera_follow(tac_camera *camera, int32_t tile_x, int32_t tile_y,
                      int32_t tile_size, int32_t map_px_w, int32_t map_px_h,
                      int32_t viewport_w, int32_t viewport_h)
{
    int32_t old_x;
    int32_t old_y;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;

    if (camera == NULL || tile_size <= 0 || viewport_w <= 0 || viewport_h <= 0) {
        return 0;
    }

    old_x = camera->x;
    old_y = camera->y;
    tac_camera_clamp(camera, map_px_w, map_px_h, viewport_w, viewport_h);

    left = tile_x * tile_size;
    top = tile_y * tile_size;
    right = left + tile_size;
    bottom = top + tile_size;

    if (left < camera->x) {
        camera->x = left;
    } else if (right > camera->x + viewport_w) {
        camera->x = right - viewport_w;
    }
    if (top < camera->y) {
        camera->y = top;
    } else if (bottom > camera->y + viewport_h) {
        camera->y = bottom - viewport_h;
    }

    tac_camera_clamp(camera, map_px_w, map_px_h, viewport_w, viewport_h);
    return camera->x != old_x || camera->y != old_y;
}
