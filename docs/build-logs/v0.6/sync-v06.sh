#!/bin/bash
# Overlay the Windows working tree (tracked changes + new files) onto ~/v06/airy.
cd /f/AIRYFIRM/ripples || exit 1
{ git diff --name-only; git ls-files --others --exclude-standard; } | grep -v '^docs/' | sort -u > /tmp/sync-list
tar cf - -T /tmp/sync-list | /f/AIRYFIRM/tooling/vm05/ssh.sh 'cd ~/v06/airy && tar xf -' && wc -l < /tmp/sync-list
