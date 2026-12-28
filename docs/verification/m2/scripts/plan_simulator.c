/* Host planning simulator for the Milestone 2 emulator playthrough.
   Uses the same demo map, definitions and seed as game/src/demo_app.c,
   plays player units with a deterministic policy and the enemy AI with
   the engine, and emits timestamped PPSSPPHeadless --press entries. */
#include <stdio.h>
#include <string.h>

#include "tactica/ai.h"
#include "tactica/battle.h"
#include "tactica/combat.h"
#include "tactica/ui.h"

#define MAP_W 24
#define MAP_H 16
#define SEED 0x2F6E2B1u
#define MAX_T 600
#define MAX_SHOTS 200

static const char *const ROWS[MAP_H] = {
    "########################",
    "#....ff....hh....ff....#",
    "#...ff.....pp.....hh...#",
    "#....p.....pp......p...#",
    "#....p.....pp...p..p...#",
    "#..ffp.....pp....p..p..#",
    "#..f.p.....pp....p.....#",
    "#....p....~~~~..pp.....#",
    "#....p...~~~~~~.pp...p.#",
    "#....p....~~~~..pp.....#",
    "#..hhp..........pp.....#",
    "#....p..........pp.....#",
    "#....p..........pp...ff#",
    "#....p..........pp..ff.#",
    "#....p..........pp.....#",
    "########################"
};

static const tac_terrain_def TERRAINS[5] = {
    { "plain", "Plain", "Open ground.", 0u, 0u, 0u, { 1u, 1u, 1u, 1u } },
    { "forest", "Forest", "Dense trees.", 1u, 1u, 0u, { 2u, 2u, 3u, 1u } },
    { "hill", "Hill", "High ground.", 2u, 2u, 0u, { 2u, 3u, 3u, 1u } },
    { "water", "Water", "Too deep on foot.", 3u, 0u, 0u, { 0u, 0u, 0u, 1u } },
    { "wall", "Ruin Wall", "Blocks movement.", 4u, 0u, 0u, { 0u, 0u, 0u, 0u } }
};
static const tac_class_def CLASSES[4] = {
    { "wayfinder", "Wayfinder", TAC_MOVE_FOOT,
      { 18, 6, 1, 7, 7, 3, 4, 2, 5 }, { 70, 50, 20, 55, 55, 40, 35, 30, 0 },
      1u << 0, 0u },
    { "warden", "Warden", TAC_MOVE_HEAVY,
      { 22, 8, 0, 5, 4, 2, 7, 1, 4 }, { 80, 60, 5, 40, 30, 25, 60, 20, 0 },
      1u << 1, 1u },
    { "raider", "Raider", TAC_MOVE_FOOT,
      { 17, 6, 0, 4, 5, 1, 3, 0, 5 }, { 50, 40, 0, 30, 35, 15, 25, 5, 0 },
      1u << 1, 2u },
    { "archer", "Archer", TAC_MOVE_FOOT,
      { 16, 5, 1, 8, 6, 3, 3, 2, 4 }, { 60, 45, 15, 65, 50, 35, 25, 25, 0 },
      1u << 2, 3u }
};
static const tac_weapon_def WEAPONS[3] = {
    { "sunsteel_sabre", "Sunsteel Sabre", 0u, TAC_DAMAGE_PHYSICAL, 5, 95, 5, 1u, 1u, 30u },
    { "oakwood_maul", "Oakwood Maul", 1u, TAC_DAMAGE_PHYSICAL, 8, 75, 0, 1u, 1u, 25u },
    { "shortbow", "Shortbow", 2u, TAC_DAMAGE_PHYSICAL, 4, 85, 5, 2u, 2u, 25u }
};
static const tac_item_def ITEMS[1] = {
    { "field_tonic", "Field Tonic", 10, 2u }
};
static const tac_unit_def UNIT_DEFS[4] = {
    { "rin", "Rin", TAC_TEAM_PLAYER, 0u, 1u, 0u,
      { 2, 0, 0, 0, 0, 1, 0, 0, 0 }, 2u,
      { TAC_INV_WEAPON, TAC_INV_ITEM }, { 0u, 0u }, 0, 30u, 0u },
    { "toma", "Toma", TAC_TEAM_PLAYER, 1u, 1u, 0u,
      { 3, 0, 0, 0, 0, 0, 0, 0, 0 }, 1u,
      { TAC_INV_WEAPON }, { 1u }, 0, 30u, 1u },
    { "hollow_raider", "Hollow Raider", TAC_TEAM_ENEMY, 2u, 1u, 0u,
      { 0 }, 1u, { TAC_INV_WEAPON }, { 1u }, 0, 30u, 2u },
    { "tower_archer", "Tower Archer", TAC_TEAM_ENEMY, 3u, 1u, 0u,
      { 0, 0, 0, 0, 1, 0, 0, 0, 0 }, 1u, { TAC_INV_WEAPON }, { 2u }, 0, 35u, 3u }
};
static const tac_deployment DEPLOYMENTS[5] = {
    { 0u, 4u, 12u, 1u },
    { 1u, 3u, 13u, 0u },
    { 2u, 13u, 4u, 0u },
    { 2u, 17u, 5u, 0u },
    { 3u, 21u, 8u, 0u }
};

