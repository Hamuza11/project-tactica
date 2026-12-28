#include "tactica/map.h"

#include <stddef.h>
#include <string.h>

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

int tac_map_in_bounds(int width, int height, int x, int y)
{
    return width > 0 && height > 0 && x >= 0 && y >= 0 && x < width && y < height;
}

static int grid_ready(const tac_grid *grid, int *out_count)
{
    int count;

    if (grid == NULL || grid->cells == NULL || grid->terrains == NULL ||
        grid->width == 0u || grid->height == 0u ||
        grid->width > TAC_MAP_MAX_WIDTH || grid->height > TAC_MAP_MAX_HEIGHT) {
        return 0;
    }
    count = (int)grid->width * (int)grid->height;
    if (out_count != NULL) {
        *out_count = count;
    }
    return count;
}

/* ---- Indexed binary min-heap ordered by (cost, insertion order) ---- */

static void heap_reset(tac_map_heap *heap)
{
    memset(heap->pos, 0xFF, sizeof(heap->pos));
    heap->size = 0u;
    heap->next_order = 0u;
}

static int heap_less(const tac_map_heap *heap, int i, int j)
{
    if (heap->cost[i] != heap->cost[j]) {
        return heap->cost[i] < heap->cost[j];
    }
    return heap->order[i] < heap->order[j];
}

static void heap_swap(tac_map_heap *heap, int i, int j)
{
    uint16_t tile = heap->tile[i];
    uint16_t cost = heap->cost[i];
    uint32_t order = heap->order[i];

    heap->tile[i] = heap->tile[j];
    heap->cost[i] = heap->cost[j];
    heap->order[i] = heap->order[j];
    heap->tile[j] = tile;
    heap->cost[j] = cost;
    heap->order[j] = order;
    heap->pos[heap->tile[i]] = (uint16_t)i;
    heap->pos[heap->tile[j]] = (uint16_t)j;
}

static void heap_up(tac_map_heap *heap, int index)
{
    while (index > 0) {
        int parent = (index - 1) / 2;
        if (!heap_less(heap, index, parent)) {
            break;
        }
        heap_swap(heap, index, parent);
        index = parent;
    }
}

static void heap_down(tac_map_heap *heap, int index)
{
    for (;;) {
        int left = index * 2 + 1;
        int right = left + 1;
        int best = index;

        if (left < (int)heap->size && heap_less(heap, left, best)) {
            best = left;
        }
        if (right < (int)heap->size && heap_less(heap, right, best)) {
            best = right;
        }
        if (best == index) {
            break;
        }
        heap_swap(heap, index, best);
        index = best;
    }
}

static void heap_push_or_decrease(tac_map_heap *heap, uint16_t tile, uint16_t cost)
{
    uint16_t slot = heap->pos[tile];
    int index;

    if (slot == 0xFFFFu) {
        index = (int)heap->size;
        if (index >= TAC_MAP_MAX_TILES) {
            return;
        }
        heap->size++;
        heap->pos[tile] = (uint16_t)index;
    } else {
        index = (int)slot;
    }
    heap->tile[index] = tile;
    heap->cost[index] = cost;
    heap->order[index] = heap->next_order++;
    heap_up(heap, index);
}

static uint16_t heap_pop(tac_map_heap *heap)
{
    uint16_t tile = heap->tile[0];
    uint16_t last;

    heap->pos[tile] = 0xFFFFu;
    heap->size--;
    if (heap->size > 0u) {
        last = heap->tile[heap->size];
        heap->tile[0] = last;
        heap->cost[0] = heap->cost[heap->size];
        heap->order[0] = heap->order[heap->size];
        heap->pos[last] = 0u;
        heap_down(heap, 0);
    }
    return tile;
}

static int terrain_cost(const tac_grid *grid, int tile, uint8_t move_type)
{
    int index = (int)grid->cells[tile];

    if (index < 0 || index >= (int)grid->terrain_count) {
        return 0;
    }
    return (int)grid->terrains[index].move_costs[move_type];
}

