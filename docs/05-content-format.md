# Content Format Specification

Content format version: **1**. Content is strict JSON. The engine reads it at
runtime; editing content does not require recompiling the engine.

## 1. Format rules

- Files are UTF-8 JSON objects. No comments, trailing commas or duplicate
  keys. The engine reports JSON syntax errors with file, line and column.
- Every definition file contains one object with `"kind"` and `"id"`.
- IDs match `^[a-z][a-z0-9_]{0,31}$`. Content IDs are unique across all kinds.
  Asset IDs live in their own namespace (see the asset format).
- Display strings (`name`, `title`, dialogue `speaker` and `text`) are
  printable ASCII (0x20..0x7E) in version 1. The font asset covers ASCII
  32..126, so any other character is a validation error instead of a missing
  glyph.
- Unknown fields are errors. Missing required fields are errors. There are no
  hidden defaults except where this document states one.
- Paths are relative to the project root, use `/`, and contain no `.` or `..`
  segments.
- All definition files must be listed in `content/project.json` under
  `definitions`. The loader reads that list; it does not scan folders.
- All files are loaded, then all references and rules are validated, before a
  battle can start.

### Shared value sets

| Set | Values |
| --- | --- |
| Stat keys | `hp`, `strength`, `magic`, `skill`, `speed`, `luck`, `defense`, `resistance`, `movement` |
| Growth keys | The eight combat stats: all stat keys except `movement` |
| Movement types | `foot`, `heavy`, `cavalry`, `flyer` |
| Teams | `player`, `enemy` |
| Damage types | `physical`, `magic` |
| Weapon types | Lowercase IDs such as `sabre`, `maul`, `bow`; classes list the types they can use |

## 2. Project file

`content/project.json` is the entry point. Its path inside a project is fixed.
All other paths in it are relative to the project root (the folder that
contains `content/` and `assets/`).

| Field | Type | Rule |
| --- | --- | --- |
| `format_version` | integer | Must be `1`. |
| `id` | string | Project ID, lowercase ID pattern. |
| `title` | string | 1..60 printable ASCII characters. |
| `title_background_asset` | string | Asset ID of type `image`. |
| `font_asset` | string | Asset ID of type `font`. |
| `asset_root` | string | Relative directory, normally `assets/runtime`. |
| `asset_manifest` | string | Manifest path relative to `asset_root`, normally `manifest.json`. |
| `start_map` | string | ID of the map started by New Game. |
| `definitions` | array | Non-empty list of unique paths to definition files. |

Example: [docs/examples/content/project.json](examples/content/project.json).

At runtime, a project is mounted as:

```text
<data root>/
  content/project.json
  content/...                    (definition files listed in project.json)
  assets/runtime/manifest.json
  assets/runtime/<asset_id>/...
```

## 3. Definitions

### 3.1 Class (`kind: "class"`)

A class holds shared stats, movement type, growth rates and usable weapon
types for a group of units.

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"class"` and a unique ID. |
| `name` | string | 1..32 printable ASCII characters. |
| `movement_type` | string | `foot`, `heavy`, `cavalry` or `flyer`. |
| `base_stats` | object | All 9 stat keys. `hp` and `movement` at least 1; other stats at least 0; at most 999. |
| `growths` | object | All 8 growth keys, each 0..100 (percent chance to gain +1 on level-up). |
| `weapon_types` | array | Non-empty, no duplicates. Weapon types this class can equip. |
| `sprite_asset` | string | Asset ID of type `spritesheet`. Default map sprite for the class. |
| `animations` | object | Optional. Keys may be `idle`, `move`, `attack`; values are animation definition IDs whose `asset` equals this class's `sprite_asset`. |

Example:

```json
{
  "kind": "class",
  "id": "wayfinder",
  "name": "Wayfinder",
  "movement_type": "foot",
  "base_stats": {
    "hp": 18, "strength": 6, "magic": 1, "skill": 7, "speed": 7,
    "luck": 3, "defense": 4, "resistance": 2, "movement": 5
  },
  "growths": {
    "hp": 70, "strength": 50, "magic": 20, "skill": 55,
    "speed": 55, "luck": 40, "defense": 35, "resistance": 30
  },
  "weapon_types": ["sabre"],
  "sprite_asset": "demo_hero",
  "animations": { "idle": "hero_idle" }
}
```

### 3.2 Unit (`kind: "unit"`)

A unit is a character or enemy type that can be placed on a map.

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"unit"` and a unique ID. |
| `name` | string | 1..32 printable ASCII characters. |
| `class` | string | ID of a class definition. |
| `team` | string | `player` or `enemy`. |
| `level` | integer | 1..20. |
| `experience` | integer | Starting XP, 0..99. |
| `stat_modifiers` | object | Optional. Any subset of the 9 stat keys with integer values -50..50, added to class base stats. Default `{}`. |
| `inventory` | array | 1..8 weapon or item IDs. Each entry starts with full uses. Duplicates create separate instances. |
| `equipment` | string or `null` | Equipped weapon ID. Must be a weapon, must occur exactly once in `inventory`, and its `weapon_type` must be in the class's `weapon_types`. `null` means unarmed. |
| `sprite_asset` | string | Optional. Spritesheet asset override; default is the class `sprite_asset`. When this override differs from the class sheet, the class `animations` mappings do not apply; the engine uses clips with the same role names on the override sheet (fallback in section 3.7). |
| `xp_reward` | integer | Optional, 1..255, default 30. XP given to a unit that defeats this unit. |