static uint8_t g_cells[MAP_W * MAP_H];
static uint8_t g_tiles[MAP_W * MAP_H];
static tac_map_def g_map;
static tac_battle_defs g_defs;
static tac_battle g_battle;

typedef struct { double t; unsigned mask; } key_ev;
typedef struct { double t; const char *name; } shot_ev;
static key_ev g_keys[MAX_T];
static int g_key_count;
static shot_ev g_shots[MAX_SHOTS];
static int g_shot_count;
static double g_now = 1.0;
static double g_gap = 0.12;
static int g_cursor_x = 4;
static int g_cursor_y = 12;
static int g_turn = 1;
static int g_shot_seq = 0;

#define K_CROSS 0x4000u
#define K_CIRCLE 0x2000u
#define K_TRIANGLE 0x1000u
#define K_START 0x8u
#define K_RIGHT 0x20u
#define K_LEFT 0x80u
#define K_UP 0x10u
#define K_DOWN 0x40u

static void emit_key(double t, unsigned mask)
{
    if (g_key_count < MAX_T) {
        g_keys[g_key_count].t = t;
        g_keys[g_key_count].mask = mask;
        g_key_count++;
    }
}

static void key(unsigned mask)
{
    emit_key(g_now, mask);
    g_now += 0.10;
    g_gap = 0.12;
}

static void confirm_key(unsigned mask)
{
    emit_key(g_now, mask);
    g_now += g_gap;
    g_gap = 0.12;
}

static void shot(double t, const char *label)
{
    char *name;

    if (g_shot_count >= MAX_SHOTS) {
        return;
    }
    name = (char *)__builtin_malloc(64);
    if (name == NULL) {
        return;
    }
    snprintf(name, 64, "%02d_%s", g_shot_seq++, label);
    g_shots[g_shot_count].t = t;
    g_shots[g_shot_count].name = name;
    g_shot_count++;
}

static const char *uname(int i)
{
    return UNIT_DEFS[g_battle.units[i].def_index].name;
}

static void move_cursor_to(int x, int y)
{
    while (g_cursor_x < x) { key(K_RIGHT); g_cursor_x++; }
    while (g_cursor_x > x) { key(K_LEFT); g_cursor_x--; }
    while (g_cursor_y < y) { key(K_DOWN); g_cursor_y++; }
    while (g_cursor_y > y) { key(K_UP); g_cursor_y--; }
}

static uint32_t fx_total_ms(const tac_battle_event *events, int count)
{
    uint32_t total = 0;
    uint32_t strike_delay = 0;
    int strike_index = 0;
    int i;

    for (i = 0; i < count; i++) {
        const tac_battle_event *ev = &events[i];
        uint32_t dur = 0;

        switch ((tac_event_type)ev->type) {
        case TAC_EV_STRIKE_START:
            strike_delay = strike_index == 0 ? 0u : 500u;
            strike_index++;
            break;
        case TAC_EV_STRIKE_HIT: dur = strike_delay + 800u; break;
        case TAC_EV_STRIKE_MISS: dur = strike_delay + 800u; break;
        case TAC_EV_WEAPON_BROKEN: dur = strike_delay + 160u + 800u; break;
        case TAC_EV_LEVEL_UP: dur = strike_delay + 300u + 800u; break;
        default: break;
        }
        if (dur > total) {
            total = dur;
        }
    }
    return total;
}

