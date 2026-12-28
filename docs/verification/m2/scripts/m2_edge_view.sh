#!/bin/bash
# Moves the free cursor from the start tile (4,12) to the Tower Archer at
# (21,8), so the camera scrolls right and the archer's sprite must draw at
# the right edge of the map viewport.
cd /tmp/ppsspp-test
mkdir -p $PWD/run/m2shots
APPDIR=$PWD/squashfs-root timeout 120 ./squashfs-root/AppRun PPSSPPHeadless \
  --memstick=$PWD/run/ms --appendconfig=$PWD/psp1000.ini --log \
  --press=0.80:0x20:0.05,0.95:0x20:0.05,1.10:0x20:0.05,1.25:0x20:0.05,1.40:0x20:0.05,1.55:0x20:0.05,1.70:0x20:0.05,1.85:0x20:0.05,2.00:0x20:0.05,2.15:0x20:0.05,2.30:0x20:0.05,2.45:0x20:0.05,2.60:0x20:0.05,2.75:0x20:0.05,2.90:0x20:0.05,3.05:0x20:0.05,3.20:0x20:0.05,3.35:0x10:0.05,3.50:0x10:0.05,3.65:0x10:0.05,3.80:0x10:0.05 \
  --screenshot-at=4.20:$PWD/run/m2shots/m2_e_01_archer_right_edge.png \
  --timeout-emulated=4.5 $PWD/run/ms/PSP/GAME/TACTICA/EBOOT.PBP > run/m2_edge_view.log 2>&1
echo "RC:$?"
