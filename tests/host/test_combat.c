#include <stdio.h>
#include <string.h>

#include "m2_fixture.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "combat test failed: %s (line %d)\n", (message),   \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

/* Runtime unit slots in the fixture deployment order. */
#define SLOT_RIN 0
#define SLOT_TOMA 1
#define SLOT_RAIDER 2
#define SLOT_RAIDER_B 3
#define SLOT_ARCHER 4

static tac_battle g_battle;
static uint8_t g_cells[FX_TILES];
static uint8_t g_tiles[FX_TILES];

/* Local custom tables for clamp, magic, growth and reward cases. */
static tac_terrain_def c_terrains[3];
static tac_class_def c_classes[2];
static tac_weapon_def c_weapons[2];
static tac_item_def c_items[1];
static tac_unit_def c_units[2];
static tac_deployment c_deps[2];
static uint8_t c_cells[FX_TILES];
static uint8_t c_tiles[FX_TILES];
static tac_map_def c_map;
static tac_battle_defs c_defs;

static uint32_t ref_rng(uint32_t *state)
{
    uint32_t x = *state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static int reset_battle(void)
{
    return fx_init(&g_battle, g_cells, g_tiles);
}

static void set_terrain(int x, int y, uint8_t terrain)
{
    int index = y * FX_WIDTH + x;

    g_cells[index] = terrain;
    g_tiles[index] = terrain;
    g_battle.cells[index] = terrain;
    g_battle.tiles[index] = terrain;
}

static int count_events(const tac_battle_event *events, int count, uint8_t type)
{
    int found = 0;
    int i;

    for (i = 0; i < count; i++) {
        if (events[i].type == type) {
            found++;
        }
    }
    return found;
}

static void custom_reset_tables(void)
{
    static const tac_terrain_def terrains[3] = {
        { "plain", "Plain", "", 0, 0, 0, { 1, 1, 1, 1 } },
        { "ward", "Ward", "", 1, 3, 5, { 1, 1, 1, 1 } },
        { "forest", "Forest", "", 2, 1, 0, { 2, 2, 3, 1 } }
    };
    static const tac_class_def classes[2] = {
        { "blade", "Blade", TAC_MOVE_FOOT,
          { 10, 5, 4, 3, 2, 0, 2, 1, 3 },
          { 100, 100, 0, 0, 0, 0, 0, 100, 0 }, 0x3u, 0 },
        { "foe", "Foe", TAC_MOVE_FOOT,
          { 10, 5, 4, 3, 2, 0, 2, 1, 3 },
          { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 0x3u, 1 }
    };
    static const tac_weapon_def weapons[2] = {
        { "blade", "Blade", 0, TAC_DAMAGE_PHYSICAL, 5, 100, 0, 1, 1, 10 },
        { "bolt", "Bolt", 1, TAC_DAMAGE_MAGIC, 5, 100, 0, 1, 1, 10 }
    };
    static const tac_item_def items[1] = {
        { "tonic", "Tonic", 10, 2 }
    };
    static const tac_unit_def units[2] = {
        { "hero", "Hero", TAC_TEAM_PLAYER, 0, 1, 0,
          { 0 }, 2, { TAC_INV_WEAPON, TAC_INV_ITEM }, { 0, 0 }, 0, 30, 0 },
        { "foe", "Foe", TAC_TEAM_ENEMY, 1, 1, 0,
          { 0 }, 1, { TAC_INV_WEAPON }, { 1 }, 0, 30, 1 }
    };

    memcpy(c_terrains, terrains, sizeof(terrains));
    memcpy(c_classes, classes, sizeof(classes));
    memcpy(c_weapons, weapons, sizeof(weapons));
    memcpy(c_items, items, sizeof(items));
    memcpy(c_units, units, sizeof(units));
    memset(c_deps, 0, sizeof(c_deps));
    c_deps[0].unit_def = 0;
    c_deps[0].x = 5;
    c_deps[0].y = 5;
    c_deps[1].unit_def = 1;
    c_deps[1].x = 6;
    c_deps[1].y = 5;
}

static int custom_init(tac_battle *battle, uint8_t victory, uint8_t defeat,
                       uint32_t seed)
{
    custom_reset_tables();
    memset(c_cells, 0, sizeof(c_cells));
    memset(c_tiles, 0, sizeof(c_tiles));
    c_map = fx_make_map(c_cells, c_tiles, FX_WIDTH, FX_HEIGHT, c_deps, 2);
    c_map.victory = victory;
    c_map.defeat = defeat;
    memset(&c_defs, 0, sizeof(c_defs));
    c_defs.terrains = c_terrains;
    c_defs.terrain_count = 3;
    c_defs.classes = c_classes;
    c_defs.class_count = 2;
    c_defs.weapons = c_weapons;
    c_defs.weapon_count = 2;
    c_defs.items = c_items;
    c_defs.item_count = 1;
    c_defs.units = c_units;
    c_defs.unit_count = 2;
    c_defs.map = &c_map;
    return tac_battle_init(battle, &c_defs, seed);
}

static int test_stats(void)
{
    const tac_unit *rin;
    const tac_unit *toma;
    const tac_unit *raider;
    const tac_unit *archer;

    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "fixture battle init");
    rin = &g_battle.units[SLOT_RIN];
    toma = &g_battle.units[SLOT_TOMA];
    raider = &g_battle.units[SLOT_RAIDER];
    archer = &g_battle.units[SLOT_ARCHER];

    CHECK(rin->stats[TAC_STAT_HP] == 20 && rin->hp == 20, "Rin hp 20");
    CHECK(rin->stats[TAC_STAT_STRENGTH] == 6, "Rin strength 6");
    CHECK(rin->stats[TAC_STAT_MAGIC] == 1, "Rin magic 1");
    CHECK(rin->stats[TAC_STAT_SKILL] == 7, "Rin skill 7");
    CHECK(rin->stats[TAC_STAT_SPEED] == 7, "Rin speed 7");
    CHECK(rin->stats[TAC_STAT_LUCK] == 4, "Rin luck 4");
    CHECK(rin->stats[TAC_STAT_DEFENSE] == 4, "Rin defense 4");
    CHECK(rin->stats[TAC_STAT_RESISTANCE] == 2, "Rin resistance 2");
    CHECK(rin->stats[TAC_STAT_MOVEMENT] == 5, "Rin movement 5");

    CHECK(raider->stats[TAC_STAT_HP] == 17 && raider->hp == 17, "Raider hp 17");
    CHECK(raider->stats[TAC_STAT_STRENGTH] == 6, "Raider strength 6");
    CHECK(raider->stats[TAC_STAT_SKILL] == 4, "Raider skill 4");
    CHECK(raider->stats[TAC_STAT_SPEED] == 5, "Raider speed 5");
    CHECK(raider->stats[TAC_STAT_LUCK] == 1, "Raider luck 1");
    CHECK(raider->stats[TAC_STAT_DEFENSE] == 3, "Raider defense 3");
    CHECK(toma->stats[TAC_STAT_HP] == 25 && toma->hp == 25, "Toma hp 25");
    CHECK(archer->stats[TAC_STAT_SPEED] == 7, "Archer speed 7");

    CHECK(rin->inv_count == 2, "Rin has two inventory entries");
    CHECK(rin->inv_kind[0] == TAC_INV_WEAPON && rin->inv_def[0] == 0 &&
              rin->inv_uses[0] == 30, "sabre starts at 30 uses");
    CHECK(rin->inv_kind[1] == TAC_INV_ITEM && rin->inv_def[1] == 0 &&
              rin->inv_uses[1] == 2, "tonic starts at 2 uses");
    CHECK(rin->equipment == 0, "Rin equips slot 0");
    CHECK(toma->inv_count == 1 && toma->inv_uses[0] == 25,
          "maul starts at 25 uses");
    CHECK(archer->inv_count == 1 && archer->inv_uses[0] == 25 &&
              archer->inv_def[0] == 2 && archer->inv_kind[0] == TAC_INV_WEAPON,
          "shortbow starts at 25 uses");
    return 0;
}

static int test_worked_example(void)
{
    tac_combat_preview preview;
    tac_combat_preview far_preview;
    uint32_t rng_before;
    int i;

    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "fixture battle init");
    set_terrain(6, 5, FX_FOREST);
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    rng_before = g_battle.rng;
    memset(&preview, 0xA5, sizeof(preview));

    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE, "worked example preview");
    CHECK(preview.valid == 1, "worked example is a valid attack");
    CHECK(preview.hit == 100, "Rin hit 100");
    CHECK(preview.crit == 7, "Rin crit 7");
    CHECK(preview.damage == 7, "Rin damage 7");
    CHECK(preview.crit_damage == 21, "Rin crit damage 21");
    CHECK(preview.kills == 0, "Rin does not kill in one normal hit");
    CHECK(preview.has_counter == 1, "Raider has a counter preview");
    CHECK(preview.counter_hit == 65, "Raider counter hit 65");
    CHECK(preview.counter_crit == 0, "Raider counter crit 0");
    CHECK(preview.counter_damage == 10, "Raider counter damage 10");
    CHECK(preview.counter_crit_damage == 30, "Raider counter crit damage 30");
    CHECK(preview.counter_kills == 0, "Raider counter does not kill full HP Rin");

    /* Preview changes no state and no RNG. */
    CHECK(g_battle.rng == rng_before, "preview consumes no RNG");
    CHECK(g_battle.units[SLOT_RIN].hp == 20 && g_battle.units[SLOT_RAIDER].hp == 17,
          "preview changes no HP");
    CHECK(g_battle.units[SLOT_RIN].inv_uses[0] == 30 &&
              g_battle.units[SLOT_RIN].inv_uses[1] == 2 &&
              g_battle.units[SLOT_RAIDER].inv_uses[0] == 25,
          "preview spends no weapon uses");
    for (i = 0; i < (int)g_battle.unit_count; i++) {
        CHECK(g_battle.units[i].acted == 0, "preview does not mark units acted");
    }

    CHECK(tac_combat_preview_at(&g_battle, SLOT_RIN, SLOT_RAIDER, 4, 5, &far_preview) ==
              TAC_BATTLE_ERR_NONE, "preview at another tile");
    CHECK(far_preview.valid == 0, "sabre out of range from 4,5");
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 1,
          "preview at the real tile is still valid");

    /* On plain ground the numbers change by the removed forest bonus. */
    set_terrain(6, 5, FX_PLAIN);
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE, "plain preview");
    CHECK(preview.hit == 100 && preview.damage == 8 && preview.crit_damage == 24,
          "plain ground adds one damage and one hit");
    return 0;
}