static int build_map(void)
{
    int x, y;

    for (y = 0; y < MAP_H; y++) {
        for (x = 0; x < MAP_W; x++) {
            char ch = ROWS[y][x];
            uint8_t terrain = 0, tile = 0;

            switch (ch) {
            case '.': terrain = 0; tile = 0; break;
            case 'p': terrain = 0; tile = 5; break;
            case 'f': terrain = 1; tile = 1; break;
            case 'h': terrain = 2; tile = 2; break;
            case '~': terrain = 3; tile = 3; break;
            case '#': terrain = 4; tile = 4; break;
            default: return -1;
            }
            g_cells[y * MAP_W + x] = terrain;
            g_tiles[y * MAP_W + x] = tile;
        }
    }
    memset(&g_map, 0, sizeof(g_map));
    g_map.id = "old_watchtower";
    g_map.name = "The Old Watchtower";
    g_map.width = MAP_W;
    g_map.height = MAP_H;
    g_map.tile_size = 16;
    g_map.cells = g_cells;
    g_map.tiles = g_tiles;
    g_map.victory = TAC_VICTORY_DEFEAT_ALL_ENEMIES;
    g_map.defeat = TAC_DEFEAT_ALL_PLAYERS_DEFEATED;
    g_map.deployment_count = 5;
    g_map.deployments = DEPLOYMENTS;

    memset(&g_defs, 0, sizeof(g_defs));
    g_defs.terrains = TERRAINS;
    g_defs.terrain_count = 5;
    g_defs.classes = CLASSES;
    g_defs.class_count = 4;
    g_defs.weapons = WEAPONS;
    g_defs.weapon_count = 3;
    g_defs.items = ITEMS;
    g_defs.item_count = 1;
    g_defs.units = UNIT_DEFS;
    g_defs.unit_count = 4;
    g_defs.map = &g_map;
    return 0;
}

typedef struct {
    int found;
    int dest_x, dest_y;
    int target;
    int score;
    int cost;
    int tile;
} player_plan;

static void plan_player_unit(int u, player_plan *out)
{
    tac_battle *b = &g_battle;
    tac_unit *unit = &b->units[u];
    int w = (int)b->width;
    int count = w * (int)b->height;
    int i, e;
    int best_score = 0, best_target = 0, best_cost = 0, best_tile = 0;

    memset(out, 0, sizeof(*out));
    out->target = -1;
    if (tac_battle_refresh_reach(b, u) != TAC_BATTLE_ERR_NONE) {
        out->dest_x = unit->x;
        out->dest_y = unit->y;
        out->tile = unit->y * w + unit->x;
        return;
    }
    for (i = 0; i < count; i++) {
        int dx = i % w, dy = i / w;
        int cost;

        if ((b->overlay[i] & TAC_OVERLAY_DEST) == 0u) {
            continue;
        }
        cost = (int)b->reach.dist[i];
        for (e = 0; e < (int)b->unit_count; e++) {
            tac_unit *enemy = &b->units[e];
            tac_combat_preview pv;
            int score;

            if (!enemy->alive || enemy->team != TAC_TEAM_ENEMY) {
                continue;
            }
            if (tac_combat_preview_at(b, u, e, dx, dy, &pv) != TAC_BATTLE_ERR_NONE ||
                !pv.valid) {
                continue;
            }
            if (pv.damage == 0 && !pv.kills) {
                continue;
            }
            score = 4 * (((int)pv.damage * (int)pv.hit) / 100);
            if (pv.kills) {
                score += 1000;
            }
            if (pv.has_counter) {
                score -= 3 * (((int)pv.counter_damage * (int)pv.counter_hit) / 100);
            }
            if (!out->found || score > best_score ||
                (score == best_score &&
                 (e < best_target ||
                  (e == best_target &&
                   (cost < best_cost ||
                    (cost == best_cost && i < best_tile)))))) {
                out->found = 1;
                out->dest_x = dx;
                out->dest_y = dy;
                out->target = e;
                out->score = score;
                out->cost = cost;
                out->tile = i;
                best_score = score;
                best_target = e;
                best_cost = cost;
                best_tile = i;
            }
        }
    }
    if (out->found) {
        return;
    }
    /* No attack: distance field from living enemies, like the AI. */
    memset(b->scratch, 0, (size_t)count);
    for (e = 0; e < (int)b->unit_count; e++) {
        tac_unit *enemy = &b->units[e];

        if (enemy->alive && enemy->team == TAC_TEAM_ENEMY) {
            b->scratch[enemy->y * w + enemy->x] = 1u;
        }
    }
    {
        tac_grid grid = tac_battle_grid(b);
        uint8_t move_type = b->defs->classes[unit->class_index].movement_type;
        int found = 0, best_field = 0, best_def = 0, btile = 0;

        tac_map_distance_field(&grid, b->scratch, move_type, b->field, &b->reach.heap);
        for (i = 0; i < count; i++) {
            const tac_terrain_def *terr;
            int defense, field, cost;

            if ((b->overlay[i] & TAC_OVERLAY_DEST) == 0u) {
                continue;
            }
            terr = tac_battle_terrain(b, i % w, i / w);
            defense = terr != NULL ? (int)terr->defense_bonus : 0;
            field = (int)b->field[i];
            cost = (int)b->reach.dist[i];
            if (!found ||
                (field < best_field ||
                 (field == best_field &&
                  (defense > best_def ||
                   (defense == best_def &&
                    (cost < best_cost ||
                     (cost == best_cost && i < btile))))))) {
                found = 1;
                best_field = field;
                best_def = defense;
                best_cost = cost;
                btile = i;
            }
        }
        out->dest_x = btile % w;
        out->dest_y = btile / w;
        out->tile = btile;
        out->cost = best_cost;
    }
}

