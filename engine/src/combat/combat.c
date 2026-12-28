#include "tactica/combat.h"

#include <stddef.h>
#include <string.h>

uint32_t tac_rng_next(uint32_t *state)
{
    uint32_t x = *state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static int clamp_int(int value, int low, int high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

static int terrain_bonus(const tac_battle *battle, int x, int y, uint8_t damage_type)
{
    const tac_terrain_def *terrain = tac_battle_terrain(battle, x, y);

    if (terrain == NULL) {
        return 0;
    }
    return damage_type == (uint8_t)TAC_DAMAGE_MAGIC ? (int)terrain->resistance_bonus
                                                    : (int)terrain->defense_bonus;
}

static void strike_values(const tac_battle *battle, const tac_unit *attacker,
                          const tac_unit *defender, const tac_weapon_def *weapon,
                          int defender_x, int defender_y, int *hit, int *crit,
                          int *base)
{
    int offense;
    int defense;
    int bonus;

    *hit = clamp_int((int)weapon->hit + 2 * (int)attacker->stats[TAC_STAT_SKILL] +
                         (int)attacker->stats[TAC_STAT_LUCK] / 2 -
                         2 * (int)defender->stats[TAC_STAT_SPEED] -
                         (int)defender->stats[TAC_STAT_LUCK],
                     0, 100);
    *crit = clamp_int((int)weapon->critical + (int)attacker->stats[TAC_STAT_SKILL] / 2 -
                          (int)defender->stats[TAC_STAT_LUCK],
                      0, 100);
    if (weapon->damage_type == (uint8_t)TAC_DAMAGE_MAGIC) {
        offense = (int)attacker->stats[TAC_STAT_MAGIC];
        defense = (int)defender->stats[TAC_STAT_RESISTANCE];
    } else {
        offense = (int)attacker->stats[TAC_STAT_STRENGTH];
        defense = (int)defender->stats[TAC_STAT_DEFENSE];
    }
    bonus = terrain_bonus(battle, defender_x, defender_y, weapon->damage_type);
    *base = offense + (int)weapon->might - defense - bonus;
    if (*base < 0) {
        *base = 0;
    }
}

int tac_combat_preview_at(const tac_battle *battle, int attacker, int defender,
                          int ax, int ay, tac_combat_preview *out)
{
    const tac_unit *a;
    const tac_unit *d;
    const tac_weapon_def *weapon;
    int distance;

    if (out == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }
    memset(out, 0, sizeof(*out));
    if (battle == NULL || battle->defs == NULL ||
        attacker < 0 || attacker >= (int)battle->unit_count ||
        defender < 0 || defender >= (int)battle->unit_count || attacker == defender) {
        return TAC_BATTLE_ERR_ARG;
    }
    a = &battle->units[attacker];
    d = &battle->units[defender];
    if (battle->result != TAC_RESULT_ONGOING || !a->alive || !d->alive ||
        a->acted || a->team == d->team) {
        return TAC_BATTLE_ERR_NONE;
    }
    weapon = tac_unit_weapon_def(battle->defs, a);
    if (weapon == NULL) {
        return TAC_BATTLE_ERR_NONE;
    }
    distance = (ax > (int)d->x ? ax - (int)d->x : (int)d->x - ax) +
               (ay > (int)d->y ? ay - (int)d->y : (int)d->y - ay);
    if (distance < (int)weapon->min_range || distance > (int)weapon->max_range) {
        return TAC_BATTLE_ERR_NONE;
    }

    {
        int hit;
        int crit;
        int base;

        strike_values(battle, a, d, weapon, d->x, d->y, &hit, &crit, &base);
        out->hit = (int16_t)hit;
        out->crit = (int16_t)crit;
        out->damage = (int16_t)base;
        out->crit_damage = (int16_t)(base * 3);
        out->kills = base >= (int)d->hp ? 1u : 0u;
    }

    {
        const tac_weapon_def *counter = tac_unit_weapon_def(battle->defs, d);

        if (counter != NULL &&
            tac_map_attack_range(d->x, d->y, ax, ay, counter->min_range, counter->max_range)) {
            int hit;
            int crit;
            int base;

            strike_values(battle, d, a, counter, ax, ay, &hit, &crit, &base);
            out->counter_hit = (int16_t)hit;
            out->counter_crit = (int16_t)crit;
            out->counter_damage = (int16_t)base;
            out->counter_crit_damage = (int16_t)(base * 3);
            out->counter_kills = base >= (int)a->hp ? 1u : 0u;
            out->has_counter = 1u;
        }
    }
    out->valid = 1u;
    return TAC_BATTLE_ERR_NONE;
}

int tac_combat_get_preview(const tac_battle *battle, int attacker, int defender,
                           tac_combat_preview *out)
{
    if (out == NULL) {
        return TAC_BATTLE_ERR_ARG;
    }
    memset(out, 0, sizeof(*out));
    if (battle == NULL || attacker < 0 || attacker >= (int)battle->unit_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    return tac_combat_preview_at(battle, attacker, defender, battle->units[attacker].x,
                                 battle->units[attacker].y, out);
}

static void grant_xp_add(tac_battle *battle, int unit_index, int amount,
                         tac_battle_event *events, int event_cap, int *count)
{
    tac_unit *unit = &battle->units[unit_index];
    const tac_class_def *cls = &battle->defs->classes[unit->class_index];
    int xp = (int)unit->xp + amount;

    while (xp >= 100 && unit->level < 20u) {
        uint8_t gains = 0u;
        int stat;

        xp -= 100;
        unit->level++;
        for (stat = 0; stat < TAC_GROWTH_STAT_COUNT; stat++) {
            uint32_t roll = tac_rng_next(&battle->rng) % 100u;

            if (roll < cls->growths[stat]) {
                if (stat == TAC_STAT_HP) {
                    unit->stats[TAC_STAT_HP]++;
                    unit->hp++;
                } else {
                    unit->stats[stat]++;
                }
                gains |= (uint8_t)(1u << stat);
            }
        }
        tac_events_push(events, event_cap, count, (tac_battle_event){
            .type = TAC_EV_LEVEL_UP,
            .actor = (uint8_t)unit_index,
            .flags = gains,
            .value = (int16_t)unit->level
        });
    }
    if (unit->level == 20u && xp >= 100) {
        xp = 99;
    }
    unit->xp = (uint8_t)xp;
}

int tac_unit_grant_xp(tac_battle *battle, int unit_index, int amount,
                      tac_battle_event *events, int event_cap, int *io_count)
{
    int count = io_count != NULL ? *io_count : 0;

    if (battle == NULL || battle->defs == NULL || unit_index < 0 ||
        unit_index >= (int)battle->unit_count || amount < 0 ||
        battle->units[unit_index].class_index >= battle->defs->class_count) {
        return TAC_BATTLE_ERR_ARG;
    }
    grant_xp_add(battle, unit_index, amount, events, event_cap, &count);
    if (io_count != NULL) {
        *io_count = count;
    }
    return TAC_BATTLE_ERR_NONE;
}

static void resolve_strike(tac_battle *battle, int striker, int target,
                           int weapon_index, int target_x, int target_y,
                           tac_battle_event *events, int event_cap, int *count)
{
    tac_unit *s = &battle->units[striker];
    tac_unit *t = &battle->units[target];
    const tac_weapon_def *weapon = &battle->defs->weapons[s->inv_def[weapon_index]];
    int hit;
    int crit;
    int base;

    strike_values(battle, s, t, weapon, target_x, target_y, &hit, &crit, &base);
    tac_events_push(events, event_cap, count, (tac_battle_event){
        .type = TAC_EV_STRIKE_START,
        .actor = (uint8_t)striker,
        .target = (uint8_t)target,
        .weapon_index = (uint8_t)weapon_index
    });

    if ((int)(tac_rng_next(&battle->rng) % 100u) >= hit) {
        tac_events_push(events, event_cap, count, (tac_battle_event){
            .type = TAC_EV_STRIKE_MISS,
            .actor = (uint8_t)striker,
            .target = (uint8_t)target
        });
    } else {
        int is_crit = (int)(tac_rng_next(&battle->rng) % 100u) < crit;
        int damage = is_crit ? base * 3 : base;

        t->hp = (int16_t)(t->hp - damage);
        if (t->hp < 0) {
            t->hp = 0;
        }
        tac_events_push(events, event_cap, count, (tac_battle_event){
            .type = TAC_EV_STRIKE_HIT,
            .actor = (uint8_t)striker,
            .target = (uint8_t)target,
            .flags = is_crit ? TAC_EV_FLAG_CRIT : 0u,
            .value = (int16_t)damage,
            .extra = t->hp
        });
    }

    s->inv_uses[weapon_index]--;
    if (s->inv_uses[weapon_index] == 0u) {
        uint8_t item_def = s->inv_def[weapon_index];

        tac_inventory_remove(s, weapon_index);
        tac_events_push(events, event_cap, count, (tac_battle_event){
            .type = TAC_EV_WEAPON_BROKEN,
            .actor = (uint8_t)striker,
            .item_def = item_def
        });
    }

    if (t->hp == 0) {
        int reward = (int)t->xp_reward;

        t->alive = 0u;
        tac_events_push(events, event_cap, count, (tac_battle_event){
            .type = TAC_EV_UNIT_DEFEATED,
            .actor = (uint8_t)striker,
            .target = (uint8_t)target
        });
        grant_xp_add(battle, striker, reward, events, event_cap, count);
    }
}

int tac_combat_resolve(tac_battle *battle, int attacker, int defender,
                       tac_battle_event *events, int event_cap, int *io_count)
{
    tac_combat_preview preview;
    tac_unit *a;
    tac_unit *d;
    int weapon_index;
    int count = io_count != NULL ? *io_count : 0;
    int err;

    err = tac_combat_get_preview(battle, attacker, defender, &preview);
    if (err != TAC_BATTLE_ERR_NONE) {
        return err;
    }
    if (!preview.valid) {
        return TAC_BATTLE_ERR_RANGE;
    }
    a = &battle->units[attacker];
    d = &battle->units[defender];
    weapon_index = tac_unit_equipped_weapon_index(battle->defs, a);
    if (weapon_index < 0) {
        return TAC_BATTLE_ERR_RANGE;
    }

    tac_events_push(events, event_cap, &count, (tac_battle_event){
        .type = TAC_EV_ATTACK_START,
        .actor = (uint8_t)attacker,
        .target = (uint8_t)defender
    });
    resolve_strike(battle, attacker, defender, weapon_index, d->x, d->y, events,
                   event_cap, &count);

    if (d->alive && a->alive) {
        int counter_index = tac_unit_equipped_weapon_index(battle->defs, d);

        if (counter_index >= 0) {
            const tac_weapon_def *counter =
                &battle->defs->weapons[d->inv_def[counter_index]];

            if (tac_map_attack_range(d->x, d->y, a->x, a->y, counter->min_range,
                                     counter->max_range)) {
                resolve_strike(battle, defender, attacker, counter_index, a->x, a->y,
                               events, event_cap, &count);
            }
        }
    }

    tac_events_push(events, event_cap, &count, (tac_battle_event){
        .type = TAC_EV_ATTACK_END,
        .actor = (uint8_t)attacker,
        .target = (uint8_t)defender
    });
    a->acted = 1u;
    a->moved = 0u;
    tac_battle_invalidate_overlay(battle);
    tac_battle_check_objectives(battle);
    if (io_count != NULL) {
        *io_count = count;
    }
    return TAC_BATTLE_ERR_NONE;
}
