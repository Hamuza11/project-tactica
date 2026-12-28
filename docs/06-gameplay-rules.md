# Gameplay Rules (Version 1)

These rules are the single reference for gameplay code and tests. All rule
math uses integers. RNG means the xorshift32 generator in
[01-architecture.md](01-architecture.md).

## 1. Battlefield and movement

### 1.1 Grid

- A map is `width x height` tiles, both 8..64. Tile `(x, y)` is `rows[y][x]`.
- Every tile has one terrain definition from its legend character.
- A living unit occupies exactly one tile. Two living units never share a
  tile.
- Map edges are hard boundaries. There is no wrap-around.

### 1.2 Reachable tiles (Dijkstra)

For a unit with movement type `M`, movement points `mov`, and start tile `S`:

- Entering tile `T` costs `terrain(T).move_costs[M]`. A `null` cost means
  impassable for that movement type.
- Tiles occupied by enemy units are blocked and cannot be entered or passed.
- Tiles occupied by allied units can be entered and passed through, but cannot
  be a destination. The moving unit's own start tile is always a valid
  destination with cost 0 (stay).
- Impassable terrain and out-of-bounds tiles are blocked.

Algorithm:

```text
cost[S] = 0; parent[S] = none
open = priority queue of (cost, order) with S
while open not empty:
    pop tile T with smallest (cost, order)
    if cost[T] != stored cost of T: continue
    for D in neighbors of T in order North, East, South, West:
        if D out of bounds: continue
        if D is occupied by an enemy: continue
        if terrain(D).move_costs[M] is null: continue
        new_cost = cost[T] + terrain(D).move_costs[M]
        if new_cost > mov: continue
        if D not visited or new_cost < cost[D]:
            cost[D] = new_cost; parent[D] = T
            push (new_cost, next_order) for D
```

- The open queue pops by cost first. Equal costs pop in insertion order, which
  makes the result independent of heap implementation details.
- A tile is reachable when `cost[tile] <= mov`. The path is rebuilt by
  following `parent` from destination back to `S` and reversing it. The path
  includes `S` and the destination.
- Reachable destinations are reachable tiles that are not occupied by another
  living unit (enemy or ally). `S` is always allowed as a destination.
- Attack range from a destination uses Manhattan distance:
  `abs(ax - dx) + abs(ay - dy)` in `[weapon.min_range, weapon.max_range]`.
- Movement range overlay: reachable tiles tinted blue. Attack threat overlay:
  tiles at valid attack range from at least one reachable destination, tinted
  red (not counting tiles already shown blue). Tiles in the attack overlay are
  planning information; a unit only attacks from its final destination.

### 1.3 Moving

- A move is valid when the destination is in the reachable destination set and
  the unit has not acted.
- The unit's tile changes to the destination and stays there during its action
  menu. The move cost is not a resource that carries to later turns; movement
  points reset every phase.
- Cancelling before an action confirms restores the original tile, removes the
  moved state and restores the acted flag to false.
- Moving does not mark the unit acted. Wait, an attack or an item does.

## 2. Units

A runtime unit record contains:

| Field | Meaning |
| --- | --- |
| definition | Unit definition ID and class ID |
| runtime index | Position in deployment order, 0-based; used for tie-breaks |
| team | `player` or `enemy` from the unit definition |
| tile `(x, y)` | Current tile while alive |
| level, xp | Level 1..20, XP 0..99 |
| current HP, max HP | `current_hp` 0..max HP; defeated at 0 |
| stats | Resolved strength, magic, skill, speed, luck, defense, resistance, movement (max HP is separate) |
| acted | `true` after Wait, attack resolution or item use this phase |
| alive | `false` after defeat; defeated units are removed from the grid |
| inventory | Up to 8 instances: definition ID, kind (`weapon`/`item`), remaining uses |
| equipment | Inventory index of the equipped weapon, or none |

Starting values come from the unit and class definitions: resolved stats are
class base stats plus unit modifiers, current HP equals max HP, XP equals
starting experience, and each inventory entry starts with full uses.
Equipment points at the inventory entry for `unit.equipment`.