static int command_downs(int u, int cmd)
{
    int cur = tac_ui_first_enabled_command(&g_battle, u);
    int n = 0;

    while (cur >= 0 && cur != cmd && n < 8) {
        cur = tac_ui_step_command(&g_battle, u, cur, 1);
        n++;
    }
    return n;
}

static void log_events(const tac_battle_event *events, int count)
{
    int i;

    printf("PLAN   events:");
    for (i = 0; i < count; i++) {
        const tac_battle_event *ev = &events[i];
        switch ((tac_event_type)ev->type) {
        case TAC_EV_STRIKE_HIT:
            printf(" hit(a%u->d%u dmg=%d crit=%u hp=%d)", (unsigned)ev->actor,
                   (unsigned)ev->target, (int)ev->value,
                   (unsigned)(ev->flags & TAC_EV_FLAG_CRIT), (int)ev->extra);
            break;
        case TAC_EV_STRIKE_MISS:
            printf(" miss(a%u->d%u)", (unsigned)ev->actor, (unsigned)ev->target);
            break;
        case TAC_EV_WEAPON_BROKEN:
            printf(" broken(u%u)", (unsigned)ev->actor);
            break;
        case TAC_EV_UNIT_DEFEATED:
            printf(" defeated(u%u by %u)", (unsigned)ev->target, (unsigned)ev->actor);
            break;
        case TAC_EV_LEVEL_UP:
            printf(" levelup(u%u lv=%d gains=0x%02x)", (unsigned)ev->actor,
                   (int)ev->value, (unsigned)ev->flags);
            break;
        case TAC_EV_ITEM_USED:
            printf(" item(u%u healed=%d hp=%d)", (unsigned)ev->actor, (int)ev->value,
                   (int)ev->extra);
            break;
        case TAC_EV_AI_ACTION_DONE:
            printf(" done(u%u attacked=%u)", (unsigned)ev->actor,
                   (unsigned)(ev->flags & TAC_EV_FLAG_ATTACKED));
            break;
        case TAC_EV_PHASE_CHANGED:
            printf(" phase=%d turn=%d", (int)ev->value, (int)ev->extra);
            break;
        default:
            break;
        }
    }
    printf("\n");
    {
        int u;
        printf("PLAN   state:");
        for (u = 0; u < (int)g_battle.unit_count; u++) {
            const tac_unit *un = &g_battle.units[u];
            if (un->alive) {
                printf(" u%d(%s)=%d,%d hp%d", u, uname(u), (int)un->x, (int)un->y,
                       (int)un->hp);
            } else {
                printf(" u%d(%s)=dead", u, uname(u));
            }
        }
        printf(" result=%u\n", (unsigned)g_battle.result);
    }
}

/* Returns the time (emulated seconds) when input is accepted again, and sets
   *next_phase to 1 when the player phase began again. */