static int test_rng(void)
{
    uint32_t state;
    uint32_t ref;
    int seed;
    int i;

    state = 1u;
    CHECK(tac_rng_next(&state) == 270369u, "seed 1 first value is 270369");
    ref = 1u;
    ref_rng(&ref);
    CHECK(state == ref, "xorshift state after first draw");

    for (seed = 1; seed <= 200; seed++) {
        state = (uint32_t)seed;
        ref = (uint32_t)seed;
        for (i = 0; i < 5; i++) {
            uint32_t got = tac_rng_next(&state);
            uint32_t want = ref_rng(&ref);

            if (got != want) {
                fprintf(stderr, "combat test failed: rng mismatch seed %d draw %d "
                                "(got %u want %u, line %d)\n",
                        seed, i, (unsigned)got, (unsigned)want, __LINE__);
                return 1;
            }
        }
        CHECK(state == ref, "rng state matches reference after five draws");
    }
    return 0;
}

static int test_deterministic_duel(void)
{
    int seed;
    int saw_crit_kill = 0;
    int saw_hit_counter = 0;
    int saw_counter_miss = 0;

    /* Rin (slot 0, plain) attacks Hollow Raider (slot 2, forest): the
       worked-example positions. Normal damage 7, critical damage 21. */
    for (seed = 1; seed <= 200; seed++) {
        tac_battle_event events[48];
        tac_unit *rin;
        tac_unit *raider;
        uint32_t ref = (uint32_t)seed;
        int count = 0;
        int crit;

        CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "duel init");
        set_terrain(6, 5, FX_FOREST);
        fx_place(&g_battle, SLOT_RIN, 5, 5);
        fx_place(&g_battle, SLOT_RAIDER, 6, 5);
        g_battle.rng = (uint32_t)seed;
        CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RAIDER, events, 48,
                                 &count) == TAC_BATTLE_ERR_NONE,
              "duel resolve");
        rin = &g_battle.units[SLOT_RIN];
        raider = &g_battle.units[SLOT_RAIDER];

        ref_rng(&ref); /* primary hit roll: hit 100 always hits */
        crit = (ref_rng(&ref) % 100u) < 7u;

        CHECK(count >= 5, "duel produced events");
        CHECK(events[0].type == TAC_EV_ATTACK_START &&
                  events[0].actor == SLOT_RIN && events[0].target == SLOT_RAIDER,
              "duel attack_start");
        CHECK(events[1].type == TAC_EV_STRIKE_START &&
                  events[1].actor == SLOT_RIN && events[1].target == SLOT_RAIDER &&
                  events[1].weapon_index == 0, "primary strike_start");
        CHECK(events[2].type == TAC_EV_STRIKE_HIT && events[2].actor == SLOT_RIN &&
                  events[2].target == SLOT_RAIDER, "primary strike_hit");
        CHECK(rin->acted == 1 && rin->inv_uses[0] == 29,
              "attacker acted and spent one sabre use");

        if (crit) {
            CHECK(events[2].flags == TAC_EV_FLAG_CRIT && events[2].value == 21 &&
                      events[2].extra == 0, "critical primary deals 21 on forest");
            CHECK(events[3].type == TAC_EV_UNIT_DEFEATED &&
                      events[3].actor == SLOT_RIN && events[3].target == SLOT_RAIDER,
                  "defeat event after crit");
            CHECK(events[4].type == TAC_EV_ATTACK_END && count == 5,
                  "crit kill ends the attack with no counter");
            CHECK(raider->alive == 0 && raider->hp == 0, "raider is defeated");
            CHECK(tac_battle_unit_at(&g_battle, 6, 5) == -1,
                  "defeated raider leaves the grid");
            CHECK(rin->xp == 30 && rin->level == 1, "kill grants 30 xp");
            CHECK(raider->inv_uses[0] == 25, "defeated raider never swings");
            saw_crit_kill++;
        } else {
            uint32_t counter_roll = ref_rng(&ref) % 100u;

            CHECK(events[2].flags == 0 && events[2].value == 7 &&
                      events[2].extra == 10, "normal primary deals 7, raider at 10");
            CHECK(events[3].type == TAC_EV_STRIKE_START &&
                      events[3].actor == SLOT_RAIDER && events[3].target == SLOT_RIN &&
                      events[3].weapon_index == 0, "counter strike_start");
            if (counter_roll < 65u) {
                ref_rng(&ref); /* counter crit roll; crit chance is 0 */
                CHECK(events[4].type == TAC_EV_STRIKE_HIT &&
                          events[4].actor == SLOT_RAIDER && events[4].target == SLOT_RIN,
                      "counter hits");
                CHECK(events[4].flags == 0 && events[4].value == 10 &&
                          events[4].extra == 10, "counter deals 10, Rin at 10");
                CHECK(rin->hp == 10, "counter damage applied to Rin");
                saw_hit_counter++;
            } else {
                CHECK(events[4].type == TAC_EV_STRIKE_MISS &&
                          events[4].actor == SLOT_RAIDER && events[4].target == SLOT_RIN,
                      "counter misses");
                CHECK(rin->hp == 20, "missed counter keeps Rin at 20");
                saw_counter_miss++;
            }
            CHECK(events[5].type == TAC_EV_ATTACK_END &&
                      events[5].actor == SLOT_RIN && events[5].target == SLOT_RAIDER &&
                      count == 6, "counter finish ends with attack_end");
            CHECK(raider->hp == 10 && raider->alive == 1, "raider survives at 10");
            CHECK(raider->inv_uses[0] == 24 && raider->acted == 0,
                  "counter spent a maul use and did not mark the defender acted");
        }
        CHECK(count_events(events, count, TAC_EV_STRIKE_START) == (crit ? 1 : 2),
              "one primary strike and at most one counter strike");
        CHECK(g_battle.rng == ref, "rng advanced by the exact number of draws");
        CHECK(rin->inv_uses[1] == 2 && rin->inv_count == 2,
              "item slot untouched by combat");
    }
    CHECK(saw_crit_kill > 0, "saw a critical kill in 200 seeds");
    CHECK(saw_hit_counter > 0, "saw a hit with a landing counter");
    CHECK(saw_counter_miss > 0, "saw a hit with a missed counter");
    return 0;
}