void tac_map_reach(const tac_grid *grid, const uint8_t *occupancy, int start_x,
                   int start_y, uint8_t move_type, uint8_t mov,
                   tac_reach_map *out)
{
    int count = 0;
    int width;
    int i;
    uint16_t start;

    if (out == NULL) {
        return;
    }
    out->start_tile = TAC_REACH_NO_PARENT;
    out->mov = mov;
    heap_reset(&out->heap);
    if (!grid_ready(grid, &count)) {
        for (i = 0; i < TAC_MAP_MAX_TILES; i++) {
            out->dist[i] = TAC_MAP_INF;
            out->parent[i] = TAC_REACH_NO_PARENT;
        }
        return;
    }
    for (i = 0; i < count; i++) {
        out->dist[i] = TAC_MAP_INF;
        out->parent[i] = TAC_REACH_NO_PARENT;
    }
    width = (int)grid->width;
    if (move_type >= TAC_MOVE_TYPE_COUNT ||
        !tac_map_in_bounds(width, (int)grid->height, start_x, start_y)) {
        return;
    }
    start = (uint16_t)(start_y * width + start_x);
    out->start_tile = start;
    out->dist[start] = 0u;
    heap_push_or_decrease(&out->heap, start, 0u);

    while (out->heap.size > 0u) {
        static const int DX[4] = { 0, 1, 0, -1 };
        static const int DY[4] = { -1, 0, 1, 0 };
        uint16_t tile = heap_pop(&out->heap);
        int tx = (int)(tile % (uint16_t)width);
        int ty = (int)(tile / (uint16_t)width);
        int cost = (int)out->dist[tile];
        int dir;

        for (dir = 0; dir < 4; dir++) {
            int nx = tx + DX[dir];
            int ny = ty + DY[dir];
            int step;
            int next_cost;
            uint16_t next;

            if (!tac_map_in_bounds(width, (int)grid->height, nx, ny)) {
                continue;
            }
            next = (uint16_t)(ny * width + nx);
            if (occupancy != NULL && occupancy[next] == TAC_TILE_ENEMY) {
                continue;
            }
            step = terrain_cost(grid, (int)next, move_type);
            if (step <= 0) {
                continue;
            }
            next_cost = cost + step;
            if (next_cost > (int)mov || next_cost >= (int)TAC_MAP_INF) {
                continue;
            }
            if (next_cost < (int)out->dist[next]) {
                out->dist[next] = (uint16_t)next_cost;
                out->parent[next] = tile;
                heap_push_or_decrease(&out->heap, next, (uint16_t)next_cost);
            }
        }
    }
}

int tac_map_is_destination(const tac_reach_map *reach, const uint8_t *occupancy,
                           int width, int height, int x, int y)
{
    int tile;

    if (reach == NULL || !tac_map_in_bounds(width, height, x, y)) {
        return 0;
    }
    tile = y * width + x;
    if ((uint16_t)tile >= TAC_MAP_MAX_TILES ||
        reach->dist[tile] == TAC_MAP_INF || reach->dist[tile] > reach->mov) {
        return 0;
    }
    if ((uint16_t)tile == reach->start_tile) {
        return 1;
    }
    return occupancy == NULL || occupancy[tile] == TAC_TILE_FREE;
}

