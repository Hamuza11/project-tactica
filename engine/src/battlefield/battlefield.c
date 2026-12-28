#include "tactica/battlefield.h"

#include <stddef.h>

int tac_bf_terrain_index_at(const tac_map_desc *map, int x, int y)
{
    int index;

    if (map == NULL || map->cells == NULL || x < 0 || y < 0 ||
        x >= (int)map->width || y >= (int)map->height) {
        return -1;
    }
    index = (int)map->cells[y * (int)map->width + x];
    if (index < 0 || index >= (int)map->terrain_count) {
        return -1;
    }
    return index;
}

int tac_bf_tile_index_at(const tac_map_desc *map, int x, int y)
{
    int terrain_index;

    if (map == NULL || x < 0 || y < 0 || x >= (int)map->width ||
        y >= (int)map->height) {
        return -1;
    }
    if (map->tiles != NULL) {
        return (int)map->tiles[y * (int)map->width + x];
    }
    terrain_index = tac_bf_terrain_index_at(map, x, y);
    if (terrain_index < 0) {
        return -1;
    }
    return (int)map->terrains[terrain_index].tile_index;
}

const tac_terrain_info *tac_bf_terrain_at(const tac_map_desc *map, int x, int y)
{
    int index = tac_bf_terrain_index_at(map, x, y);

    if (index < 0) {
        return NULL;
    }
    return &map->terrains[index];
}

int tac_bf_unit_at(const tac_bf_unit *units, uint8_t unit_count, int x, int y)
{
    int index;
    int count;

    if (units == NULL) {
        return TAC_BF_NO_UNIT;
    }
    count = (int)unit_count;
    if (count > TAC_BF_MAX_UNITS) {
        count = TAC_BF_MAX_UNITS;
    }
    for (index = 0; index < count; index++) {
        if ((int)units[index].x == x && (int)units[index].y == y) {
            return index;
        }
    }
    return TAC_BF_NO_UNIT;
}

void tac_bf_init(tac_battlefield *field, const tac_map_desc *map,
                 uint8_t cursor_x, uint8_t cursor_y)
{
    int32_t map_w;
    int32_t map_h;

    if (field == NULL || map == NULL || map->width == 0u || map->height == 0u) {
        return;
    }

    field->camera.x = 0;
    field->camera.y = 0;
    field->camera.max_x = 0;
    field->camera.max_y = 0;
    field->cursor_x = cursor_x;
    field->cursor_y = cursor_y;
    if (field->cursor_x >= map->width) {
        field->cursor_x = (uint8_t)(map->width - 1u);
    }
    if (field->cursor_y >= map->height) {
        field->cursor_y = (uint8_t)(map->height - 1u);
    }
    field->selected = TAC_BF_NO_UNIT;
    field->status_unit = TAC_BF_NO_UNIT;
    field->status = TAC_BF_STATUS_NONE;

    map_w = (int32_t)map->width * (int32_t)map->tile_size;
    map_h = (int32_t)map->height * (int32_t)map->tile_size;
    tac_camera_init(&field->camera, map_w, map_h,
                    (int32_t)map->viewport_w, (int32_t)map->viewport_h);
    tac_camera_follow(&field->camera, field->cursor_x, field->cursor_y,
                      (int32_t)map->tile_size, map_w, map_h,
                      (int32_t)map->viewport_w, (int32_t)map->viewport_h);
}

int tac_bf_handle_input(tac_battlefield *field, const tac_map_desc *map,
                        const tac_bf_unit *units, uint8_t unit_count,
                        const tac_input *input)
{
    int events;
    int nx;
    int ny;
    int unit_index;
    int32_t map_w;
    int32_t map_h;

    if (field == NULL || map == NULL || input == NULL ||
        map->width == 0u || map->height == 0u) {
        return 0;
    }

    events = 0;
    map_w = (int32_t)map->width * (int32_t)map->tile_size;
    map_h = (int32_t)map->height * (int32_t)map->tile_size;

    if (input->move_x != 0 || input->move_y != 0) {
        nx = (int)field->cursor_x + (int)input->move_x;
        ny = (int)field->cursor_y + (int)input->move_y;
        if (nx < 0) {
            nx = 0;
        } else if (nx >= (int)map->width) {
            nx = (int)map->width - 1;
        }
        if (ny < 0) {
            ny = 0;
        } else if (ny >= (int)map->height) {
            ny = (int)map->height - 1;
        }
        if (nx != (int)field->cursor_x || ny != (int)field->cursor_y) {
            field->cursor_x = (uint8_t)nx;
            field->cursor_y = (uint8_t)ny;
            tac_camera_follow(&field->camera, nx, ny, (int32_t)map->tile_size,
                              map_w, map_h, (int32_t)map->viewport_w,
                              (int32_t)map->viewport_h);
            events |= TAC_BF_EVENT_MOVED;
        }
    }

    if (tac_input_triggered(input, TAC_ACTION_CONFIRM)) {
        unit_index = tac_bf_unit_at(units, unit_count, (int)field->cursor_x,
                                    (int)field->cursor_y);
        if (unit_index == TAC_BF_NO_UNIT) {
            field->status = TAC_BF_STATUS_NO_UNIT;
            field->status_unit = TAC_BF_NO_UNIT;
            events |= TAC_BF_EVENT_REFUSED;
        } else if (units[unit_index].team != TAC_TEAM_PLAYER) {
            field->status = TAC_BF_STATUS_NOT_PLAYER;
            field->status_unit = (int16_t)unit_index;
            events |= TAC_BF_EVENT_REFUSED;
        } else if (field->selected == unit_index) {
            field->selected = TAC_BF_NO_UNIT;
            field->status = TAC_BF_STATUS_DESELECTED;
            field->status_unit = (int16_t)unit_index;
            events |= TAC_BF_EVENT_DESELECTED;
        } else {
            field->selected = (int16_t)unit_index;
            field->status = TAC_BF_STATUS_SELECTED;
            field->status_unit = (int16_t)unit_index;
            events |= TAC_BF_EVENT_SELECTED;
        }
    }

    return events;
}