static int test_miss_spends_use(void)
{
    int seed;
    int found = 0;

    /* Hollow Raider (slot 2) attacks Rin (slot 0): hit 65, so misses exist. */
    for (seed = 1; seed <= 200 && !found; seed++) {
        tac_battle_event events[48];
        tac_unit *rin;
        tac_unit *raider;
        uint32_t ref = (uint32_t)seed;
        uint32_t roll;
        int count = 0;
        int crit;

        CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "miss init");
        fx_place(&g_battle, SLOT_RIN, 5, 5);
        fx_place(&g_battle, SLOT_RAIDER, 6, 5);
        g_battle.rng = (uint32_t)seed;
        roll = ref_rng(&ref) % 100u;
        if (roll < 65u) {
            continue;
        }
        found = 1;
        CHECK(tac_combat_resolve(&g_battle, SLOT_RAIDER, SLOT_RIN, events, 48,
                                 &count) == TAC_BATTLE_ERR_NONE,
              "resolve miss");
        rin = &g_battle.units[SLOT_RIN];
        raider = &g_battle.units[SLOT_RAIDER];

        CHECK(count >= 6, "miss produced events");
        CHECK(events[0].type == TAC_EV_ATTACK_START &&
                  events[0].actor == SLOT_RAIDER && events[0].target == SLOT_RIN,
              "miss attack_start");
        CHECK(events[1].type == TAC_EV_STRIKE_START &&
                  events[1].actor == SLOT_RAIDER && events[1].target == SLOT_RIN &&
                  events[1].weapon_index == 0, "miss strike_start");
        CHECK(events[2].type == TAC_EV_STRIKE_MISS && events[2].actor == SLOT_RAIDER &&
                  events[2].target == SLOT_RIN, "primary misses");
        CHECK(raider->inv_uses[0] == 24, "a miss still spends one maul use");
        CHECK(raider->acted == 1 && rin->acted == 0,
              "miss still marks the attacker acted");
        CHECK(events[3].type == TAC_EV_STRIKE_START &&
                  events[3].actor == SLOT_RIN && events[3].target == SLOT_RAIDER,
              "Rin counters after the miss");
        ref_rng(&ref); /* Rin hit 100 */
        crit = (ref_rng(&ref) % 100u) < 7u;
        CHECK(events[4].type == TAC_EV_STRIKE_HIT && events[4].actor == SLOT_RIN,
              "Rin counter hits");
        if (crit) {
            CHECK(events[4].flags == TAC_EV_FLAG_CRIT && events[4].value == 24 &&
                      events[4].extra == 0, "Rin counter crit deals 24");
            CHECK(events[5].type == TAC_EV_UNIT_DEFEATED &&
                      events[5].actor == SLOT_RIN && events[5].target == SLOT_RAIDER,
                  "Rin counter defeat event");
            CHECK(events[6].type == TAC_EV_ATTACK_END && count == 7,
                  "counter kill ends attack");
            CHECK(raider->alive == 0 && rin->xp == 30,
                  "defeated raider gives Rin 30 xp");
        } else {
            CHECK(events[4].flags == 0 && events[4].value == 8 &&
                      events[4].extra == 9, "Rin counter deals 8");
            CHECK(events[5].type == TAC_EV_ATTACK_END && count == 6,
                  "counter ends attack");
            CHECK(raider->alive == 1 && raider->hp == 9, "raider lives at 9");
        }
        CHECK(rin->inv_uses[0] == 29 && rin->hp == 20,
              "Rin spent one use and took no primary damage");
        CHECK(g_battle.rng == ref, "miss path consumes the expected draws");
        CHECK(count_events(events, count, TAC_EV_STRIKE_START) == 2,
              "miss still allows exactly one counter");
    }
    CHECK(found, "found a miss seed");
    return 0;
}

