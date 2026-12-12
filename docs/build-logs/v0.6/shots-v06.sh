#!/bin/bash
# Final V0.6 screenshot pass (Windows side). All captures are genuine emulator
# frames (BoxPro SDL emulator under Xvfb, driven with xdotool key events).
V=/f/AIRYFIRM/tooling/vm05; E=$V/emu.sh; set -e
OSD="s s s d"                     # main menu -> OSD submenu (focus on OSD Orbit)
FPV="hold:d wait:1 hold:d wait:6" # leave page, leave menu -> FPV view
run() { $E stop >/dev/null; $E start "$1" >/dev/null; }
# 01 original menu (AIRYFIRM) + baseline Ripples 1.2.2 for comparison
run /home/ubuntu/v06/theme0.ini; $E shot 01-airy-menu
EMU_ROOT=/home/ubuntu/v05/baseline run /home/ubuntu/v06/menu.ini; $E shot 01-baseline-menu
EMU_ROOT=/home/ubuntu/v05/baseline $E keys "$OSD"; $E shot 02-baseline-osd
# 02 OSD submenu, 03 profiles, 04 custom profile editor
run /home/ubuntu/v06/theme0.ini; $E keys "$OSD"; $E shot 02-osd-submenu
$E keys "s s s s d d"; $E shot 03-profiles
$E keys "s d wait:3"; $E shot 04-custom-profile
# 05/06/07 themes: Image Setting page preview with the theme rows
for t in 0 1 2 3 4 5; do run /home/ubuntu/v06/theme$t.ini; $E keys "s s"; $E shot theme$t; done
# 08-10 diagnostics levels via the OSD submenu, then FPV view
for lvl in 0 1 2; do
  run /home/ubuntu/v06/theme0.ini
  K="$OSD s s s s s s d s"; for i in $(seq 1 $lvl); do K="$K d"; done
  $E keys "$K"; $E shot diag-menu-$lvl; $E keys "$FPV"; $E shot diag-$lvl
done
# extra: Advanced, Bottom Left, 16:9
run /home/ubuntu/v06/theme0.ini
$E keys "$OSD s d s s s s s d s d d s d d"; $E shot diag-menu-bl169; $E keys "$FPV"; $E shot diag-adv-bl-169
# 11 diagnostics off (default)
run /home/ubuntu/v06/theme0.ini; $E keys "$FPV"; $E shot diag-off
$V/ssh.sh -n 'grep -A6 "^\[airy\]" ~/v06/airy/build_emu/setting.ini; grep -c "" ~/v06/logs/emu-app.log'
$E stop