A living unit may take one action per phase. A unit that has acted cannot
move, attack, use an item or be selected for a move. Enemy and player units
follow the same rules.

## 3. Turn system

Battle phases:

```text
INIT -> PLAYER -> ENEMY -> PLAYER -> ENEMY -> ... -> VICTORY or DEFEAT
```

1. **Init:** Build the grid and units from the map definition. `turn = 1`,
   `phase = player`, `acted = false` for all units. Play the intro dialogue if
   the map has one.
2. **Player phase:** The player may act with any living player unit that has
   `acted == false`, in any order. Each unit completes at most one action.
   `End Turn` in the map menu ends the phase at any time. All living player
   units become `acted = true`.
3. **Enemy phase:** Living enemy units act one at a time in runtime index
   order, using the AI in section 6. Input does not change enemy actions.
   After every living enemy has acted, continue to step 4.
4. **Next turn:** If the battle is still ongoing, `turn += 1`, phase becomes
   `player`, and every living unit gets `acted = false`. Then step 2 repeats.

Objective checks run:

- after every completed action (Wait, item use, or full attack resolution);
- after a phase change (entering enemy phase and entering the next player
  phase);
- before the first player input, after initialization.

Check order is **defeat first, then victory**:

```text
if defeat condition is true:  result = DEFEAT
else if victory condition is true: result = VICTORY
else: ongoing
```

When the result is not ongoing, the battle freezes immediately. No further
actions, AI steps, phase changes or input are processed. The game plays the
result dialogue if present, then shows the result overlay.

Victory conditions:

- `defeat_all_enemies`: no living enemy unit remains.
- `defeat_enemy_commander`: every enemy deployment marked `commander` is
  defeated.

Defeat conditions:

- `all_players_defeated`: no living player unit remains.
- `player_commander_defeated`: any player deployment marked `commander` is
  defeated.

A unit cannot wait if it is dead or already acted. Ending the turn from the
map menu is allowed only in the player phase when no unit is selected and no
overlay is open.

## 4. Combat

### 4.1 Valid attacks

An attack by unit A against unit D is valid when:

- A and D are alive and on different teams;
- A is not acted and its equipped inventory entry is a weapon whose
  `weapon_type` is in A's class `weapon_types` (always true for valid content);
- D is within Manhattan distance `[min_range, max_range]` of A's equipped
  weapon;
- the battle is ongoing.

The target list for a unit is every valid enemy D, sorted by tile index
`y * width + x` ascending. Counters use the same weapon and range rules with
the defender as the attacker.

### 4.2 Strike values

For attacker A, defender D, and D's current tile terrain T:

```text
hit  = clamp(weapon.hit + 2 * A.skill + A.luck / 2 - 2 * D.speed - D.luck, 0, 100)
crit = clamp(weapon.critical + A.skill / 2 - D.luck, 0, 100)
```

`/` is integer division (floor for non-negative values).

Base damage:

```text
if weapon.damage_type == physical:
    offense = A.strength
    defense = D.defense
    bonus   = T.defense_bonus
else (magic):
    offense = A.magic
    defense = D.resistance
    bonus   = T.resistance_bonus

base = max(0, offense + weapon.might - defense - bonus)
damage on a normal hit = base
damage on a critical hit = base * 3
```

- Terrain bonus is the terrain the **defender** stands on.
- Hit chance 100 means every roll 0..99 hits. Hit chance 0 never hits.
- Critical chance is clamped to 0..100. A critical hit uses the same hit roll;
  the critical roll only happens when the strike hits.
- A strike with base damage 0 still hits and still spends one weapon use; it
  deals 0 damage.
- A critical with base damage 0 deals 0 damage.

### 4.3 Preview

A combat forecast is computed without changing state or consuming RNG:

- Primary preview: `damage` = base (non-critical), `crit_damage` = base * 3,
  `hit`, `crit`, `kills` = (`damage >= defender.current_hp`).
- Counter preview exists when the defender's equipped weapon is compatible,
  has at least one use, and the distance is within its range. It is computed
  with the roles swapped and the original attacker's tile terrain.