static int test_clamps_and_magic(void)
{
    tac_combat_preview preview;
    tac_battle_event events[48];
    int count;

    /* Magic uses magic vs resistance and the terrain resistance bonus. */
    CHECK(custom_init(&g_battle, TAC_VICTORY_DEFEAT_ALL_ENEMIES,
                      TAC_DEFEAT_ALL_PLAYERS_DEFEATED, 5u) == TAC_BATTLE_ERR_NONE,
          "custom init");
    g_battle.cells[5 * FX_WIDTH + 6] = 1; /* defender stands on ward terrain */
    g_battle.units[0].inv_kind[0] = TAC_INV_WEAPON;
    g_battle.units[0].inv_def[0] = 1; /* bolt: magic */
    g_battle.units[0].inv_uses[0] = 10;
    g_battle.units[0].equipment = 0;
    CHECK(tac_combat_get_preview(&g_battle, 0, 1, &preview) == TAC_BATTLE_ERR_NONE,
          "magic preview");
    CHECK(preview.valid == 1, "magic attack valid");
    CHECK(preview.damage == 3, "magic 4+5-1-5 terrain = 3");
    CHECK(preview.crit_damage == 9, "magic crit damage 9");
    CHECK(preview.hit == 100, "magic hit clamps to 100");
    CHECK(preview.crit == 1, "magic crit 1");
    CHECK(preview.has_counter == 1 && preview.counter_damage == 8,
          "magic counter 4+5-1-0 = 8");

    /* Same attacker with a physical blade: 5+5-2-3 terrain = 5. */
    g_battle.units[0].inv_def[0] = 0;
    CHECK(tac_combat_get_preview(&g_battle, 0, 1, &preview) == TAC_BATTLE_ERR_NONE,
          "physical preview on ward");
    CHECK(preview.damage == 5, "physical 5+5-2-3 terrain = 5");

    /* Base damage floors at 0; a critical with base 0 still deals 0. */
    CHECK(custom_init(&g_battle, 0, 0, 5u) == TAC_BATTLE_ERR_NONE, "zero floor init");
    g_battle.units[1].stats[TAC_STAT_DEFENSE] = 50;
    g_battle.units[0].stats[TAC_STAT_SKILL] = 200; /* crit clamps to 100 */
    CHECK(tac_combat_get_preview(&g_battle, 0, 1, &preview) == TAC_BATTLE_ERR_NONE,
          "zero floor preview");
    CHECK(preview.damage == 0 && preview.crit_damage == 0, "base floor and crit 0");
    CHECK(preview.hit == 100 && preview.crit == 100, "extreme hit/crit clamp to 100");
    CHECK(preview.kills == 0, "zero damage never kills");
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, 0, 1, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "resolve zero damage");
    CHECK(events[2].type == TAC_EV_STRIKE_HIT && events[2].flags == TAC_EV_FLAG_CRIT &&
              events[2].value == 0 && events[2].extra == 10,
          "zero damage crit still hits and deals 0");
    CHECK(g_battle.units[1].hp == 10, "zero damage leaves HP unchanged");
    CHECK(g_battle.units[0].inv_uses[0] == 9 && g_battle.units[0].acted == 1,
          "zero damage hit still spends a use and acts");

    /* Hit chance 0 never hits but still spends a use. */
    CHECK(custom_init(&g_battle, 0, 0, 5u) == TAC_BATTLE_ERR_NONE, "hit zero init");
    c_weapons[0].hit = 0;
    g_battle.units[0].stats[TAC_STAT_SKILL] = 0;
    g_battle.units[0].stats[TAC_STAT_LUCK] = 0;
    g_battle.units[1].stats[TAC_STAT_SPEED] = 50;
    g_battle.units[1].stats[TAC_STAT_LUCK] = 20;
    CHECK(tac_combat_get_preview(&g_battle, 0, 1, &preview) == TAC_BATTLE_ERR_NONE,
          "hit zero preview");
    CHECK(preview.valid == 1 && preview.hit == 0 && preview.crit == 0,
          "hit and crit clamp to 0");
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, 0, 1, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "resolve hit zero");
    CHECK(events[2].type == TAC_EV_STRIKE_MISS && events[2].actor == 0 &&
              events[2].target == 1, "hit 0 always misses");
    CHECK(g_battle.units[1].hp == 10, "missed target takes no damage");
    CHECK(g_battle.units[0].inv_uses[0] == 9, "hit 0 miss still spends a use");

    /* Upper clamps: hit 270 -> 100, crit 105 -> 100. */
    CHECK(custom_init(&g_battle, 0, 0, 5u) == TAC_BATTLE_ERR_NONE, "high clamp init");
    c_weapons[0].hit = 250;
    c_weapons[0].critical = 100;
    g_battle.units[0].stats[TAC_STAT_SKILL] = 10;
    g_battle.units[1].stats[TAC_STAT_SPEED] = 0;
    g_battle.units[1].stats[TAC_STAT_LUCK] = 0;
    CHECK(tac_combat_get_preview(&g_battle, 0, 1, &preview) == TAC_BATTLE_ERR_NONE,
          "high clamp preview");
    CHECK(preview.hit == 100 && preview.crit == 100, "hit and crit clamp at 100");
    CHECK(preview.damage == 8 && preview.crit_damage == 24,
          "custom blade deals 5+5-2 = 8");
    return 0;
}