static double simulate_enemy_phase(double tc, int *next_phase, int *saw_enemy_shot)
{
    tac_battle *b = &g_battle;
    tac_battle_event events[TAC_MAX_EVENTS];
    tac_ai_plan plan;
    double anim_start_ms = 800.0; /* ENEMY PHASE banner */
    double dur_ms = 800.0;
    int e;
    int actions = 0;

    *next_phase = 0;
    *saw_enemy_shot = 0;
    while ((e = tac_battle_next_enemy(b)) >= 0) {
        int n = 0;
        uint32_t fx;
        double anim, move_ms = 0.0;

        if (tac_ai_take_action(b, e, &plan, events, TAC_MAX_EVENTS, &n) !=
            TAC_BATTLE_ERR_NONE) {
            printf("PLAN ERROR ai action failed unit=%d\n", e);
            return tc + dur_ms / 1000.0 + 0.5;
        }
        fx = fx_total_ms(events, n);
        if (plan.path_len > 1u) {
            move_ms = (double)(plan.path_len - 1u) * 70.0;
            anim = move_ms + (fx > 0u ? (double)fx : 160.0);
        } else {
            anim = fx > 0u ? (double)fx : 160.0;
        }
        if (!*saw_enemy_shot && plan.attacked) {
            shot(tc + (anim_start_ms + move_ms + 180.0) / 1000.0, "enemy_attack");
            *saw_enemy_shot = 1;
        } else if (!*saw_enemy_shot && actions == 0 && plan.path_len > 1u) {
            shot(tc + (anim_start_ms + move_ms * 0.6) / 1000.0, "enemy_move");
            *saw_enemy_shot = 1;
        }
        printf("PLAN turn=%d enemy=%d name=%s from=%u,%u to=%u,%u steps=%u target=%s attacked=%u anim_ms=%.0f\n",
               g_turn, e, uname(e), (unsigned)plan.path_x[0], (unsigned)plan.path_y[0],
               (unsigned)plan.dest_x, (unsigned)plan.dest_y,
               (unsigned)(plan.path_len - 1u),
               plan.attacked ? uname(plan.target) : "none", (unsigned)plan.attacked, anim);
        log_events(events, n);
        anim_start_ms += anim;
        dur_ms += anim;
        actions++;
        if (b->result != TAC_RESULT_ONGOING) {
            printf("PLAN result=%s turn=%d\n",
                   b->result == TAC_RESULT_VICTORY ? "victory" : "defeat", g_turn);
            return tc + dur_ms / 1000.0 + 0.45;
        }
    }
    {
        int n = 0;

        tac_battle_start_player_phase(b, events, TAC_MAX_EVENTS, &n);
        log_events(events, n);
        shot(tc + (dur_ms + 350.0) / 1000.0, "player_banner");
        dur_ms += 800.0;
        *next_phase = 1;
    }
    return tc + dur_ms / 1000.0 + 0.55;
}