Resolved stats are `class.base_stats + stat_modifiers`. Resolved `hp` and
`movement` must be at least 1; other resolved stats must not be negative.
Starting `hp` equals resolved `hp` (maximum). Starting `experience` is copied
to current XP.

Example:

```json
{
  "kind": "unit",
  "id": "rin",
  "name": "Rin",
  "class": "wayfinder",
  "team": "player",
  "level": 1,
  "experience": 0,
  "stat_modifiers": { "hp": 2, "luck": 1 },
  "inventory": ["sunsteel_sabre", "field_tonic"],
  "equipment": "sunsteel_sabre"
}
```

With the Wayfinder class above, Rin has 20 max HP, 6 strength, 1 magic,
7 skill, 7 speed, 4 luck, 4 defense, 2 resistance and 5 movement.

### 3.3 Weapon (`kind: "weapon"`)

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"weapon"` and a unique ID. |
| `name` | string | 1..32 printable ASCII characters. |
| `weapon_type` | string | Weapon type ID. A class must list it to equip the weapon. |
| `damage_type` | string | `physical` (strength vs. defense) or `magic` (magic vs. resistance). |
| `might` | integer | 0..30. |
| `hit` | integer | 0..200 (hit chance before combat modifiers; final chance is clamped 0..100). |
| `critical` | integer | 0..100. |
| `min_range`, `max_range` | integer | 1..3 each, `min_range <= max_range`. Range is Manhattan tile distance. |
| `uses` | integer | 1..99. Durability of a fresh instance. |

Example:

```json
{
  "kind": "weapon",
  "id": "sunsteel_sabre",
  "name": "Sunsteel Sabre",
  "weapon_type": "sabre",
  "damage_type": "physical",
  "might": 5,
  "hit": 95,
  "critical": 5,
  "min_range": 1,
  "max_range": 1,
  "uses": 30
}
```

### 3.4 Item (`kind: "item"`)

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"item"` and a unique ID. |
| `name` | string | 1..32 printable ASCII characters. |
| `effect` | object | `{ "type": "heal_hp", "amount": 1..99 }`. This is the only effect type in version 1. |
| `uses` | integer | 1..99. Uses of a fresh instance. |

Using an item restores `min(amount, max_hp - hp)` to the user and spends one
use and the unit's action. Items cannot be equipped. An item instance with
0 uses is removed.

Example:

```json
{
  "kind": "item",
  "id": "field_tonic",
  "name": "Field Tonic",
  "effect": { "type": "heal_hp", "amount": 10 },
  "uses": 2
}
```

### 3.5 Terrain (`kind: "terrain"`)

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"terrain"` and a unique ID. |
| `name` | string | 1..32 printable ASCII characters. |
| `move_costs` | object | Exactly `foot`, `heavy`, `cavalry`, `flyer`. Each value is `null` (impassable for that movement type) or an integer cost 1..9 to enter the tile. |
| `defense_bonus` | integer | 0..10. Subtracted from an attacker's physical damage when the defender stands on this tile. |
| `resistance_bonus` | integer | 0..10. Subtracted from magic damage when the defender stands on this tile. |

There is no default cost. Every movement type is listed explicitly, so
mistakes such as a missing `cavalry` key are caught. Terrain cost is paid when
entering a tile; the starting tile costs nothing.

Example:

```json
{
  "kind": "terrain",
  "id": "forest",
  "name": "Forest",
  "move_costs": { "foot": 2, "heavy": 2, "cavalry": 3, "flyer": 1 },
  "defense_bonus": 1,
  "resistance_bonus": 0
}
```

### 3.6 Dialogue (`kind: "dialogue"`)

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"dialogue"` and a unique ID. |
| `lines` | array | 1..32 line objects, shown in order. |

Line object:

| Field | Type | Rule |
| --- | --- | --- |
| `speaker` | string | 1..24 printable ASCII characters. |
| `text` | string | 1..180 printable ASCII characters. Wrapped automatically by the dialogue box. |
| `portrait` | string | Optional asset ID of type `image`. |
| `side` | string | Optional. `left` or `right` when a portrait is present; `none` when no portrait is present. Omit when unsure. Default: a portrait appears on the left, no portrait means no portrait area. |

Dialogue is linear in version 1. After the last line the dialogue ends and
control returns to the caller (intro, victory or defeat flow).

Example:

```json
{
  "kind": "dialogue",
  "id": "watchtower_intro",
  "lines": [
    { "speaker": "Elder Mara", "text": "The Hollow Watch has gone dark. Raiders hold its signal fire." },
    { "speaker": "Rin", "text": "Then we climb the old stair and light it again.",
      "portrait": "portrait_rin", "side": "left" }
  ]
}
```

### 3.7 Animation (`kind: "animation"`)

An animation definition binds a named clip from a spritesheet asset to engine
playback, with optional overrides.

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"animation"` and a unique ID. |
| `asset` | string | Asset ID of type `spritesheet`. |
| `clip` | string | Name of an animation in that asset's metadata. |
| `fps` | integer | Optional, 1..30. Overrides the clip's `fps`. |
| `loop` | boolean | Optional. Overrides the clip's `loop`. |

Clip data (frame indices, default fps, default loop) lives in asset metadata
as specified in [03-asset-format.md](03-asset-format.md). Classes can map
animation roles to these definitions. If a role has no mapping, the engine
uses the asset clip with the same name (`idle`, `move`, `attack`); if that is
also missing for `move` or `attack`, it falls back to `idle`; if there is no
`idle`, it draws the first frame.

Example:

```json
{
  "kind": "animation",
  "id": "hero_idle",
  "asset": "demo_hero",
  "clip": "idle",
  "fps": 4,
  "loop": true
}
```

### 3.8 Map (`kind: "map"`)

A map definition describes the grid, ground tiles, unit placements, victory
and defeat conditions, and optional dialogue bindings.

| Field | Type | Rule |
| --- | --- | --- |
| `kind`, `id` | string | `"map"` and a unique ID. |
| `name` | string | 1..40 printable ASCII characters. |
| `tileset` | string | Asset ID of type `tileset`. |
| `tile_size` | integer | 8..64 pixels. Must equal the tileset frame width and height. |
| `width`, `height` | integer | 8..64 tiles each. |
| `legend` | object | Non-empty map from single printable non-space ASCII characters to `{ "terrain": terrain_id, "tile": tile_index }`. |
| `rows` | array | `height` strings, each exactly `width` characters long, each character present in `legend`. Row 0 is the top row. |
| `deployments` | array | Non-empty list of unit placements, section 3.8.1. |
| `objectives` | object | `{ "victory": {...}, "defeat": {...} }`, section 3.8.2. |
| `dialogue` | object | Optional. Keys `intro`, `victory`, `defeat`; each value is a dialogue ID. |

The cell `(x, y)` is `rows[y][x]`. Its terrain is `legend[char].terrain` and
its ground tile frame is `legend[char].tile` (0-based index into the tileset
frames). A legend character can share a terrain with another character and
point at a different tile, which is how path, rubble or decoration variants
are drawn without extra terrain definitions. Duplicate legend characters are
impossible because keys are unique.

`tile` must be a valid frame index. Animated tiles are not supported in
version 1. The map has one ground tile layer; units, range overlays, cursor
and effects are separate render layers.

#### 3.8.1 Deployments

Each deployment is:

| Field | Type | Rule |
| --- | --- | --- |
| `unit` | string | ID of a unit definition. The same unit definition may be deployed more than once (for example two generic raiders). |
| `x`, `y` | integer | Tile coordinates, inside the map. |
| `commander` | boolean | Optional, default `false`. Marks a commander for commander objectives. |

Validation rules:

- At least one player unit and one enemy unit must be deployed.
- No two deployments share a tile.
- Every deployment tile must be passable for that unit's movement type
  (`legend[char].terrain.move_costs[movement_type]` is not `null`).
- Runtime unit order is deployment order. This order is used for deterministic
  AI and tie-breaks.

#### 3.8.2 Objectives

Victory condition types:

| Type | Meaning |
| --- | --- |
| `defeat_all_enemies` | Battle ends in victory when no enemy units remain. |
| `defeat_enemy_commander` | Battle ends in victory when every enemy deployment with `commander: true` is defeated. Requires at least one enemy commander. |

Defeat condition types:

| Type | Meaning |
| --- | --- |
| `all_players_defeated` | Battle ends in defeat when no player units remain. |
| `player_commander_defeated` | Battle ends in defeat when any player deployment with `commander: true` is defeated. Requires at least one player commander. |

Objective check order and exact timing are in
[06-gameplay-rules.md](06-gameplay-rules.md).

#### 3.8.3 Map example

Abbreviated from
[docs/examples/content/maps/old_watchtower.json](examples/content/maps/old_watchtower.json):

```json
{
  "kind": "map",
  "id": "old_watchtower",
  "name": "The Old Watchtower",
  "tileset": "demo_ruins",
  "tile_size": 16,
  "width": 24,
  "height": 16,
  "legend": {
    ".": { "terrain": "plain", "tile": 0 },
    "p": { "terrain": "plain", "tile": 5 },
    "f": { "terrain": "forest", "tile": 1 },
    "h": { "terrain": "hill", "tile": 2 },
    "~": { "terrain": "water", "tile": 3 },
    "#": { "terrain": "wall", "tile": 4 }
  },
  "rows": [
    "########################",
    "#....ff....hh....ff....#",
    "#...ff.....pp.....hh...#"
  ],
  "deployments": [
    { "unit": "rin", "x": 4, "y": 12, "commander": true },
    { "unit": "toma", "x": 4, "y": 13 },
    { "unit": "hollow_raider", "x": 13, "y": 4 },
    { "unit": "hollow_raider", "x": 17, "y": 5 },
    { "unit": "tower_archer", "x": 21, "y": 8 }
  ],
  "objectives": {
    "victory": { "type": "defeat_all_enemies" },
    "defeat": { "type": "all_players_defeated" }
  },
  "dialogue": {
    "intro": "watchtower_intro",
    "victory": "watchtower_victory",
    "defeat": "watchtower_defeat"
  }
}
```

The example above trims `rows` for readability; the real file has all 16
rows.

## 4. Validation and errors

Validation has two levels:

1. **Syntax and structure:** valid JSON, known fields, required fields, correct
   value types and ranges, valid IDs.
2. **References and rules:** referenced definitions exist and have the right
   kind; assets exist in the manifest and have the right type; equipment is in
   the inventory and usable by the class; map geometry matches width/height;
   legend tiles exist and match tile size; deployments are inside the map, on
   unique and passable tiles; objectives have the required commanders;
   dialogue lines, animation clips and class animation bindings resolve.

Every error is reported as:

```text
<file>: <field path>: <message>
```

Examples:

```text
content/units/rin.json: equipment: class 'wayfinder' cannot use weapon type 'bow'
content/maps/old_watchtower.json: rows[4]: must have width (24) characters, found 23
content/maps/old_watchtower.json: deployments[2]: unit 'hollow_raider' cannot stand on impassable terrain 'wall' (movement type 'foot')
```

The runtime content loader collects up to 32 errors, prints all of them to the
log, and shows up to 12 on an error screen. It never starts a battle with
invalid content. Missing or wrong-sized asset files are load errors (see the
asset format). Bad save files are rejected before they touch battle state.

`tools/scripts/validate_examples.py` checks the same structural and reference
rules for the specification examples in `docs/examples/`. It does not check
for binary texture files because those examples contain metadata only.

## 5. Supported rule set and adding content

Version 1 supports the kinds and enum values listed in this document:

- classes, units, weapons, items, terrain, maps, dialogue, animation;
- movement types `foot`, `heavy`, `cavalry`, `flyer`;
- damage types `physical`, `magic`;
- item effect `heal_hp`;
- objectives in section 3.8.2;
- linear dialogue.

New values inside these sets (a new terrain ID, weapon type, class, unit,
map, item, animation, dialogue) need only JSON and converted art. A new rule
type (for example a weapon that poisons, a "seize tile" objective or a new
item effect) needs engine code and a format version update. The validator
rejects unknown enum values so this boundary stays clear.

Adding a character without engine changes:

1. Convert the character spritesheet (and portrait, if used) with the asset
   converter. Note the asset IDs.
2. Add a class definition if no existing class fits. Set `sprite_asset`.
3. Add a unit definition with class, team, stats modifier, inventory and
   equipment. Add a weapon or item definition if needed.
4. If the unit uses a custom animation, add an animation definition and map
   it under the class `animations` object.
5. Add the new definition files to `content/project.json` `definitions`.
6. Place the unit in a map's `deployments` at a free, passable tile.
7. Run the validator and the game. No engine source file changes.

The complete, validator-checked example project lives in
[docs/examples/](examples/). It uses the same layout as a real project:
`content/project.json`, definitions under `content/<kind>/`, and
`assets/runtime/`.