- The forecast shows the counter even though it only happens if the defender
  survives the primary strike. The UI labels it `Counter (if able)`.

### 4.4 Resolution order and RNG

`combat_resolve(A, D)` runs these steps in this exact order:

1. Validate the attack (section 4.1). An invalid call returns an error and
   consumes no RNG.
2. Emit `attack_start(A, D)`.
3. **Primary strike** by A against D:
   1. Emit `strike_start(A, D, weapon_index)`.
   2. Draw `r = rng % 100`. If `r >= hit`, the strike misses: emit
      `strike_miss`, skip step 3.3 and go to step 3.4.
   3. On a hit, draw `c = rng % 100`. `is_crit = (c < crit)`. Compute damage
      (normal or critical). `D.current_hp = max(0, D.current_hp - damage)`.
      Emit `strike_hit(A, D, damage, is_crit, D.current_hp)`.
   4. Spend one weapon use from A's equipped weapon. If its remaining uses
      reach 0, remove that inventory instance, clear A's equipment if it
      pointed at it, and emit `weapon_broken(A, item_id)`. This happens on hit
      and miss.
   5. If `D.current_hp == 0`: mark D defeated and remove it from the grid,
      emit `unit_defeated(D)`. A gains `D.xp_reward` XP immediately through
      `grant_xp` (section 4.5), with `level_up` events inside that step.
