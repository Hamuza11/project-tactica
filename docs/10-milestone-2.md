# Milestone 2: Tactical Systems

Date: 2026-12-28
Version: `0.3.0-m2`
Target: PSP-1000 baseline (32 MB main RAM, 2 MB VRAM, no `PSP_LARGE_MEMORY`)

**Runtime status:** verified in **PPSSPPHeadless v2.0.2** with an appended
PSP-1000 configuration (`[SystemParam]` / `PSPModel = 0`). No physical
PSP-1000 was available for this milestone. Nothing in this report is a claim
about real PSP-1000 hardware.

![Forecast layout during target selection](verification/m2/screenshots/08_forecast_attack.png)

## 1. Deliverables

| Deliverable | Where |
| --- | --- |
| Playable battle EBOOT | `build/psp/EBOOT.PBP` (rebuilt by `make psp`) |
| Grid, terrain, camera, Dijkstra reach, paths, range helpers | `engine/include/tactica/map.h`, `engine/src/map/map.c` |
| Unit records, stats, inventory, equipment, durability | `engine/include/tactica/units.h`, `engine/src/units/units.c` |
| Battle state, phases, actions, objectives, snapshot | `engine/include/tactica/battle.h`, `engine/src/battle/battle.c` |
| Combat preview, resolution, events, XP, level-up | `engine/include/tactica/combat.h`, `engine/src/combat/combat.c` |
| Enemy AI | `engine/include/tactica/ai.h`, `engine/src/ai/ai.c` |
| UI flow helpers and `FORECAST` layout | `engine/include/tactica/ui.h`, `engine/src/ui/ui.c`, `engine/src/layout/layout.c` |
| Demo battle app (M2 flow, overlays, effects, panels) | `game/src/demo_app.c` |
| Host tests | `tests/host/m2_fixture.h`, `test_map.c`, `test_combat.c`, `test_battle.c`, `test_ai.c`, `test_ui.c` |
| Verification captures, logs, scripts | `docs/verification/m2/` |

## 2. What was built

### 2.1 Rules and engine modules (host-testable, no PSPSDK types)

| Module | Responsibility |
| --- | --- |
| `map` | Grid view, pixel camera follow/clamp, Dijkstra reach set with terrain costs and blocking rules, path reconstruction, attack-range and attack-tile helpers, terrain distance field. |
| `units` | Runtime unit records, resolved stats, inventory instances (weapons and items), remaining uses, equipment index, weapon compatibility. |
| `battle` | Fixed battle state (64x64 tiles, 32 units), init from map definitions, reach overlay cache (`MOVE`, `DEST`, `THREAT` flags), move/stay, cancel move, wait, usable items, item use, valid targets, end/start phase, next enemy, objective checks (defeat before victory), snapshot save/restore validation. |
| `combat` | Strike preview at the current tile or at a candidate destination (no state or RNG change), deterministic resolution: hit and critical rolls, damage, counterattack, weapon breaking, defeat removal, XP and level-up events, counters and kills in the preview. |
| `ai` | Attack candidate scoring with target, move-cost and tile tie-breaks; no-attack movement by terrain distance field with defense, cost and tile tie-breaks; one action per enemy per phase. |
| `ui` | Mode enum, command enable rules, first enabled command, command stepping that skips disabled rows, item row mapping, map-menu stepping, labels. |
| `layout` | `FIELD` (320x240 map, 320x32 context, 160x272 panel) and `FORECAST` (288x240 map, 288x32 context, 192x272 panel). |

All formulas, event order, RNG draw order, AI scoring and tie-breaks follow
[docs/06-gameplay-rules.md](06-gameplay-rules.md). RNG is the xorshift32
generator in `combat/combat.c`; state lives in `tac_battle.rng`.

### 2.2 Demo battle flow

The demo embeds the same original data as `docs/examples` (Old Watchtower
24x16 map, 5 terrain types, Rin/Toma, two Hollow Raiders, one Tower Archer,
sabre/maul/shortbow, Field Tonic) and starts with seed `0x02F6E2B1`:

- **FREE:** free cursor, hover unit card or terrain card, Cross selects a
  ready player unit, refused on enemies/empty tiles/acted units. Triangle
  toggles the orange danger range overlay. Start opens the map menu.
- **MOVE_SELECT:** blue reach overlay and red threat overlay, path dots to
  the hovered destination, destination terrain card, Cross confirms only
  reachable destinations (stay is valid), Circle cancels.
- **ACTION_MENU:** Attack, Item, Wait, Cancel with disabled-row styling.
  Cancel or the Cancel command returns the unit to its start tile and
  reopens MOVE_SELECT there.
- **TARGET_SELECT:** `FORECAST` layout, cursor jumps to the first valid
  target, valid targets pulse, side panel shows attacker/defender columns
  (HP, DMG, HIT, CRIT, KILLS, counter note, weapons and uses). Cross resolves.
- **ITEM_LIST:** usable items in inventory order with uses and description;
  Cross uses the item, heals, marks the unit acted and returns to FREE.
- **Map menu:** Resume and End Turn. End Turn ends the player phase at once.
- **Enemy phase:** `ENEMY PHASE` banner, tiled movement tween per enemy
  (`70 ms` per step), attack effects, then `PLAYER PHASE` banner after the
  acted flags reset.
- **Effects:** hit flash, floating damage/miss/heal/level/broken text, and a
  `500 ms` gap before counter-strike effects so primary and counter numbers
  do not stack on adjacent tiles.
- **Result:** `VICTORY` or `DEFEAT` overlay with map name and turn count;
  Cross starts a new battle with the same seed.
- **Acted units** draw greyed and refuse selection.

Milestone 2 keeps `DEMO_SEED` fixed (no save system yet). Save/load, title
screen, intro/victory/defeat dialogue and Quit to Title remain Milestone 5
scope. `Save` and `Quit to Title` are absent from the map menu until then.

### 2.3 Input

Triangle was added as a logical action: `TAC_PAD_DANGER` (`0x80`) and
`TAC_ACTION_DANGER`, mapped to `PSP_CTRL_TRIANGLE` in `psp_input.c`. D-pad
and analog movement, Cross, Circle, Start and edge/repeat behavior are
unchanged from Milestone 1.

### 2.4 Structure changes

- `engine/src/map/camera.c` was removed; camera functions now live in
  `engine/src/map/map.c` with the grid and reach code.
- The M1 `battlefield` module and its tests are unchanged; the M2 demo uses
  `battle` instead.
- Version is `0.3.0-m2`.

### 2.5 Review pass

A review after the first Milestone 2 build found and fixed these points:

- Unit sprite culling in `game/src/demo_app.c` now tests the layout viewport
  (0..map.w, 0..map.h). The old check subtracted the camera twice and ignored
  it in effect, so units were dropped once they reached column 19 in the
  `FORECAST` layout or column 21 in the `FIELD` layout, even while their
  sprite was on screen. The Tower Archer at (21,8) now draws when the camera
  scrolls to it.
- Unit definitions with starting XP above 99 or an unknown team are rejected
  at battle init. A movement stat above 255 clamps to 255 for reach instead
  of wrapping through the 8-bit movement budget. Reach refresh, XP grants
  and snapshot restores reject a battle with no definitions. The snapshot
  record check lost two unused parameters.
- `tac_ui_step_command` starts an invalid row just before the first candidate
  in the step direction and returns the original row unchanged when no
  command is enabled.
- Demo drawing lost dead branches (`&& 0`, two identical context calls),
  an unused string buffer and an unused `forecast_layout` field. The phase
  banner color now comes from the battle phase. Cancel in target selection
  returns the cursor and camera to the acting unit.
- Cursor repeat timing in [06-gameplay-rules.md](06-gameplay-rules.md) now
  matches the implemented and tested values (250 ms delay, 90 ms interval).