int main(int argc, char **argv)
{
    tac_battle *b = &g_battle;
    char label[64];
    int defeat_mode = argc > 1 && strcmp(argv[1], "defeat") == 0;

    if (build_map() != 0 || tac_battle_init(b, &g_defs, SEED) != TAC_BATTLE_ERR_NONE) {
        fprintf(stderr, "sim init failed\n");
        return 1;
    }
    printf("PLAN seed=0x%08X map=old_watchtower units=%u\n", (unsigned)SEED,
           (unsigned)b->unit_count);

    while (b->result == TAC_RESULT_ONGOING && g_turn <= 40) {
        int u;
        int player_turn_shot = 0;

        printf("PLAN turn=%d player phase\n", g_turn);
        for (u = 0; u < (int)b->unit_count; u++) {
            const tac_unit *un = &b->units[u];

            if (un->alive && un->team == TAC_TEAM_PLAYER) {
                g_cursor_x = un->x;
                g_cursor_y = un->y;
                break;
            }
        }
        for (u = 0; u < 2; u++) {
            tac_unit *unit = &b->units[u];
            player_plan pp;
            int items[8];
            int usable;
            int use_item;
            int select_t;
            char item_name[40];

            if (!unit->alive || unit->acted) {
                continue;
            }
            usable = tac_battle_usable_items(b, u, items, 8);
            use_item = !defeat_mode && usable > 0 &&
                       ((int)unit->stats[TAC_STAT_HP] - (int)unit->hp) >= 4;
            if (defeat_mode) {
                memset(&pp, 0, sizeof(pp));
                pp.dest_x = unit->x;
                pp.dest_y = unit->y;
                pp.tile = unit->y * (int)b->width + unit->x;
            } else if (!use_item) {
                plan_player_unit(u, &pp);
            } else {
                memset(&pp, 0, sizeof(pp));
                pp.dest_x = unit->x;
                pp.dest_y = unit->y;
                pp.tile = unit->y * (int)b->width + unit->x;
            }
            {
                int ux = unit->x, uy = unit->y;
                int dest_x = pp.dest_x, dest_y = pp.dest_y;

                move_cursor_to(ux, uy);
                select_t = (int)(g_now * 1000.0);
                (void)select_t;
                confirm_key(K_CROSS); /* select unit */
                g_now += 0.10;
                snprintf(label, sizeof(label), "select_t%du%d", g_turn, u);
                shot(g_now - 0.02, label);
                move_cursor_to(dest_x, dest_y);
                if (dest_x != ux || dest_y != uy) {
                    snprintf(label, sizeof(label), "path_t%du%d", g_turn, u);
                    shot(g_now - 0.03, label);
                }
                confirm_key(K_CROSS); /* move / stay -> ACTION_MENU */
                g_now += 0.12;
                if (tac_battle_move_unit(b, u, dest_x, dest_y) != TAC_BATTLE_ERR_NONE) {
                    printf("PLAN ERROR move failed unit=%d to=%d,%d\n", u, dest_x, dest_y);
                    return 1;
                }
                snprintf(label, sizeof(label), "menu_t%du%d", g_turn, u);
                shot(g_now - 0.04, label);
                if (use_item) {
                    int downs = command_downs(u, TAC_CMD_ITEM);
                    int inv = tac_ui_inventory_for_item_row(b, u, 0);
                    tac_battle_event events[4];
                    int n = 0;
                    int d;

                    for (d = 0; d < downs; d++) {
                        key(K_DOWN);
                    }
                    confirm_key(K_CROSS); /* Attack/Item -> ITEM_LIST */
                    g_now += 0.18;
                    snprintf(label, sizeof(label), "itemlist_t%du%d", g_turn, u);
                    shot(g_now - 0.04, label);
                    confirm_key(K_CROSS); /* use row 0 */
                    if (tac_battle_use_item(b, u, inv, events, 4, &n) != TAC_BATTLE_ERR_NONE) {
                        printf("PLAN ERROR item use failed unit=%d inv=%d\n", u, inv);
                        return 1;
                    }
                    printf("PLAN turn=%d unit=%d name=%s action=item from=%d,%d dest=%d,%d down=%d inv=%d\n",
                           g_turn, u, uname(u), ux, uy, dest_x, dest_y, downs, inv);
                    log_events(events, n);
                    g_now += 0.80 + 0.40;
                    g_cursor_x = dest_x;
                    g_cursor_y = dest_y;
                } else if (pp.found) {
                    int downs = command_downs(u, TAC_CMD_ATTACK);
                    int targets[TAC_MAX_UNITS];
                    int tc;
                    int tcount;
                    int first;
                    int rank = -1;
                    int k;
                    int d;
                    tac_battle_event events[TAC_MAX_EVENTS];
                    int n = 0;
                    uint32_t fx;
                    double tc_sec;
                    int chosen = pp.target;

                    for (d = 0; d < downs; d++) {
                        key(K_DOWN);
                    }
                    confirm_key(K_CROSS); /* Attack -> TARGET_SELECT */
                    g_now += 0.16;
                    tcount = tac_battle_valid_targets(b, u, targets, TAC_MAX_UNITS);
                    if (tcount <= 0) {
                        printf("PLAN ERROR no valid targets for unit=%d at %d,%d\n", u,
                               dest_x, dest_y);
                        return 1;
                    }
                    for (k = 0; k < tcount; k++) {
                        if (targets[k] == chosen) {
                            rank = k;
                        }
                    }
                    if (rank < 0) {
                        printf("PLAN ERROR planned target %d not valid after move\n", chosen);
                        return 1;
                    }
                    first = targets[0];
                    g_cursor_x = b->units[first].x;
                    g_cursor_y = b->units[first].y;
                    move_cursor_to(b->units[chosen].x, b->units[chosen].y);
                    snprintf(label, sizeof(label), "forecast_t%du%d", g_turn, u);
                    shot(g_now - 0.03, label);
                    emit_key(g_now, K_CROSS);
                    tc_sec = g_now;
                    g_now += 0.12;
                    if (tac_combat_resolve(b, u, chosen, events, TAC_MAX_EVENTS, &n) !=
                        TAC_BATTLE_ERR_NONE) {
                        printf("PLAN ERROR attack resolve failed\n");
                        return 1;
                    }
                    printf("PLAN turn=%d unit=%d name=%s action=attack from=%d,%d dest=%d,%d down=%d target=%d name=%s targets=%d first=%d,%d rank=%d\n",
                           g_turn, u, uname(u), ux, uy, dest_x, dest_y, downs, chosen,
                           uname(chosen), tcount, (int)b->units[first].x,
                           (int)b->units[first].y, rank);
                    log_events(events, n);
                    fx = fx_total_ms(events, n);
                    if (fx == 0u) {
                        fx = 800u;
                    }
                    snprintf(label, sizeof(label), "hit_t%du%d", g_turn, u);
                    shot(tc_sec + 0.16, label);
                    g_cursor_x = dest_x;
                    g_cursor_y = dest_y;
                    if (b->result != TAC_RESULT_ONGOING) {
                        g_now = tc_sec + (double)fx / 1000.0 + 0.35;
                        shot(g_now - 0.10, "result");
                        printf("PLAN result=%s turn=%d\n",
                               b->result == TAC_RESULT_VICTORY ? "victory" : "defeat",
                               g_turn);
                        break;
                    }
                    g_now = tc_sec + (double)fx / 1000.0 + 0.45;
                } else {
                    int downs = command_downs(u, TAC_CMD_WAIT);
                    tac_battle_event events[4];
                    int n = 0;
                    int d;

                    for (d = 0; d < downs; d++) {
                        key(K_DOWN);
                    }
                    confirm_key(K_CROSS); /* Wait */
                    if (tac_battle_wait(b, u) != TAC_BATTLE_ERR_NONE) {
                        printf("PLAN ERROR wait failed unit=%d\n", u);
                        return 1;
                    }
                    printf("PLAN turn=%d unit=%d name=%s action=wait from=%d,%d dest=%d,%d down=%d\n",
                           g_turn, u, uname(u), ux, uy, dest_x, dest_y, downs);
                    g_now += 0.30;
                    g_cursor_x = dest_x;
                    g_cursor_y = dest_y;
                    if (b->result != TAC_RESULT_ONGOING) {
                        shot(g_now, "result");
                        printf("PLAN result=%s turn=%d\n",
                               b->result == TAC_RESULT_VICTORY ? "victory" : "defeat",
                               g_turn);
                        break;
                    }
                }
            }
        }
        (void)player_turn_shot;
        if (b->result != TAC_RESULT_ONGOING) {
            break;
        }
        /* Map menu: Start, Down to End Turn, Cross. */
        confirm_key(K_START);
        g_now += 0.16;
        key(K_DOWN);
        emit_key(g_now, K_CROSS);
        {
            double tc = g_now;
            int next_phase = 0;
            int saw_shot = 0;
            tac_battle_event events[4];
            int n = 0;
            int err;
            double resume;
            char banner_label[48];

            g_now += 0.15;
            snprintf(banner_label, sizeof(banner_label), "enemy_banner_t%d", g_turn);
            shot(tc + 0.32, banner_label);
            err = tac_battle_end_player_phase(b, events, 4, &n);
            if (err != TAC_BATTLE_ERR_NONE) {
                printf("PLAN ERROR end phase failed (%d)\n", err);
                return 1;
            }
            log_events(events, n);
            resume = simulate_enemy_phase(tc, &next_phase, &saw_shot);
            g_now = resume;
            if (b->result != TAC_RESULT_ONGOING) {
                shot(g_now - 0.20, "result");
                printf("PLAN result=%s turn=%d\n",
                       b->result == TAC_RESULT_VICTORY ? "victory" : "defeat", g_turn);
                break;
            }
            if (next_phase) {
                g_turn++;
            }
        }
    }

    printf("PLAN END result=%u turn=%d keys=%d shots=%d end_time=%.2f\n",
           (unsigned)b->result, g_turn, g_key_count, g_shot_count, g_now);
    {
        int i;
        for (i = 0; i < g_key_count; i++) {
            printf("KEY %.2f 0x%X\n", g_keys[i].t, g_keys[i].mask);
        }
        for (i = 0; i < g_shot_count; i++) {
            printf("SHOT %.2f %s\n", g_shots[i].t, g_shots[i].name);
        }
    }
    return 0;
}