static int test_counter_rules(void)
{
    tac_combat_preview preview;
    tac_battle_event events[48];
    int count;
    int seed;
    int found;

    /* Unarmed defender never counters. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "unarmed init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.units[SLOT_RAIDER].equipment = TAC_NO_INDEX;
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 1, "preview vs unarmed");
    CHECK(preview.has_counter == 0, "unarmed defender has no counter preview");
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RAIDER, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "resolve vs unarmed");
    CHECK(count_events(events, count, TAC_EV_STRIKE_START) == 1,
          "unarmed defender makes no counter strike");
    CHECK(g_battle.units[SLOT_RAIDER].inv_uses[0] == 25,
          "unarmed defender never spends a use");

    /* Shortbow range is exactly 2. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "range init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_ARCHER, 7, 5); /* distance 2 */
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_ARCHER, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0,
          "sabre cannot attack at distance 2");
    CHECK(tac_combat_get_preview(&g_battle, SLOT_ARCHER, SLOT_RIN, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 1,
          "bow attacks at distance 2");
    CHECK(preview.damage == 5 && preview.crit_damage == 15, "archer damage 5/15");
    CHECK(preview.has_counter == 0, "sabre cannot counter at distance 2");
    fx_place(&g_battle, SLOT_ARCHER, 6, 5); /* distance 1 */
    CHECK(tac_combat_get_preview(&g_battle, SLOT_ARCHER, SLOT_RIN, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0,
          "bow is invalid at distance 1");
    fx_place(&g_battle, SLOT_ARCHER, 8, 5); /* distance 3 */
    CHECK(tac_combat_get_preview(&g_battle, SLOT_ARCHER, SLOT_RIN, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0,
          "bow is invalid at distance 3");
    fx_place(&g_battle, SLOT_ARCHER, 7, 5);
    g_battle.units[SLOT_RIN].hp = 5;
    CHECK(tac_combat_get_preview(&g_battle, SLOT_ARCHER, SLOT_RIN, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.kills == 1,
          "kills flag when damage equals defender HP");
    g_battle.units[SLOT_RIN].hp = 6;
    CHECK(tac_combat_get_preview(&g_battle, SLOT_ARCHER, SLOT_RIN, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.kills == 0,
          "no kill flag when damage is below defender HP");

    /* Attacker defeated by the counter: counter finishes, XP is granted. */
    found = 0;
    for (seed = 1; seed <= 200 && !found; seed++) {
        uint32_t ref = (uint32_t)seed;

        CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "lethal counter init");
        fx_place(&g_battle, SLOT_RIN, 5, 5);
        fx_place(&g_battle, SLOT_RAIDER, 6, 5);
        g_battle.units[SLOT_RIN].hp = 5;
        g_battle.rng = (uint32_t)seed;
        ref_rng(&ref); /* Rin hit 100 */
        if ((ref_rng(&ref) % 100u) < 7u) {
            continue; /* skip primary critical kill */
        }
        if ((ref_rng(&ref) % 100u) >= 65u) {
            continue; /* want the counter to land */
        }
        ref_rng(&ref); /* counter crit roll, crit chance 0 */
        found = 1;
        count = 0;
        CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RAIDER, events, 48,
                                 &count) == TAC_BATTLE_ERR_NONE,
              "resolve lethal counter");
        CHECK(count == 7, "lethal counter event count");
        CHECK(events[3].type == TAC_EV_STRIKE_START &&
                  events[3].actor == SLOT_RAIDER && events[3].target == SLOT_RIN,
              "Raider counter starts");
        CHECK(events[4].type == TAC_EV_STRIKE_HIT && events[4].actor == SLOT_RAIDER &&
                  events[4].value == 10 && events[4].extra == 0,
              "counter kills Rin");
        CHECK(events[5].type == TAC_EV_UNIT_DEFEATED &&
                  events[5].actor == SLOT_RAIDER && events[5].target == SLOT_RIN,
              "Rin defeat event follows the counter");
        CHECK(events[6].type == TAC_EV_ATTACK_END && events[6].actor == SLOT_RIN &&
                  events[6].target == SLOT_RAIDER, "attack_end still follows");
        CHECK(g_battle.units[SLOT_RIN].alive == 0 &&
                  tac_battle_unit_at(&g_battle, 5, 5) == -1,
              "defeated Rin leaves the grid");
        CHECK(g_battle.units[SLOT_RAIDER].alive == 1 &&
                  g_battle.units[SLOT_RAIDER].hp == 9,
              "Raider survives at 9 HP");
        CHECK(g_battle.units[SLOT_RAIDER].xp == 30,
              "Raider gains Rin's 30 xp reward");
        CHECK(count_events(events, count, TAC_EV_STRIKE_START) == 2,
              "exactly one counter strike");
        CHECK(count_events(events, count, TAC_EV_STRIKE_HIT) == 2,
              "two hits landed");
        CHECK(g_battle.rng == ref, "lethal counter uses the expected draws");
    }
    CHECK(found, "found a lethal counter seed");
    return 0;
}

static int test_weapon_breaking(void)
{
    tac_battle_event events[48];
    tac_combat_preview preview;
    int count;
    int seed;
    int found;

    /* Attacker's last sabre use breaks; the tonic shifts down. */
    found = 0;
    for (seed = 1; seed <= 200 && !found; seed++) {
        uint32_t ref = (uint32_t)seed;

        CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "attacker break init");
        fx_place(&g_battle, SLOT_RIN, 5, 5);
        fx_place(&g_battle, SLOT_RAIDER, 6, 5);
        g_battle.units[SLOT_RIN].inv_uses[0] = 1;
        g_battle.rng = (uint32_t)seed;
        ref_rng(&ref); /* hit roll, hit 100 */
        if ((ref_rng(&ref) % 100u) < 7u) {
            continue; /* avoid a primary crit kill so the counter runs */
        }
        found = 1;
        count = 0;
        CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RAIDER, events, 48,
                                 &count) == TAC_BATTLE_ERR_NONE,
              "resolve attacker break");
        CHECK(events[2].type == TAC_EV_STRIKE_HIT, "primary hits before break");
        CHECK(events[3].type == TAC_EV_WEAPON_BROKEN &&
                  events[3].actor == SLOT_RIN && events[3].item_def == 0,
              "sabre broken event follows the strike");
        CHECK(events[4].type == TAC_EV_STRIKE_START &&
                  events[4].actor == SLOT_RAIDER,
              "counter still happens after the attacker's weapon breaks");
        CHECK(g_battle.units[SLOT_RIN].inv_count == 1, "sabre removed from inventory");
        CHECK(g_battle.units[SLOT_RIN].inv_kind[0] == TAC_INV_ITEM &&
                  g_battle.units[SLOT_RIN].inv_def[0] == 0 &&
                  g_battle.units[SLOT_RIN].inv_uses[0] == 2,
              "tonic moved to slot 0 with full uses");
        CHECK(g_battle.units[SLOT_RIN].equipment == TAC_NO_INDEX,
              "equipment cleared when its weapon breaks");
        CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
                  TAC_BATTLE_ERR_NONE && preview.valid == 0,
              "unarmed Rin has no valid attack");
        CHECK(g_battle.units[SLOT_RAIDER].inv_uses[0] == 24,
              "Raider counter spent one maul use");
    }
    CHECK(found, "found an attacker break seed");

    /* Defender's last maul use breaks during the counter. */
    found = 0;
    for (seed = 1; seed <= 200 && !found; seed++) {
        uint32_t ref = (uint32_t)seed;

        CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "counter break init");
        fx_place(&g_battle, SLOT_RIN, 5, 5);
        fx_place(&g_battle, SLOT_RAIDER, 6, 5);
        g_battle.units[SLOT_RAIDER].inv_uses[0] = 1;
        g_battle.rng = (uint32_t)seed;
        ref_rng(&ref); /* hit roll, hit 100 */
        if ((ref_rng(&ref) % 100u) < 7u) {
            continue; /* avoid primary crit kill */
        }
        if ((ref_rng(&ref) % 100u) >= 65u) {
            continue; /* want the counter hit */
        }
        ref_rng(&ref); /* counter crit roll, crit 0 */
        found = 1;
        count = 0;
        CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RAIDER, events, 48,
                                 &count) == TAC_BATTLE_ERR_NONE,
              "resolve counter break");
        /* attack_start, primary start, primary hit, counter start, counter
           hit, weapon_broken, attack_end */
        CHECK(count == 7, "counter break event count");
        CHECK(events[4].type == TAC_EV_STRIKE_HIT &&
                  events[4].actor == SLOT_RAIDER && events[4].value == 10 &&
                  events[4].extra == 10, "counter lands before its weapon breaks");
        CHECK(events[5].type == TAC_EV_WEAPON_BROKEN &&
                  events[5].actor == SLOT_RAIDER && events[5].item_def == 1,
              "maul broken event follows the counter strike");
        CHECK(events[6].type == TAC_EV_ATTACK_END, "attack_end follows the break");
        CHECK(g_battle.units[SLOT_RAIDER].inv_count == 0 &&
                  g_battle.units[SLOT_RAIDER].equipment == TAC_NO_INDEX,
              "Raider maul removed and equipment cleared");
        CHECK(g_battle.units[SLOT_RIN].hp == 10, "counter still landed");
    }
    CHECK(found, "found a counter break seed");

    /* A miss also breaks the last use. */
    CHECK(custom_init(&g_battle, 0, 0, 9u) == TAC_BATTLE_ERR_NONE,
          "miss break init");
    c_weapons[0].hit = 0;
    g_battle.units[0].stats[TAC_STAT_SKILL] = 0;
    g_battle.units[1].stats[TAC_STAT_SPEED] = 10;
    g_battle.units[1].stats[TAC_STAT_LUCK] = 10;
    g_battle.units[0].inv_uses[0] = 1;
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, 0, 1, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "resolve miss break");
    CHECK(events[2].type == TAC_EV_STRIKE_MISS, "weapon misses first");
    CHECK(events[3].type == TAC_EV_WEAPON_BROKEN && events[3].actor == 0 &&
              events[3].item_def == 0, "weapon breaks on a miss");
    CHECK(g_battle.units[0].inv_count == 1 &&
              g_battle.units[0].inv_kind[0] == TAC_INV_ITEM &&
              g_battle.units[0].inv_def[0] == 0, "item shifted after miss break");
    CHECK(g_battle.units[0].equipment == TAC_NO_INDEX,
          "equipment cleared after miss break");
    return 0;
}

