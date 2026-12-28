# Milestone 2 verification index

Runtime: **PPSSPPHeadless v2.0.2**, appended config `psp1000.ini` with
`[SystemParam]` / `PSPModel = 0`, EBOOT at
`ms0:/PSP/GAME/TACTICA/EBOOT.PBP`. No physical PSP-1000 was available.
Build: version `0.3.0-m2`, `make check` and `make psp` pass.

Report: [docs/10-milestone-2.md](../../10-milestone-2.md)

## Screenshots

All captures are 480x272 PNGs produced by PPSSPPHeadless `--screenshot-at`.

### Victory playthrough (seed `0x02F6E2B1`, turns 1-6)

| File | Scenario |
| --- | --- |
| [00_select_move_overlay.png](screenshots/00_select_move_overlay.png) | Rin selected in FREE -> MOVE_SELECT: blue move range, red threat tiles, terrain card. |
| [01_path_dots.png](screenshots/01_path_dots.png) | Path dots to hovered destination (5,8). |
| [02_action_menu.png](screenshots/02_action_menu.png) | ACTION_MENU after moving: Attack and Item disabled, Wait highlighted. |
| [03_enemy_phase_banner.png](screenshots/03_enemy_phase_banner.png) | `ENEMY PHASE` banner, turn 1. |
| [04_enemy_move.png](screenshots/04_enemy_move.png) | Enemy tiled movement in progress. |
| [05_player_phase_banner.png](screenshots/05_player_phase_banner.png) | `PLAYER PHASE` banner, turn 2. |
| [06_enemy_attack.png](screenshots/06_enemy_attack.png) | Raider attacks Rin: flash and floating `-10`; counter follows after 500 ms. |
| [07_item_list.png](screenshots/07_item_list.png) | ITEM_LIST: Field Tonic x2, description and uses left. |
| [08_forecast_attack.png](screenshots/08_forecast_attack.png) | `FORECAST` layout in TARGET_SELECT: Toma vs Hollow Raider, columns and counter note. |
| [09_attack_defeats_raider.png](screenshots/09_attack_defeats_raider.png) | Hit 13 defeats the Raider; unit removed, XP awarded. |
| [10_forecast_rin_vs_raider.png](screenshots/10_forecast_rin_vs_raider.png) | Forecast: Rin vs Raider (8/100/7, counter 10/65/0). |
| [11_attack_primary_hit.png](screenshots/11_attack_primary_hit.png) | Primary hit `-8` shown first (counter is delayed). |
| [12_attack_toma_vs_archer.png](screenshots/12_attack_toma_vs_archer.png) | Toma hits the Tower Archer for 13. |
| [13_archer_attack.png](screenshots/13_archer_attack.png) | Archer attacks Rin for 5 on the enemy phase. |
| [14_forecast_killing_blow.png](screenshots/14_forecast_killing_blow.png) | Forecast with `KILLS` and no counter (bow range 2). |
| [15_killing_blow.png](screenshots/15_killing_blow.png) | Killing blow defeats the last enemy. |
| [16_victory_result.png](screenshots/16_victory_result.png) | `VICTORY` result overlay, map name, Turn 6. |
| [17_new_battle_restart.png](screenshots/17_new_battle_restart.png) | Cross on the result starts a new battle, same seed, Turn 1. |

### Defeat playthrough (pass every turn)

| File | Scenario |
| --- | --- |
| [20_defeat_turn1_select.png](screenshots/20_defeat_turn1_select.png) | Turn 1 selection for the pass-only run. |
| [21_defeat_raider_attack_turn4.png](screenshots/21_defeat_raider_attack_turn4.png) | Turn 4: a Raider attacks Rin for 10; Rin counters for 8. |
| [22_defeat_enemy_attack_turn6.png](screenshots/22_defeat_enemy_attack_turn6.png) | Turn 6: a Raider attacks Toma for 7; Toma counters for 13 and defeats it. |
| [23_defeat_toma_last_stand_turn10.png](screenshots/23_defeat_toma_last_stand_turn10.png) | Turn 10: Toma alone at low HP against the Tower Archer; move range shown. |
| [24_defeat_result.png](screenshots/24_defeat_result.png) | `DEFEAT` result overlay, Turn 11. |