4. **Counterattack:** only if D is alive, A is alive, and D has a valid counter
   weapon and range (checked after step 3; D's current tile is unchanged).
   Run step 3 with D as the striker and A as the target (weapon index is D's
   equipped weapon; terrain bonus is A's tile terrain). If A is defeated, D
   gains A's `xp_reward` through `grant_xp`. A unit can counter at most once.
5. Emit `attack_end(A, D)`.
6. Mark A as `acted = true`, then run the objective check.

Notes:

- D does not counter if defeated by the primary strike.
- If D's counter weapon breaks during the counter, the strike still finishes
  first; the break event follows that strike.
- A defeated unit cannot be targeted again. Its tile becomes free immediately
  after the strike.
- There is no doubling and no follow-up attack from either side.

RNG draw order per strike: one roll for hit, then one roll for critical only
if the hit succeeded. Nothing else draws RNG during an attack (level-up rolls
happen inside `grant_xp` when a unit is defeated).

### 4.5 Experience and level-up

`grant_xp(unit, amount)`:

```text
unit.xp += amount
while unit.xp >= 100 and unit.level < 20:
    unit.xp -= 100
    unit.level += 1
    for stat in [hp, strength, magic, skill, speed, luck, defense, resistance]:
        if rng % 100 < class.growths[stat]:
            if stat == hp:
                unit.max_hp += 1
                unit.current_hp += 1
            else:
                unit.stats[stat] += 1
            record +1 gain for stat
    emit level_up(unit, gains)
if unit.level == 20 and unit.xp >= 100:
    unit.xp = 99
```

- Growths of 0 never gain; growths of 100 always gain.
- A growth of 100 still draws its roll, so the RNG sequence is fixed by the
  stat list, not by skipping guaranteed stats.
- Level-ups happen even if the unit that gains XP is an enemy; level 20 is
  the cap.

### 4.6 Worked example

Rin (Wayfinder, base stats plus `+2 hp`, `+1 luck`) stands on plain and
attacks a Hollow Raider (Raider class) standing on forest. Rin has
`sunsteel_sabre` (might 5, hit 95, crit 5, range 1, physical). The Raider has
`oakwood_maul` (might 8, hit 75, crit 0, range 1, physical).

Rin's resolved values: HP 20, strength 6, magic 1, skill 7, speed 7, luck 4,
defense 4, resistance 2. Raider values: HP 17, strength 6, magic 0, skill 4,
speed 5, luck 1, defense 3, resistance 0. Forest has defense bonus 1.

Primary strike (Rin attacks Raider on forest):

```text
hit       = clamp(95 + 2*7 + 4/2 - 2*5 - 1, 0, 100) = 100
crit      = clamp(5 + 7/2 - 1, 0, 100)              = 7
base      = max(0, 6 + 5 - 3 - 1)                   = 7
crit dmg  = 7 * 3                                   = 21
kills     = (7 >= 17) ? no
```

Counter preview (Raider attacks Rin on plain, no terrain defense bonus):

```text
hit       = clamp(75 + 2*4 + 1/2 - 2*7 - 4, 0, 100) = 65
crit      = clamp(0 + 4/2 - 4, 0, 100)              = 0
base      = max(0, 6 + 8 - 4 - 0)                   = 10
```

If the primary hits without a critical, the Raider drops to 10 HP and
counters. A critical primary (21 damage) defeats the Raider, so no counter
happens. This is a preview calculation only; actual hits depend on RNG rolls
in the order defined above.

## 5. Items

- `Item` in the action menu lists inventory entries that are items with uses
  greater than 0. Entries are listed in inventory order.
- Using an item is valid only when the unit is alive, not acted, and
  `current_hp < max_hp`.
- Effect: `healed = min(effect.amount, max_hp - current_hp)`;
  `current_hp += healed`; spend one use; if uses reach 0, remove the item
  instance. Emit `item_used(unit, item_id, healed)`.
- Item use marks the unit `acted = true` and triggers the objective check.
- Items cannot be used on other units in version 1. Weapons cannot be used as
  items.

## 6. Enemy AI

The AI is deliberately basic: one action at a time, no prediction of future
turns, no random choices. It uses the same movement and combat functions as
the player, so it obeys the same rules.

### 6.1 One enemy turn

For an enemy unit E that is alive and not acted, in runtime index order:

1. Compute E's reachable set and destinations using E's movement type
   (section 1.2). Destinations exclude tiles occupied by other units and
   include E's current tile (staying).
2. **Attack candidates:** If E has an equipped weapon, then for every
   reachable destination P and every living player unit T within E's weapon
   range from P, compute the strike preview with E as attacker and T as
   defender (terrain bonus from T's tile). Counter preview is computed from
   T's equipped weapon and range, with E standing on P's terrain. Ignore
   candidates where `damage == 0` and `kills` is false (a useless attack).
   Score each remaining candidate with integer arithmetic:

   ```text
   expected_primary = (preview.damage * preview.hit) / 100
   score = 4 * expected_primary
   if preview.kills:
       score += 1000
   if counter preview exists:
       expected_counter = (counter.damage * counter.hit) / 100
       score -= 3 * expected_counter
   ```

   Pick the candidate with the highest `score`. Ties are broken by:
   1. lower target runtime index;
   2. lower move cost to P (0 for staying);
   3. lower destination tile index `y * width + x`.

   If a candidate exists: move E along its path to P (if P differs from E's
   tile), then attack the chosen target. Go to step 4.
3. **No attack:** Build a movement-cost distance field from all living player
   tiles using Dijkstra over terrain passable for E's movement type. Player
   and enemy units other than E do not block this field; it measures terrain
   distance. For each reachable destination P (including staying), choose the
   one with:
   1. smallest distance-field value at P (unreachable from players counts as
      infinity);
   2. highest terrain defense bonus at P;
   3. lowest move cost to P;
   4. lowest tile index.

   If the chosen destination differs from E's tile, move E there. Then wait.
4. E has now acted. Emit `ai_action_done(E)` and continue with the next enemy.
   If the battle result is no longer ongoing, stop the enemy phase.

### 6.2 Properties

- AI never reads or changes RNG outside combat resolution.
- AI units with no useful attack still move closer or wait; they never loop
  or repeat an action in the same phase.
- A blocked map (walls, water) can make targets unreachable. The distance
  field handles this without special cases; if every reachable destination is
  at infinity, tie-breaks pick a deterministic tile (often staying if its
  defense bonus and cost win).
- AI evaluation uses normal-hit damage, not critical damage, and ignores
  level-up effects until after combat resolves.

## 7. Player input and UI flow

### 7.1 Controls

| Input | Action |
| --- | --- |
| D-pad / analog stick | Move cursor in battle; move menu selection. Analog dead zone 0.5, snapped to four directions. Cursor repeat: 350 ms initial delay, then 100 ms. |
| Cross | Confirm / advance dialogue. |
| Circle | Cancel / back; closes top overlay. In dialogue, ignored. |
| Triangle | Toggle danger range overlay (free cursor in player phase only). |
| Start | Open map menu in player phase (Resume, Save, End Turn, Quit to Title). In dialogue, ignored. |
| `L`, `R`, `Square`, `Select`, `Home` | Unbound in version 1; reserved. |

Menu navigation uses D-pad/analog up/down (left/right where a row has
choices) and Cross/Circle for confirm/back. Buttons are edge-triggered: holding
Cross does not confirm many times.

### 7.2 Cursor flow in player phase

```text
FREE --Cross on ready player unit--> MOVE_SELECT
MOVE_SELECT --Cross on destination--> ACTION_MENU (unit moves along path)
MOVE_SELECT --Circle--> FREE
ACTION_MENU --Wait--> resolve, mark acted, check objectives --> FREE / RESULT
ACTION_MENU --Cancel--> unit returns to start tile, MOVE_SELECT at start tile
ACTION_MENU --Attack--> TARGET_SELECT
ACTION_MENU --Item--> ITEM_LIST --> use item --> resolve --> FREE / RESULT
TARGET_SELECT --Cross on valid target--> resolve attack --> FREE / RESULT
TARGET_SELECT --Circle--> ACTION_MENU
ITEM_LIST --Circle--> ACTION_MENU
```

- **FREE:** Cursor moves over the map. Side panel shows terrain under the
  cursor, or the unit under the cursor with its stats, HP, XP, weapon uses and
  team. Cross on a living player unit with `acted == false` enters
  `MOVE_SELECT`; units that already acted show a greyed sprite and only their
  info. Cross on an enemy shows its info, no selection.
- **MOVE_SELECT:** The layout is `FIELD`. Blue movement range and red attack
  threat are shown. Cursor may move anywhere on the map; Cross confirms only
  when the cursor is on a reachable destination. The path from start to the
  hovered destination is drawn as dots; the side panel shows destination
  terrain. The starting tile is a valid destination (stay). Circle returns to
  `FREE`. Cross moves the unit along the path (or stays) and enters
  `ACTION_MENU`.
- **ACTION_MENU:** The command list is in the side panel. Commands:
  `Attack`, `Item`, `Wait`, `Cancel`. `Attack` is disabled when no valid
  target exists from the current tile. `Item` is disabled when no usable item
  exists or HP is full. Disabled rows are greyed and skipped by the cursor
  where practical. Start menu is not available here. `Wait` marks the unit
  acted. `Cancel` undoes the move (unit returns to its start tile with no cost)
  and returns to `MOVE_SELECT` at the start tile.
- **TARGET_SELECT:** Layout changes to `FORECAST`. The cursor jumps to the
  first valid target (lowest tile index) and can move freely over the map.
  Valid targets pulse. When the cursor is on a valid target, the side panel
  shows the full forecast (attacker and defender columns, HP, damage, hit,
  critical, kill/counter notes). Cross on a valid target confirms the attack:
  layout returns to `FIELD`, the attack resolves, and the unit becomes acted.
  Circle returns to `ACTION_MENU` at the moved tile. If the attacker somehow
  has no valid target (for example the last enemy was defeated during an
  effect), return to `ACTION_MENU`.
- **ITEM_LIST:** Lists usable items in inventory order with remaining uses.
  Cross on an item uses it on the unit, marks it acted and returns to `FREE`
  (or the result flow). Circle returns to `ACTION_MENU` at the moved tile.

After the unit becomes acted, the cursor stays on its tile in `FREE`. The
sprite is drawn with a grey tint. Objective checks run after every action; if
the result is victory or defeat, the player does not regain input in `FREE`.

### 7.3 Overlays and menus

- **Map menu (Start in FREE):** Resume, Save, End Turn, Quit to Title.
  - Resume closes the menu.
  - Save opens the three save slots. Cross on a slot saves (with a confirm
    prompt when the slot is not empty), Circle goes back. Saving is allowed
    only from this menu in `FREE` during the player phase.
  - End Turn ends the player phase immediately (section 3). It is not
    available during enemy phase or while a unit is selected.
  - Quit to Title asks for confirmation and returns to the title screen
    without saving. Progress since the last save is lost.
- **Title screen:** New Game starts `start_map` from the project. Continue
  opens the save slot list and loads a valid slot. Slots show map name and
  turn number (or "Empty"). Invalid slots cannot be selected.
- **Danger range (Triangle in FREE):** Toggles an orange overlay of every tile
  within attack range of any living enemy from its current tile (no enemy
  movement is considered). It does not block movement or selection.

### 7.4 Enemy phase and phase banner

- Ending the player phase shows a short `Enemy Phase` banner, then runs AI
  units one at a time. Movement is tweened tile by tile; attacks play their
  effects on the map; damage numbers float above the target.
- Input cannot act during enemy phase. The game still reads the pad and waits
  for vblank. Holding Cross does not skip logic; optional fast-forward is
  limited to animation speed and never changes dice rolls or AI order.
- When all enemies have acted and the battle is ongoing, a `Player Phase -
  Turn N` banner shows, all living units get `acted = false`, and input
  returns in `FREE`.
- If an action ends the battle, the remaining enemies do not act. The result
  dialogue and result overlay follow.

## 8. Dialogue flow

- Intro dialogue plays after the battle is built and before the first player
  input. The cursor is hidden, input is limited to Cross (advance), and the
  `DIALOGUE` overlay is shown.
- First Cross press while text is revealing completes the current page
  immediately. A further Cross press advances to the next page of the same
  line, or to the next line when the page is the last one. After the last
  line the dialogue closes.
- Victory dialogue plays after the final action's effects and objective check.
  After it closes, the result overlay shows victory and returns to the title
  on Cross. Defeat dialogue works the same way for defeat.
- Dialogue never changes battle state.

## 9. Victory and defeat flow

- On `VICTORY`: freeze the battle, play map dialogue `victory` if present,
  then show the result overlay with the map name and turn count. Cross returns
  to the title screen. Save files are not modified.
- On `DEFEAT`: freeze the battle, play map dialogue `defeat` if present, then
  show the result overlay with a defeat message and turn count. Cross returns
  to the title screen. Save files are not modified.

## 10. Save and load

The file layout and checksum are in [01-architecture.md](01-architecture.md).
Saving happens only from the map menu in `FREE` during the player phase. The
saved snapshot contains map ID, turn, phase, RNG state and all unit runtime
records listed in section 2, including defeated status, positions, stats, HP,
XP, level, inventory instances with remaining uses, equipment index and acted
flags.

Loading:

1. Validate magic, version, length and CRC32.
2. Rebuild the battle from the map and unit definitions.
3. Apply saved turn, phase, RNG state and unit records.
4. Validate every applied record: unit count, definition kinds, tile bounds,
   unique living positions, HP/XP/level limits, inventory count and
   equipment index. If anything fails, loading fails with a message and the
   current state remains unchanged.
5. Enter the battle in the restored state. Since saves are taken in `FREE`,
   the restored phase is normally player phase; the loader still accepts the
   stored phase value.

If content files changed after a save was written (for example a map was made
smaller or a unit ID was removed), the load fails cleanly instead of guessing.

## 11. Test requirements

Host tests must cover at least:

- Dijkstra reachable sets and paths on mixed costs, with water/walls and
  allied/enemy blocking, and equal-cost tie behavior.
- Stat resolution, hit/crit/damage formulas and clamps, counter eligibility,
  weapon durability and breaking, defeat removal, XP and level-up with a
  fixed RNG seed.
- Worked example numbers from section 4.6.
- Objective checks, check order, acted flags, phase transitions and turn
  increment.
- AI attack scoring and tie-breaks, no-attack movement, blocked maps and
  end-of-phase behavior, using a fixed scenario and asserting chosen actions.
- Item healing rules and disabled cases.
- Save round-trip equality, CRC rejection, truncated file rejection and
  content-mismatch rejection.