- Host tests gained cases for the new checks in `test_battle.c`,
  `test_combat.c` and `test_ui.c`. The playthrough plans, all 29 earlier
  captures (byte-identical) and the logs were regenerated on the reviewed
  build; one capture and script were added for the right-edge sprite.

## 3. Build results

| Check | Result |
| --- | --- |
| `make check` | Passed: `version test ok: 0.3.0-m2`, `memory test ok`, `input test ok`, `battlefield test ok`, `map test ok`, `combat test ok`, `battle test ok (battle state 83944 B, cap 524288 B)`, `ai test ok`, `ui test ok`; examples validator OK (6 assets, 22 definitions, 1 animation binding). |
| `make psp` (PSPDEV v20261203, `psp-gcc` 15.2.0) | Passed with `-Wall -Wextra -Werror`; no warnings. |
| Output sizes | `build/psp/EBOOT.PBP` 247,276 B; `tactica.elf` 1,182,376 B. |
| `psp-size tactica.elf` | text 242,420 B, data 2,816 B, bss 29,784 B, dec 275,020 B (268.6 KiB; cap 1,536 KiB). |

Build logs: `docs/verification/m2/logs/build_host.txt` and
`build_psp.txt`.

### 3.1 Host test coverage added in Milestone 2

| Test | Covers |
| --- | --- |
| `test_map.c` | Dijkstra reach on mixed terrain costs, water/wall blocking, ally pass-through but no stop, enemy blocking, equal-cost and insertion-order ties, path reconstruction, attack range, attack tiles, distance field, camera follow/clamp. |
| `test_combat.c` | Worked example numbers from rules section 4.6 (Rin vs Raider on forest: 7/100/7, counter 10/65/0), clamps, counter eligibility, weapon durability and breaking, defeat removal, XP and level-up with fixed seeds, crit/miss draws, 64x64 map combat. |
| `test_battle.c` | Init validation, stat resolution, overlay flags and cache invalidation, move/stay/cancel/wait, item rules and disabled cases, objectives and defeat-first order, phase transitions, snapshot round trip, CRC/truncated/content-mismatch rejection, 64x64 map with 32 units inside a 512 KiB arena buffer. |
| `test_ai.c` | Attack scoring, kill bonus, counter penalty, all three tie-breaks, useless-attack fallback, distance-field movement with terrain costs, blocked maps, boxed-in wait, enemy phase order, defeat stops the phase, planning does not touch RNG or unit records. |
| `test_ui.c` | Command enable rules, first enabled command, stepping skips disabled rows and wraps, item row mapping, map-menu stepping and labels. |

## 4. Memory verification

Measured in PPSSPPHeadless v2.0.2 from the boot/runtime logs
(`docs/verification/m2/logs/boot_ppsspp.txt`, `runtime_victory.txt`).

### 4.1 Main RAM

| Item | Measured | Budget / note |
| --- | ---: | --- |
| PSP-1000 user partition | 24,576 KiB | 24 MiB |
| Kernel free after load (`total_free`) | 4,348 KiB (4,452,352 B) | Reserve outside the newlib heap |
| Max free block (`max_free`) | 4,096 KiB (4,194,304 B) | 4,096 KiB threshold reserve, not allocated |
| Program image (`psp-size` dec) | 268.6 KiB (275,020 B) | Cap 1,536 KiB |
| Fixed arenas reserved | 6,400 KiB (6,553,600 B) | All 8 arenas carved at boot |
| Newlib sbrk region after arenas | 6,560,768 B, 5,400 B free | 6,553,600 B arenas plus 7,168 B bookkeeping |
| Battle arena during battle | **83,940 B** used (`tac_battle` on PSP) | Cap 524,288 B (16.0 % used; 440,348 B free) |
| Display list arena | 131,072 B / 131,072 B | Static frame command list |
| Other arenas (content, metadata, staging, audio, ui_save, scene_spare) | 0 B used | Reserved for later milestones |

