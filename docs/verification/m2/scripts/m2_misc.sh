#!/bin/bash
cd /tmp/ppsspp-test
mkdir -p $PWD/run/m2shots
APPDIR=$PWD/squashfs-root timeout 120 ./squashfs-root/AppRun PPSSPPHeadless \
  --memstick=$PWD/run/ms --appendconfig=$PWD/psp1000.ini --log \
  --press=0.80:0x1000:0.05,1.60:0x1000:0.05,2.10:0x20:0.05,2.20:0x20:0.05,2.30:0x20:0.05,2.60:0x4000:0.05,3.00:0x80:0.05,3.10:0x80:0.05,3.20:0x80:0.05,3.50:0x4000:0.05,3.90:0x4000:0.05,4.30:0x2000:0.05,4.80:0x20:0.05,5.10:0x4000:0.05,5.50:0x2000:0.05,5.90:0x2000:0.05,6.30:0x4000:0.05,6.60:0x40:0.05,6.70:0x40:0.05,6.80:0x40:0.05,7.10:0x4000:0.05,7.50:0x2000:0.05,7.90:0x10:0.05,8.00:0x10:0.05,8.10:0x10:0.05,8.40:0x4000:0.05,8.70:0x10:0.05,8.80:0x10:0.05,8.90:0x10:0.05,9.00:0x10:0.05,9.30:0x4000:0.05,9.70:0x4000:0.05,10.30:0x4000:0.05,11.00:0x8:0.05,11.50:0x2000:0.05 \
  --screenshot-at=1.30:$PWD/run/m2shots/m2_m_01_danger_on.png,2.00:$PWD/run/m2shots/m2_m_02_danger_off.png,2.95:$PWD/run/m2shots/m2_m_03_refused_empty.png,3.75:$PWD/run/m2shots/m2_m_04_select.png,4.15:$PWD/run/m2shots/m2_m_05_action_menu_stay.png,4.65:$PWD/run/m2shots/m2_m_06_cmd_cancel.png,5.35:$PWD/run/m2shots/m2_m_07_action_menu_moved.png,5.75:$PWD/run/m2shots/m2_m_08_cancel_move.png,7.35:$PWD/run/m2shots/m2_m_09_refused_dest.png,9.55:$PWD/run/m2shots/m2_m_10_action_menu_move.png,10.05:$PWD/run/m2shots/m2_m_11_acted_greyed.png,10.70:$PWD/run/m2shots/m2_m_12_refused_acted.png,11.35:$PWD/run/m2shots/m2_m_13_map_menu.png,11.95:$PWD/run/m2shots/m2_m_14_map_resumed.png \
  --timeout-emulated=12.3 $PWD/run/ms/PSP/GAME/TACTICA/EBOOT.PBP > run/m2_misc.log 2>&1
echo "RC:$?"