### Misc and review checks (danger overlay, cancel, refusals, map menu)

| File | Scenario |
| --- | --- |
| [30_danger_overlay_on.png](screenshots/30_danger_overlay_on.png) | Triangle in FREE: orange danger range of all living enemies. |
| [31_danger_overlay_off.png](screenshots/31_danger_overlay_off.png) | Second Triangle press hides the danger range. |
| [32_cancel_command_returns_move_select.png](screenshots/32_cancel_command_returns_move_select.png) | Action-menu Cancel returns Rin to (4,12) in MOVE_SELECT. |
| [33_refused_not_destination.png](screenshots/33_refused_not_destination.png) | Cross on Ruin Wall (4,15): `Cannot stop on that tile.` |
| [34_acted_unit_greyed.png](screenshots/34_acted_unit_greyed.png) | Rin after Wait at (4,8): greyed sprite, panel `ACTED`. |
| [35_map_menu.png](screenshots/35_map_menu.png) | Map menu: Resume, End Turn. |
| [36_archer_right_edge.png](screenshots/36_archer_right_edge.png) | Review check: free cursor moved to the Tower Archer at (21,8); camera at (32,0) and the archer sprite draws at the right edge of the map viewport. |

## Logs

| File | Contents |
| --- | --- |
| [logs/build_host.txt](logs/build_host.txt) | `make check` output: 9 host tests and the examples validator. |
| [logs/build_psp.txt](logs/build_psp.txt) | PSP link/package tail, output sizes and `psp-size`. |
| [logs/boot_ppsspp.txt](logs/boot_ppsspp.txt) | Boot log: memory, arenas, assets, VRAM, battle creation, layout. |
| [logs/runtime_victory.txt](logs/runtime_victory.txt) | Full victory playthrough: UI, move, combat, AI, phases, item, victory, restart. |
| [logs/runtime_defeat.txt](logs/runtime_defeat.txt) | Pass-only playthrough to defeat on turn 11. |
| [logs/runtime_misc.txt](logs/runtime_misc.txt) | Danger overlay, cancel paths, refusals, acted unit, map menu. |
| [logs/runtime_edge_view.txt](logs/runtime_edge_view.txt) | Cursor moved to (21,8) for the right-edge sprite capture. |
| [logs/runtime_perf.txt](logs/runtime_perf.txt) | 12-second real-time run: `[perf]` windows and frame stats. |
| [logs/plan_victory.txt](logs/plan_victory.txt) | Host-planned timeline (decisions, expected events, key and capture times) for the victory run. |
| [logs/plan_defeat.txt](logs/plan_defeat.txt) | Host-planned timeline for the defeat run. |

## Scripts

| File | Purpose |
| --- | --- |
| [scripts/plan_simulator.c](scripts/plan_simulator.c) | Host planner: same map, definitions and seed as the demo; drives player units with a fixed policy and the real enemy AI; prints `KEY`/`SHOT` timelines. Build against `build/host/libtactica_core.a` with `-Iengine/include`. |
| [scripts/gen_playthrough_scripts.py](scripts/gen_playthrough_scripts.py) | Converts planner output into PPSSPPHeadless `--press` / `--screenshot-at` commands. |
| [scripts/m2_victory.sh](scripts/m2_victory.sh) | Victory playthrough (44.5 s emulated + result Cross restart). |
| [scripts/m2_defeat.sh](scripts/m2_defeat.sh) | Defeat playthrough (58.8 s emulated). |
| [scripts/m2_misc.sh](scripts/m2_misc.sh) | Danger overlay, cancel, refusal, acted and map-menu checks (12.3 s emulated). |
| [scripts/m2_edge_view.sh](scripts/m2_edge_view.sh) | Right-edge sprite check: 17 Right and 4 Up presses move the free cursor to (21,8) (4.5 s emulated). |

The scripts use the M1 emulator harness paths: PPSSPP extracted under
`/tmp/ppsspp-test`, memstick at `/tmp/ppsspp-test/run/ms`, config at
`/tmp/ppsspp-test/psp1000.ini`, captures written to
`/tmp/ppsspp-test/run/m2shots/`.
