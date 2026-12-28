#!/usr/bin/env python3
"""Build PPSSPPHeadless verification scripts from the host planning output."""
import os


def load(plan_path):
    keys = []
    shots = {}
    for line in open(plan_path):
        p = line.split()
        if not p:
            continue
        if p[0] == "KEY":
            keys.append((float(p[1]), p[2]))
        elif p[0] == "SHOT":
            shots[p[2]] = float(p[1])
    return keys, shots


def write_script(out_path, log_name, plan_path, wanted, extra_keys=(), extra_shots=(),
                 timeout_emulated=60, real_timeout=240, prefix="x"):
    keys, shots = load(plan_path)
    shots_dir = "/tmp/ppsspp-test/run/m2shots"
    all_keys = sorted(keys + list(extra_keys))
    shot_items = []
    for name in wanted:
        if name not in shots:
            raise SystemExit(f"missing shot {name} in {plan_path}")
        shot_items.append((shots[name], f"m2_{prefix}_{name}.png"))
    for t, name in extra_shots:
        shot_items.append((t, f"m2_{prefix}_{name}.png"))
    shot_items.sort()
    press = ",".join(f"{t:.2f}:{m}:0.05" for t, m in all_keys)
    caps = ",".join(f"{t:.2f}:{shots_dir}/{fn}" for t, fn in shot_items)
    body = f"""#!/bin/bash
cd /tmp/ppsspp-test
mkdir -p {shots_dir}
APPDIR=$PWD/squashfs-root timeout {real_timeout} ./squashfs-root/AppRun PPSSPPHeadless \\
  --memstick=$PWD/run/ms --appendconfig=$PWD/psp1000.ini --log \\
  --press={press} \\
  --screenshot-at={caps} \\
  --timeout-emulated={timeout_emulated} $PWD/run/ms/PSP/GAME/TACTICA/EBOOT.PBP > run/{log_name} 2>&1
echo "RC:$?"
"""
    with open(out_path, "w") as f:
        f.write(body)
    os.chmod(out_path, 0o755)
    print(f"wrote {out_path}: {len(all_keys)} keys, {len(shot_items)} shots")


if __name__ == "__main__":
    write_script(
        "/tmp/ppsspp-test/run/m2_victory.sh",
        "m2_victory.log",
        "build/sim/plan.txt",
        wanted=[
            "00_select_t1u0", "01_path_t1u0", "02_menu_t1u0",
            "06_enemy_banner_t1", "07_enemy_move", "08_player_banner",
            "16_enemy_attack", "20_itemlist_t3u0",
            "24_forecast_t3u1", "25_hit_t3u1",
            "31_forecast_t4u0", "32_hit_t4u0",
            "47_hit_t5u1", "49_enemy_attack",
            "54_forecast_t6u0", "55_hit_t6u0", "56_result",
        ],
        extra_keys=[(44.50, "0x4000")],
        extra_shots=[(45.20, "restart")],
        timeout_emulated=47,
        real_timeout=240,
        prefix="v",
    )
    write_script(
        "/tmp/ppsspp-test/run/m2_defeat.sh",
        "m2_defeat.log",
        "build/sim/plan_defeat.txt",
        wanted=[
            "00_select_t1u0", "01_menu_t1u0", "04_enemy_banner_t1",
            "26_enemy_attack", "36_enemy_attack", "53_select_t10u1",
            "62_result",
        ],
        timeout_emulated=61,
        real_timeout=240,
        prefix="d",
    )