`tac_battle` is 83,940 B on the PSP build and 83,944 B on the x86_64 host
test (pointer padding). The 64x64 map with 32 units and a full 512 KiB arena
is exercised by `test_battle.c`. Normal play performs no heap allocation:
arenas are carved once at boot and the battle state is placed in the battle
arena by `tac_battle_create`.

### 4.2 VRAM

| Item | Used | Capacity |
| --- | ---: | ---: |
| Framebuffers (2 x 5650, stride 512) | 544 KiB (557,056 B) | 544 KiB |
| Pinned textures | 4,352 B | 131,072 B |
| Pinned CLUT | 128 B | 8,192 B |
| Scene textures | 18,432 B | 1,048,576 B |
| Scene CLUT | 1,024 B | 57,344 B |
| **Total** | **567 KiB** of 2,048 KiB | 1,481 KiB unallocated, including the 288 KiB reserved margin |

VRAM use is unchanged from Milestone 1: Milestone 2 adds no textures.

## 5. Runtime verification (PPSSPPHeadless v2.0.2, PSP-1000 config)

The EBOOT was copied to a PPSSPP memstick at
`ms0:/PSP/GAME/TACTICA/EBOOT.PBP` and run with
`--appendconfig=psp1000.ini` (`[SystemParam]` / `PSPModel = 0`). Inputs were
injected with `--press=SECONDS:MASK:DURATION` (Cross `0x4000`, Circle
`0x2000`, Triangle `0x1000`, Start `0x8`, D-pad masks) and frames captured
with `--screenshot-at=SECONDS:FILE`. The debug log confirms
`Loaded appended config .../psp1000.ini`.

The long playthroughs were planned on the host: `scripts/plan_simulator.c`
links the engine library and uses the same map, definitions and seed as the
demo. It drives the player units with a deterministic policy (attack when a
useful target is reachable, otherwise move by distance field; use a tonic
when missing at least 4 HP; pass every turn in defeat mode) and the real
enemy AI, then emits timestamped key presses and captures
(`scripts/gen_playthrough_scripts.py`). The emulator logs matched the
planned events, HP values, kills and results line for line; the plans are
saved as `logs/plan_victory.txt` and `logs/plan_defeat.txt`.

