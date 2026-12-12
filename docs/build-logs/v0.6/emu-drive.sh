#!/bin/bash
# Persistent headless emulator driver (runs inside the VM).
#   emu-drive.sh start            fresh setting.ini, Xvfb :99, HDZGOGGLE (BoxPro emu)
#   emu-drive.sh keys "s s d"     xdotool keys; hold:d = long press
#   emu-drive.sh shot NAME        screenshot -> ~/v06/shots/NAME.png
#   emu-drive.sh stop
R=${EMU_ROOT:-~/v06/airy}; B=$R/build_emu; OUT=~/v06/shots; export DISPLAY=:99
mkdir -p $OUT ~/v06/logs
case "$1" in
start)
  pkill -x HDZGOGGLE; pkill -x Xvfb; sleep 1
  rm -f $B/setting.ini; [ -n "$2" ] && cp "$2" $B/setting.ini
  setsid nohup Xvfb :99 -screen 0 1920x1080x24 > ~/v06/logs/xvfb.log 2>&1 < /dev/null &
  sleep 1
  export HDZ_APP_ROOT=$R/mkapp/app HDZ_EXTSD_ROOT=$HOME/v06/sd HDZ_MEDIA_DIR=$HOME/v06/sd/DCIM/100HDZRO
  mkdir -p $HDZ_MEDIA_DIR
  (cd $B && setsid nohup ./HDZGOGGLE > ~/v06/logs/emu-app.log 2>&1 < /dev/null &)
  sleep ${3:-12}; pgrep -x HDZGOGGLE >/dev/null && echo started || { echo FAILED; tail ~/v06/logs/emu-app.log; } ;;
keys)
  W=$(xdotool search --name . | tail -1)
  for k in $2; do
    case $k in
      hold:*) xdotool keydown ${k#hold:}; sleep 0.9; xdotool keyup ${k#hold:};;
      wait:*) sleep ${k#wait:};;
      *) xdotool keydown $k; sleep 0.08; xdotool keyup $k;;
    esac
    sleep ${STEP:-0.6}
  done ;;
shot)
  sleep 0.8; import -window root $OUT/$2.png && echo $OUT/$2.png ;;
stop)
  pkill -x HDZGOGGLE; pkill -x Xvfb; echo stopped ;;
esac