static int test_xp_and_level_up(void)
{
    tac_battle_event events[48];
    uint32_t ref;
    int count;
    int i;
    int seed;

    {
        static tac_battle no_defs;
        memset(&no_defs, 0, sizeof(no_defs));
        CHECK(tac_unit_grant_xp(&no_defs, 0, 10, events, 48, NULL) == TAC_BATTLE_ERR_ARG,
              "grant xp without defs rejected");
    }

    /* Simple thresholds: 30 xp, then 90, then level up at 100. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "xp init");
    count = 0;
    ref = g_battle.rng;
    CHECK(tac_unit_grant_xp(&g_battle, SLOT_RIN, 30, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "grant 30 xp");
    CHECK(count == 0 && g_battle.units[SLOT_RIN].xp == 30 &&
              g_battle.units[SLOT_RIN].level == 1, "30 xp is stored, no level");
    CHECK(g_battle.rng == ref, "no level-up consumes no RNG");
    CHECK(tac_unit_grant_xp(&g_battle, SLOT_RIN, 60, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "grant 60 xp");
    CHECK(g_battle.units[SLOT_RIN].xp == 90 && g_battle.units[SLOT_RIN].level == 1,
          "90 xp is stored");

    {
        uint8_t gains = 0;
        int16_t stats_before[TAC_STAT_COUNT];
        int hp_before = g_battle.units[SLOT_RIN].hp;

        for (i = 0; i < TAC_STAT_COUNT; i++) {
            stats_before[i] = g_battle.units[SLOT_RIN].stats[i];
        }
        ref = g_battle.rng;
        count = 0;
        CHECK(tac_unit_grant_xp(&g_battle, SLOT_RIN, 10, events, 48, &count) ==
                  TAC_BATTLE_ERR_NONE, "grant 10 xp to level up");
        CHECK(g_battle.units[SLOT_RIN].level == 2 &&
                  g_battle.units[SLOT_RIN].xp == 0, "level 2 at 100 xp");
        CHECK(count == 1 && events[0].type == TAC_EV_LEVEL_UP &&
                  events[0].actor == SLOT_RIN && events[0].value == 2,
              "one level_up event");
        for (i = 0; i < TAC_GROWTH_STAT_COUNT; i++) {
            uint32_t roll = ref_rng(&ref) % 100u;

            if (roll < FX_CLASSES[0].growths[i]) {
                gains |= (uint8_t)(1u << i);
            }
        }
        CHECK(events[0].flags == gains, "level_up flags match the 8 growth rolls");
        CHECK(g_battle.rng == ref, "level-up consumes exactly 8 RNG draws");
        for (i = 0; i < TAC_GROWTH_STAT_COUNT; i++) {
            int want = stats_before[i] + (((gains >> i) & 1u) != 0u ? 1 : 0);

            CHECK(g_battle.units[SLOT_RIN].stats[i] == want,
                  "stat gain matches the bitmask");
        }
        CHECK(g_battle.units[SLOT_RIN].stats[TAC_STAT_MOVEMENT] ==
                  stats_before[TAC_STAT_MOVEMENT], "movement never grows");
        CHECK(g_battle.units[SLOT_RIN].hp ==
                  hp_before + (((gains & 1u) != 0u) ? 1 : 0),
              "HP gain also heals current HP");
    }

    /* Growth 0 never gains, but still draws all 8 rolls. */
    for (seed = 1; seed <= 20; seed++) {
        int16_t stats_before[TAC_STAT_COUNT];

        CHECK(custom_init(&g_battle, 0, 0, (uint32_t)seed) == TAC_BATTLE_ERR_NONE,
              "zero growth init");
        for (i = 0; i < TAC_STAT_COUNT; i++) {
            stats_before[i] = g_battle.units[1].stats[i];
        }
        ref = (uint32_t)seed;
        count = 0;
        CHECK(tac_unit_grant_xp(&g_battle, 1, 100, events, 48, &count) ==
                  TAC_BATTLE_ERR_NONE, "zero growth grant");
        CHECK(g_battle.units[1].level == 2 && g_battle.units[1].xp == 0 &&
                  count == 1, "foe leveled once");
        CHECK(events[0].type == TAC_EV_LEVEL_UP && events[0].flags == 0,
              "zero growths never gain");
        for (i = 0; i < TAC_STAT_COUNT; i++) {
            CHECK(g_battle.units[1].stats[i] == stats_before[i],
                  "zero growths keep stats");
        }
        for (i = 0; i < 8; i++) {
            ref_rng(&ref);
        }
        CHECK(g_battle.rng == ref, "zero growths still draw 8 rolls");
    }

    /* Growth 100 always gains and still draws its roll. */
    CHECK(custom_init(&g_battle, 0, 0, 7u) == TAC_BATTLE_ERR_NONE,
          "growth 100 init");
    g_battle.units[0].hp = 4;
    ref = 7u;
    count = 0;
    CHECK(tac_unit_grant_xp(&g_battle, 0, 100, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "growth 100 grant");
    CHECK(count == 1 && events[0].type == TAC_EV_LEVEL_UP &&
              events[0].flags == 0x83 && events[0].value == 2,
          "guaranteed gains are hp, strength and resistance (0x83)");
    CHECK(g_battle.units[0].level == 2 && g_battle.units[0].xp == 0, "level 2");
    CHECK(g_battle.units[0].hp == 5 && g_battle.units[0].stats[TAC_STAT_HP] == 11,
          "HP gain raises max and current HP");
    CHECK(g_battle.units[0].stats[TAC_STAT_STRENGTH] == 6 &&
              g_battle.units[0].stats[TAC_STAT_RESISTANCE] == 2,
          "strength and resistance gain");
    CHECK(g_battle.units[0].stats[TAC_STAT_MAGIC] == 4 &&
              g_battle.units[0].stats[TAC_STAT_SKILL] == 3 &&
              g_battle.units[0].stats[TAC_STAT_SPEED] == 2 &&
              g_battle.units[0].stats[TAC_STAT_LUCK] == 0 &&
              g_battle.units[0].stats[TAC_STAT_DEFENSE] == 2,
          "zero growth stats unchanged");
    for (i = 0; i < 8; i++) {
        ref_rng(&ref);
    }
    CHECK(g_battle.rng == ref, "guaranteed gains still draw all 8 rolls");

    /* Multiple level-ups in one grant. */
    CHECK(custom_init(&g_battle, 0, 0, 7u) == TAC_BATTLE_ERR_NONE,
          "multi level init");
    g_battle.units[0].xp = 99;
    ref = 7u;
    count = 0;
    CHECK(tac_unit_grant_xp(&g_battle, 0, 250, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "multi level grant");
    CHECK(g_battle.units[0].level == 4 && g_battle.units[0].xp == 49,
          "349 xp gives level 4 and 49 xp");
    CHECK(count == 3 && events[0].type == TAC_EV_LEVEL_UP &&
              events[0].value == 2 && events[1].value == 3 &&
              events[2].value == 4, "three level_up events");
    for (i = 0; i < 24; i++) {
        ref_rng(&ref);
    }
    CHECK(g_battle.rng == ref, "multi level draws 24 rolls");

    /* Level 20 cap: XP stops at 99 and no rolls happen. */
    CHECK(custom_init(&g_battle, 0, 0, 7u) == TAC_BATTLE_ERR_NONE, "cap init");
    g_battle.units[0].level = 20;
    g_battle.units[0].xp = 95;
    ref = g_battle.rng;
    count = 0;
    CHECK(tac_unit_grant_xp(&g_battle, 0, 30, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "cap grant");
    CHECK(g_battle.units[0].level == 20 && g_battle.units[0].xp == 99 &&
              count == 0, "level 20 caps xp at 99");
    CHECK(g_battle.rng == ref, "level 20 consumes no RNG");

    /* Kill rewards come from the defeated unit's xp_reward (archer 35). */
    {
        int found = 0;

        for (seed = 1; seed <= 200 && !found; seed++) {
            uint32_t ref2 = (uint32_t)seed;

            CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "archer kill init");
            fx_place(&g_battle, SLOT_TOMA, 5, 5);
            fx_place(&g_battle, SLOT_ARCHER, 6, 5);
            g_battle.units[SLOT_ARCHER].hp = 5;
            g_battle.rng = (uint32_t)seed;
            if (ref_rng(&ref2) % 100u >= 69u) {
                continue; /* Toma maul hit is 69 */
            }
            found = 1;
            count = 0;
            CHECK(tac_combat_resolve(&g_battle, SLOT_TOMA, SLOT_ARCHER, events, 48,
                                     &count) == TAC_BATTLE_ERR_NONE,
                  "resolve archer kill");
            ref_rng(&ref2); /* crit roll; crit chance is 0 */
            CHECK(g_battle.units[SLOT_ARCHER].alive == 0 &&
                      tac_battle_unit_at(&g_battle, 6, 5) == -1,
                  "archer defeated and removed");
            CHECK(g_battle.units[SLOT_TOMA].xp == 35, "archer grants 35 xp");
            CHECK(count_events(events, count, TAC_EV_UNIT_DEFEATED) == 1 &&
                      count_events(events, count, TAC_EV_LEVEL_UP) == 0,
                  "defeat event without a level up");
            CHECK(g_battle.rng == ref2, "kill consumes hit and crit rolls");
        }
        CHECK(found, "found an archer kill seed");
    }

    /* A custom xp_reward is read from the defeated runtime unit. */
    CHECK(custom_init(&g_battle, 0, 0, 3u) == TAC_BATTLE_ERR_NONE, "reward init");
    g_battle.units[1].xp_reward = 77;
    g_battle.units[1].hp = 8;
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, 0, 1, events, 48, &count) ==
              TAC_BATTLE_ERR_NONE, "resolve custom reward kill");
    CHECK(g_battle.units[1].alive == 0, "foe defeated");
    CHECK(g_battle.units[0].xp == 77,
          "kill grants the defeated unit's xp_reward");
    return 0;
}

