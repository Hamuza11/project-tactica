#include "tactica/units.h"

#include <stddef.h>
#include <string.h>

static int weapon_fits_mask(uint32_t mask, uint8_t weapon_type)
{
    if (weapon_type >= 32u) {
        return 0;
    }
    return (mask & (1u << weapon_type)) != 0u;
}

static int validate_inventory(const tac_battle_defs *defs, tac_unit *unit,
                              uint8_t inv_count, const uint8_t *kinds,
                              const uint8_t *def_ids, int equipment)
{
    int i;

    if (inv_count == 0u || inv_count > TAC_MAX_INVENTORY) {
        return -1;
    }
    for (i = 0; i < (int)inv_count; i++) {
        uint8_t uses;

        if (kinds[i] == TAC_INV_WEAPON) {
            if (def_ids[i] >= defs->weapon_count) {
                return -1;
            }
        } else if (kinds[i] == TAC_INV_ITEM) {
            if (def_ids[i] >= defs->item_count) {
                return -1;
            }
        } else {
            return -1;
        }
        unit->inv_kind[i] = kinds[i];
        unit->inv_def[i] = def_ids[i];
        uses = tac_inventory_max_uses(defs, kinds[i], def_ids[i]);
        if (uses == 0u) {
            return -1;
        }
        unit->inv_uses[i] = uses;
    }
    unit->inv_count = inv_count;
    if (equipment != TAC_NO_INDEX) {
        if (equipment < 0 || equipment >= (int)inv_count ||
            unit->inv_kind[equipment] != TAC_INV_WEAPON ||
            !tac_unit_weapon_compatible(defs, unit, unit->inv_def[equipment])) {
            return -1;
        }
    }
    unit->equipment = (int8_t)equipment;
    return 0;
}

int tac_units_resolve(tac_unit *unit, const tac_battle_defs *defs)
{
    const tac_class_def *cls;
    const tac_unit_def *def;
    int i;

    if (unit == NULL || defs == NULL || defs->classes == NULL ||
        defs->units == NULL) {
        return -1;
    }
    if (unit->def_index >= defs->unit_count) {
        return -1;
    }
    def = &defs->units[unit->def_index];
    if (def->class_index >= defs->class_count ||
        def->level < 1u || def->level > 20u ||
        def->experience > 99u || def->team > TAC_TEAM_ENEMY) {
        return -1;
    }
    cls = &defs->classes[def->class_index];
    if (cls->movement_type >= TAC_MOVE_TYPE_COUNT) {
        return -1;
    }
    unit->class_index = def->class_index;
    unit->team = def->team;
    unit->level = def->level;
    unit->xp = def->experience;
    for (i = 0; i < TAC_STAT_COUNT; i++) {
        int value = (int)cls->base_stats[i] + (int)def->stat_modifiers[i];

        if (value > 999) {
            return -1;
        }
        if ((i == TAC_STAT_HP || i == TAC_STAT_MOVEMENT) && value < 1) {
            return -1;
        }
        if (i != TAC_STAT_HP && i != TAC_STAT_MOVEMENT && value < 0) {
            return -1;
        }
        unit->stats[i] = (int16_t)value;
    }
    unit->hp = unit->stats[TAC_STAT_HP];
    return 0;
}

int tac_units_init(tac_unit *unit, const tac_battle_defs *defs,
                   uint8_t unit_def_index, int x, int y, uint8_t commander)
{
    const tac_unit_def *def;

    if (unit == NULL || defs == NULL || defs->units == NULL ||
        unit_def_index >= defs->unit_count) {
        return -1;
    }
    memset(unit, 0, sizeof(*unit));
    unit->def_index = unit_def_index;
    unit->commander = commander ? 1u : 0u;
    unit->alive = 1u;
    unit->x = (uint8_t)x;
    unit->y = (uint8_t)y;
    unit->origin_x = (uint8_t)x;
    unit->origin_y = (uint8_t)y;
    unit->equipment = TAC_NO_INDEX;
    if (tac_units_resolve(unit, defs) != 0) {
        return -1;
    }
    def = &defs->units[unit_def_index];
    unit->xp_reward = def->xp_reward != 0u ? def->xp_reward : 30u;
    unit->sprite_id = def->sprite_id;
    if (validate_inventory(defs, unit, def->inv_count, def->inv_kind,
                           def->inv_def, (int)def->equipment) != 0) {
        return -1;
    }
    return 0;
}

