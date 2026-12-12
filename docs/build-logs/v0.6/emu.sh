#!/bin/bash
# Windows-side helper: emu.sh start [ini] | keys "..." | shot NAME (fetches PNG) | stop
V=/f/AIRYFIRM/tooling/vm05; SP="C:/Users/onyx/AppData/Local/Temp/claude/s/597538433751/scratchpad"
case "$1" in
start) $V/ssh.sh -n "EMU_ROOT=${EMU_ROOT:-~/v06/airy} setsid -f ~/emu-drive.sh start '$2' 15 > ~/v06/logs/start.log 2>&1 < /dev/null"; sleep 22; $V/ssh.sh -n 'cat ~/v06/logs/start.log';;
keys) $V/ssh.sh -n "STEP=${STEP:-0.6} ~/emu-drive.sh keys '$2'";;
shot) $V/ssh.sh -n "~/emu-drive.sh shot $2" >/dev/null && timeout 30 scp -q -i $V/k -o UserKnownHostsFile=$V/known_hosts -P 2222 ubuntu@127.0.0.1:v06/shots/$2.png "$SP/$2.png" && echo "$SP/$2.png";;
stop) $V/ssh.sh -n '~/emu-drive.sh stop';;
esac