static int expect_range_error(const char *message)
{
    tac_battle_event events[48];
    uint32_t rng_before = g_battle.rng;
    int rin_uses = g_battle.units[SLOT_RIN].inv_uses[0];
    int raider_uses = g_battle.units[SLOT_RAIDER].inv_uses[0];
    int count = 0;
    int err;

    events[0].type = 0xEEu;
    err = tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RAIDER, events, 48, &count);
    if (err != TAC_BATTLE_ERR_RANGE) {
        fprintf(stderr, "combat test failed: %s: expected RANGE, got %d (line %d)\n",
                message, err, __LINE__);
        return 1;
    }
    if (g_battle.rng != rng_before || count != 0 || events[0].type != 0xEEu ||
        g_battle.units[SLOT_RIN].inv_uses[0] != rin_uses ||
        g_battle.units[SLOT_RAIDER].inv_uses[0] != raider_uses) {
        fprintf(stderr, "combat test failed: %s: invalid attack changed state "
                        "(line %d)\n", message, __LINE__);
        return 1;
    }
    return 0;
}

static int test_invalid_attacks(void)
{
    tac_battle_event events[48];
    tac_combat_preview preview;
    uint32_t rng_before;
    int count = 0;

    /* Out of range. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "invalid init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 8, 5);
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0,
          "out of range preview invalid");
    CHECK(expect_range_error("out of range") == 0,
          "out of range rejected without side effects");

    /* Same team. */
    fx_place(&g_battle, SLOT_RAIDER, 12, 3);
    fx_place(&g_battle, SLOT_TOMA, 6, 5);
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_TOMA, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0, "same team preview invalid");
    rng_before = g_battle.rng;
    events[0].type = 0xEEu;
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_TOMA, events, 48, &count) ==
              TAC_BATTLE_ERR_RANGE, "same team rejected");
    CHECK(g_battle.rng == rng_before && count == 0 && events[0].type == 0xEEu &&
              g_battle.units[SLOT_RIN].inv_uses[0] == 30,
          "same team attack has no side effects");

    /* Attacker already acted. */
    fx_place(&g_battle, SLOT_TOMA, 3, 9);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.units[SLOT_RIN].acted = 1;
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0, "acted attacker preview invalid");
    CHECK(expect_range_error("attacker acted") == 0, "acted attacker rejected");

    /* Dead attacker. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "invalid init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.units[SLOT_RIN].alive = 0;
    CHECK(expect_range_error("attacker dead") == 0, "dead attacker rejected");

    /* Dead defender. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "invalid init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.units[SLOT_RAIDER].alive = 0;
    CHECK(expect_range_error("defender dead") == 0, "dead defender rejected");

    /* Both dead. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "invalid init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.units[SLOT_RIN].alive = 0;
    g_battle.units[SLOT_RAIDER].alive = 0;
    CHECK(expect_range_error("both dead") == 0, "two dead units rejected");

    /* Battle already decided. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "invalid init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.result = TAC_RESULT_VICTORY;
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, &preview) ==
              TAC_BATTLE_ERR_NONE && preview.valid == 0, "frozen battle preview invalid");
    CHECK(expect_range_error("battle frozen") == 0, "frozen battle rejected");

    /* No equipped weapon. */
    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "invalid init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 6, 5);
    g_battle.units[SLOT_RIN].equipment = TAC_NO_INDEX;
    CHECK(expect_range_error("no weapon") == 0, "attacker with cleared equipment rejected");

    /* Bad arguments return ARG and consume no RNG. */
    rng_before = g_battle.rng;
    events[0].type = 0xEEu;
    count = 0;
    CHECK(tac_combat_resolve(&g_battle, -1, SLOT_RAIDER, events, 48, &count) ==
              TAC_BATTLE_ERR_ARG, "bad attacker index is an argument error");
    CHECK(g_battle.rng == rng_before && count == 0 && events[0].type == 0xEEu,
          "bad index has no side effects");
    CHECK(tac_combat_resolve(&g_battle, SLOT_RIN, SLOT_RIN, events, 48, &count) ==
              TAC_BATTLE_ERR_ARG, "self attack is an argument error");
    CHECK(tac_combat_get_preview(&g_battle, SLOT_RIN, SLOT_RAIDER, NULL) ==
              TAC_BATTLE_ERR_ARG, "null preview output is an argument error");
    return 0;
}