| # | Scenario | Observed result | Evidence |
| --- | --- | --- | --- |
| 1 | Boot, no input | `0.3.0-m2`; 7 placeholder textures; battle created seed `0x02F6E2B1`, map 24x16, 5 units, turn 1 player phase; battle arena used 83,940 B of 524,288 B. | `logs/boot_ppsspp.txt` |
| 2 | Select Rin (Cross) | `[ui] select unit=0 name=Rin at=4,12`; blue move range, red threat tiles, terrain card, legend. | `00_select_move_overlay.png`, `logs/runtime_victory.txt` |
| 3 | Hover destination | Path dots drawn from (4,12) to (5,8); Cross moves: `[battle] move unit=0 name=Rin from=4,12 to=5,8 cost=5 steps=5`; action menu opens with Attack/Item disabled, Wait highlighted. | `01_path_dots.png`, `02_action_menu.png` |
| 4 | Toma acts, End Turn | `[battle] move unit=1 name=Toma from=3,13 to=5,11 cost=4 steps=4`, wait; Start menu, Down highlights End Turn, `[ui] command=end-turn`; `ENEMY PHASE` banner; 3 enemy actions; `PLAYER PHASE TURN 2` banner. | `03_enemy_phase_banner.png`, `04_enemy_move.png`, `05_player_phase_banner.png` |
| 5 | Enemy attack with counter (turn 2) | Raider moves to (7,4), hits Rin for 10; Rin counters for 8. Floating `-10` shows first, counter `-8` follows after the 500 ms gap; HP 10/20 and Raider 9/17 on the next turn. | `06_enemy_attack.png`, `logs/runtime_victory.txt` |
| 6 | Item list and tonic (turn 3) | Rin stays, `[ui] highlight command=Item`, `[ui] command=item item-list count=1`; Cross on Field Tonic: `[battle] item unit=0 item=field_tonic healed=10 hp=20`; item uses 2 -> 1. | `07_item_list.png` |
| 7 | Forecast and attack (turn 3) | Toma moves to (7,5); Attack opens `FORECAST` layout with Toma vs Hollow Raider: HP 25/25 vs 9/17, DMG 13/7, HIT 75/73, CRIT 1/0, KILLS, counter note; Cross: hit 13, Raider defeated, removed from the map, Toma XP 30. | `08_forecast_attack.png`, `09_attack_defeats_raider.png` |
| 8 | Rin vs Raider with counter (turn 4) | Forecast 8/100/7 primary, counter 10/65/0; resolution: Rin hits 8 (Raider 1 HP), Raider counters 10 (Rin 10 HP); Toma then kills the Raider. | `10_forecast_rin_vs_raider.png`, `11_attack_primary_hit.png` |
| 9 | Toma attacks the Archer (turn 5) | Toma moves to (8,4), forecast vs Tower Archer: DMG 13, no counter (bow range 2, adjacent); hit to 3 HP. Archer on its phase moves to (7,3) and hits Rin for 5 (HP 15/20). | `12_attack_toma_vs_archer.png`, `13_archer_attack.png` |
| 10 | Killing blow and victory (turn 6) | Rin moves to (6,3), forecast shows KILLS with no counter; hit 8 defeats the Archer; `[battle] result=victory turn=6`; result overlay `VICTORY`, map name, Turn 6. | `14_forecast_killing_blow.png`, `15_killing_blow.png`, `16_victory_result.png` |
| 11 | Result overlay Cross | `[ui] new battle`; `[battle] created seed=0x02F6E2B1 ... turn=1 phase=player result=ongoing units=5`; fresh battle, Rin full HP at (4,12). | `17_new_battle_restart.png` |
| 12 | Full battle to defeat | Both units pass every turn; AI kills Rin and then Toma. `[battle] result=defeat turn=11`; result overlay `DEFEAT`, map name, Turn 11. 22 enemy actions in total. | `20_defeat_turn1_select.png` .. `24_defeat_result.png`, `logs/runtime_defeat.txt` |
| 13 | Danger overlay (Triangle) | `[ui] danger overlay on` / `off`; orange tiles on enemy attack ranges, panel `Danger range ON`; toggles off cleanly. | `30_danger_overlay_on.png`, `31_danger_overlay_off.png` |
| 14 | Cancel paths | Action-menu Cancel and Cancel command: `[battle] cancel-move unit=0 name=Rin back=4,12`, returns to MOVE_SELECT at the start tile; Circle in MOVE_SELECT: `[ui] cancel move-select unit=0`. | `32_cancel_command_returns_move_select.png`, `logs/runtime_misc.txt` |
| 15 | Refusals | Cursor on wall (4,15): `[ui] refused dest=4,15 reason=not-destination`; acted Rin: `[ui] refused unit=0 name=Rin reason=acted`; empty tile: `[ui] refused at=7,12 reason=no-unit`. | `33_refused_not_destination.png`, `34_acted_unit_greyed.png` |
| 16 | Move, Wait, acted state | Move (4,12) -> (4,8) cost 5 over the hill tile, Wait: `[battle] wait unit=0 name=Rin at=4,8`; sprite greyed, panel `ACTED`. | `34_acted_unit_greyed.png` |
| 17 | Map menu | Start opens menu (`Resume`, `End Turn`); Circle resumes; text fits the 160 px panel. | `35_map_menu.png` |
| 18 | Right-edge sprite | Free cursor moved from (4,12) to the Tower Archer at (21,8): camera at (32,0), panel shows the archer card, and the archer sprite draws at the right edge of the 320 px map viewport. | `36_archer_right_edge.png`, `logs/runtime_edge_view.txt` |

Runtime screenshots were inspected visually. All 30 kept captures are listed
in [docs/verification/m2/INDEX.md](verification/m2/INDEX.md). The 29 captures
from the first pass were regenerated byte-identical on the reviewed build.