int tac_unit_weapon_compatible(const tac_battle_defs *defs, const tac_unit *unit,
                               uint8_t weapon_def)
{
    const tac_weapon_def *weapon;
    const tac_class_def *cls;

    if (defs == NULL || unit == NULL || defs->weapons == NULL ||
        defs->classes == NULL || weapon_def >= defs->weapon_count) {
        return 0;
    }
    weapon = &defs->weapons[weapon_def];
    if (unit->class_index >= defs->class_count) {
        return 0;
    }
    cls = &defs->classes[unit->class_index];
    return weapon_fits_mask(cls->weapon_types, weapon->weapon_type);
}

int tac_unit_equipped_weapon_index(const tac_battle_defs *defs, const tac_unit *unit)
{
    int index;

    if (defs == NULL || unit == NULL) {
        return TAC_NO_INDEX;
    }
    index = (int)unit->equipment;
    if (index < 0 || index >= (int)unit->inv_count) {
        return TAC_NO_INDEX;
    }
    if (unit->inv_kind[index] != TAC_INV_WEAPON || unit->inv_uses[index] == 0u ||
        !tac_unit_weapon_compatible(defs, unit, unit->inv_def[index])) {
        return TAC_NO_INDEX;
    }
    return index;
}

const tac_weapon_def *tac_unit_weapon_def(const tac_battle_defs *defs,
                                          const tac_unit *unit)
{
    int index = tac_unit_equipped_weapon_index(defs, unit);

    if (index < 0) {
        return NULL;
    }
    return &defs->weapons[unit->inv_def[index]];
}

const tac_item_def *tac_inventory_item_def(const tac_battle_defs *defs,
                                           const tac_unit *unit, int inv_index)
{
    if (defs == NULL || unit == NULL || inv_index < 0 ||
        inv_index >= (int)unit->inv_count || unit->inv_kind[inv_index] != TAC_INV_ITEM ||
        unit->inv_def[inv_index] >= defs->item_count) {
        return NULL;
    }
    return &defs->items[unit->inv_def[inv_index]];
}

uint8_t tac_inventory_max_uses(const tac_battle_defs *defs, uint8_t kind,
                               uint8_t def_index)
{
    if (defs == NULL) {
        return 0u;
    }
    if (kind == TAC_INV_WEAPON && defs->weapons != NULL &&
        def_index < defs->weapon_count) {
        return defs->weapons[def_index].uses;
    }
    if (kind == TAC_INV_ITEM && defs->items != NULL && def_index < defs->item_count) {
        return defs->items[def_index].uses;
    }
    return 0u;
}

int tac_inventory_remove(tac_unit *unit, int inv_index)
{
    int i;

    if (unit == NULL || inv_index < 0 || inv_index >= (int)unit->inv_count) {
        return -1;
    }
    for (i = inv_index; i + 1 < (int)unit->inv_count; i++) {
        unit->inv_kind[i] = unit->inv_kind[i + 1];
        unit->inv_def[i] = unit->inv_def[i + 1];
        unit->inv_uses[i] = unit->inv_uses[i + 1];
    }
    unit->inv_count--;
    unit->inv_kind[unit->inv_count] = 0u;
    unit->inv_def[unit->inv_count] = 0u;
    unit->inv_uses[unit->inv_count] = 0u;
    if (unit->equipment == inv_index) {
        unit->equipment = TAC_NO_INDEX;
    } else if (unit->equipment > inv_index) {
        unit->equipment = (int8_t)(unit->equipment - 1);
    }
    return 0;
}