static int test_target_sorting(void)
{
    int targets[TAC_MAX_UNITS];
    int count;

    CHECK(reset_battle() == TAC_BATTLE_ERR_NONE, "sorting init");
    fx_place(&g_battle, SLOT_RIN, 5, 5);
    fx_place(&g_battle, SLOT_RAIDER, 4, 5);   /* slot 2: tile 5*16+4 = 84 */
    fx_place(&g_battle, SLOT_RAIDER_B, 5, 4); /* slot 3: tile 4*16+5 = 69 */
    fx_place(&g_battle, SLOT_ARCHER, 6, 5);   /* slot 4: tile 5*16+6 = 86 */
    fx_place(&g_battle, SLOT_TOMA, 14, 10);   /* friendly unit, far away */

    count = tac_battle_valid_targets(&g_battle, SLOT_RIN, targets, TAC_MAX_UNITS);
    CHECK(count == 3, "three adjacent enemies are valid targets");
    CHECK(targets[0] == SLOT_RAIDER_B, "lowest tile index first (slot 3 at 5,4)");
    CHECK(targets[1] == SLOT_RAIDER, "second lowest tile index (slot 2 at 4,5)");
    CHECK(targets[2] == SLOT_ARCHER, "highest tile index last (slot 4 at 6,5)");

    count = tac_battle_valid_targets(&g_battle, SLOT_RIN, targets, 2);
    CHECK(count == 3 && targets[0] == SLOT_RAIDER_B && targets[1] == SLOT_RAIDER,
          "cap limits writes but returns the total");
    count = tac_battle_valid_targets(&g_battle, SLOT_RIN, targets, 1);
    CHECK(count == 3 && targets[0] == SLOT_RAIDER_B,
          "cap of one writes only the first target");
    count = tac_battle_valid_targets(&g_battle, SLOT_RIN, NULL, 0);
    CHECK(count == 3, "count works with a null output list");

    /* A dead enemy is excluded. */
    g_battle.units[SLOT_RAIDER].alive = 0;
    count = tac_battle_valid_targets(&g_battle, SLOT_RIN, targets, TAC_MAX_UNITS);
    CHECK(count == 2 && targets[0] == SLOT_RAIDER_B && targets[1] == SLOT_ARCHER,
          "dead target excluded");

    /* Out-of-range archer is excluded; a range-2 archer can target at 2. */
    fx_place(&g_battle, SLOT_ARCHER, 7, 5); /* distance 2 from Rin at 5,5 */
    count = tac_battle_valid_targets(&g_battle, SLOT_RIN, targets, TAC_MAX_UNITS);
    CHECK(count == 1 && targets[0] == SLOT_RAIDER_B, "out-of-range archer excluded");
    fx_place(&g_battle, SLOT_ARCHER, 7, 4); /* |7-5| + |4-5| = 3 */
    CHECK(tac_battle_unit_at(&g_battle, 7, 4) == SLOT_ARCHER, "archer placed at 7,4");
    fx_place(&g_battle, SLOT_ARCHER, 7, 5); /* distance 2 again */
    count = tac_battle_valid_targets(&g_battle, SLOT_ARCHER, targets, TAC_MAX_UNITS);
    CHECK(count == 1 && targets[0] == SLOT_RIN,
          "archer targets Rin at distance 2");
    fx_place(&g_battle, SLOT_ARCHER, 7, 4);
    count = tac_battle_valid_targets(&g_battle, SLOT_ARCHER, targets, TAC_MAX_UNITS);
    CHECK(count == 0, "archer at distance 3 has no target");
    return 0;
}

int main(void)
{
    if (test_stats() != 0) {
        return 1;
    }
    if (test_worked_example() != 0) {
        return 1;
    }
    if (test_rng() != 0) {
        return 1;
    }
    if (test_deterministic_duel() != 0) {
        return 1;
    }
    if (test_miss_spends_use() != 0) {
        return 1;
    }
    if (test_clamps_and_magic() != 0) {
        return 1;
    }
    if (test_counter_rules() != 0) {
        return 1;
    }
    if (test_weapon_breaking() != 0) {
        return 1;
    }
    if (test_xp_and_level_up() != 0) {
        return 1;
    }
    if (test_invalid_attacks() != 0) {
        return 1;
    }
    if (test_target_sorting() != 0) {
        return 1;
    }
    printf("combat test ok\n");
    return 0;
}