### 5.1 Frame time and pacing

A 12-second emulated run with `--realtime --frame-stats` injected 22 timed
inputs (unit selection, held cursor movement, cancel, danger on/off and the
map menu) to exercise the busy overlays. PPSSPPHeadless reported:

| Metric | 5 s window 1 (overlays/menus) | 5 s window 2 (overlays/refusals) |
| --- | ---: | ---: |
| Frames | 300 | 300 |
| Frames per second | 59.9 | 59.9 |
| Logic | 6 us | 6 us |
| Render (display-list build) | 611 us | 360 us |
| GPU flush/build | 20 us | 20 us |
| Swap / vblank wait | 16,035 us | 16,289 us |
| CPU frame total | 637 us | 386 us |
| Dropped vblanks | 0 | 0 |
| Window wall time | 5,004,451 us | 5,004,962 us |

End-of-run frame stats: 722 flips in 12.0 emulated seconds (wall 12.054 s),
16.70 ms per flip, 660 framebuffer switches (PPSSPP per-second flip counts:
63 60 59 60 60 60 60 60 60 60 60). Full output:
`docs/verification/m2/logs/runtime_perf.txt`.

These timings come from PPSSPP on the Linux host CPU. They show that the
emulated target holds 60 fps with no dropped vblanks in this scene, but they
are **not** PSP-1000 hardware timings. A real PSP-1000 profile measurement is
still required (Milestone 6). Enemy phase animations were run without
`--realtime` in the playthrough scripts, so their wall-clock pacing on
PSP-1000 hardware is not measured here.

## 6. Not verified

- Real PSP-1000 hardware: not available. No claim is made about hardware-only
  behavior, Memory Stick I/O, or GE timing on the PSP-1000's clock.
- Analog nub input in the emulator: mapping, deadzone and dominant-axis
  snapping are covered by `test_input.c`; runtime scripts used the D-pad.
- Critical hits, level-ups, weapon breaking, item depletion and the
  enemy-commander / player-commander objective variants: covered by host
  tests only; the emulator battle produced hits, a miss, counters, two
  defeated enemies, item heals and both results, but no crit, level-up or
  broken weapon.
- Save and load, title screen, intro/victory/defeat dialogue, and Quit to
  Title: Milestone 5 scope; not present in this build.
- Converter output: placeholder art is still embedded in the EBOOT until
  Milestone 3.
- Text widths were checked for the strings in this demo; other content names
  and messages are not exhaustively checked in the emulator.

## 7. Reproduce

```sh
make check
export PSPDEV=/path/to/pspdev
export PATH="$PSPDEV/bin:$PATH"
make psp
# copy build/psp/EBOOT.PBP to ms0:/PSP/GAME/TACTICA/EBOOT.PBP
# start PPSSPPHeadless v2.0.2 with --appendconfig=psp1000.ini, where
# psp1000.ini contains:
#   [SystemParam]
#   PSPModel = 0
```

Controls in the battle:

| Input | Action |
| --- | --- |
| D-pad / analog nub | Move the cursor or menu highlight |
| Cross | Confirm: select unit, confirm destination, confirm command, use item, attack, advance result |
| Circle | Cancel/back: cancel selection, undo move, close item list/target select, close map menu |
| Triangle (FREE) | Toggle the danger range overlay |
| Start (FREE) | Open the map menu (Resume, End Turn) |

The captures can be regenerated with the scripts in
`docs/verification/m2/scripts/` (paths assume the `/tmp/ppsspp-test`
emulator harness used for M1):
`plan_simulator.c` compiled against `build/host/libtactica_core.a` produces
`plan.txt` / `plan_defeat.txt`; `gen_playthrough_scripts.py` turns them into
`m2_victory.sh` and `m2_defeat.sh`; `m2_misc.sh` is the hand-timed script
for the danger overlay, cancel and refusal checks; `m2_edge_view.sh` moves
the free cursor to the Tower Archer at (21,8) for the right-edge capture.