int tac_map_path(const tac_reach_map *reach, int width, int height, int start_x,
                 int start_y, int dest_x, int dest_y, uint16_t *out_tiles,
                 int cap)
{
    uint16_t current;
    uint16_t reverse[TAC_MAP_MAX_TILES];
    int count = 0;
    int i;

    if (reach == NULL || out_tiles == NULL || cap <= 0 ||
        !tac_map_in_bounds(width, height, start_x, start_y) ||
        !tac_map_in_bounds(width, height, dest_x, dest_y)) {
        return -1;
    }
    if (reach->start_tile != (uint16_t)(start_y * width + start_x)) {
        return -1;
    }
    current = (uint16_t)(dest_y * width + dest_x);
    if (reach->dist[current] == TAC_MAP_INF) {
        return -1;
    }
    for (;;) {
        if (count >= TAC_MAP_MAX_TILES) {
            return -1;
        }
        reverse[count++] = current;
        if (current == reach->start_tile) {
            break;
        }
        current = reach->parent[current];
        if (current == TAC_REACH_NO_PARENT) {
            return -1;
        }
    }
    if (count > cap) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        out_tiles[i] = reverse[count - 1 - i];
    }
    return count;
}

void tac_map_distance_field(const tac_grid *grid, const uint8_t *sources,
                            uint8_t move_type, uint16_t *out_dist,
                            tac_map_heap *heap)
{
    int count = 0;
    int width;
    int i;

    if (out_dist == NULL || heap == NULL) {
        return;
    }
    heap_reset(heap);
    if (!grid_ready(grid, &count)) {
        for (i = 0; i < TAC_MAP_MAX_TILES; i++) {
            out_dist[i] = TAC_MAP_INF;
        }
        return;
    }
    for (i = 0; i < count; i++) {
        out_dist[i] = TAC_MAP_INF;
    }
    width = (int)grid->width;
    if (move_type >= TAC_MOVE_TYPE_COUNT) {
        return;
    }

    if (sources != NULL) {
        for (i = 0; i < count; i++) {
            if (sources[i] != 0u) {
                out_dist[i] = 0u;
                heap_push_or_decrease(heap, (uint16_t)i, 0u);
            }
        }
    }

    while (heap->size > 0u) {
        static const int DX[4] = { 0, 1, 0, -1 };
        static const int DY[4] = { -1, 0, 1, 0 };
        uint16_t tile = heap_pop(heap);
        int tx = (int)(tile % (uint16_t)width);
        int ty = (int)(tile / (uint16_t)width);
        int cost = (int)out_dist[tile];
        int dir;

        for (dir = 0; dir < 4; dir++) {
            int nx = tx + DX[dir];
            int ny = ty + DY[dir];
            int step;
            int next_cost;
            uint16_t next;

            if (!tac_map_in_bounds(width, (int)grid->height, nx, ny)) {
                continue;
            }
            next = (uint16_t)(ny * width + nx);
            step = terrain_cost(grid, (int)next, move_type);
            if (step <= 0) {
                continue;
            }
            next_cost = cost + step;
            if (next_cost >= (int)TAC_MAP_INF) {
                continue;
            }
            if (next_cost < (int)out_dist[next]) {
                out_dist[next] = (uint16_t)next_cost;
                heap_push_or_decrease(heap, next, (uint16_t)next_cost);
            }
        }
    }
}

int tac_map_attack_range(int from_x, int from_y, int to_x, int to_y,
                         int min_range, int max_range)
{
    int dx = to_x > from_x ? to_x - from_x : from_x - to_x;
    int dy = to_y > from_y ? to_y - from_y : from_y - to_y;
    int distance = dx + dy;

    return distance >= min_range && distance <= max_range;
}

void tac_map_attack_tiles(int width, int height, int center_x, int center_y,
                          int min_range, int max_range, uint8_t *flags)
{
    int dx;
    int dy;

    if (flags == NULL || max_range < min_range || max_range < 0) {
        return;
    }
    for (dy = -max_range; dy <= max_range; dy++) {
        for (dx = -max_range; dx <= max_range; dx++) {
            int adx = dx < 0 ? -dx : dx;
            int ady = dy < 0 ? -dy : dy;
            int dist = adx + ady;
            int x = center_x + dx;
            int y = center_y + dy;

            if (dist < min_range || dist > max_range ||
                !tac_map_in_bounds(width, height, x, y)) {
                continue;
            }
            flags[y * width + x] |= 1u;
        }
    }
}
