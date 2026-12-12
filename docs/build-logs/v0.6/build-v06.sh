#!/usr/bin/env bash
# AIRYFIRM V0.6: clean worktree at the synced commit, real BoxPro build + all host tests.
set -u
src=/home/ubuntu/airyfirm; work=/home/ubuntu/v06/fw; logs=/home/ubuntu/v06/fwlogs
rm -rf "$work" "$logs"; mkdir -p "$logs"; git -C "$src" worktree prune
exec > >(tee "$logs/driver.log") 2>&1
echo "started=$(date -u +%FT%TZ)"; uname -a; cmake --version | head -1
$src/toolchain/bin/arm-linux-gcc --version | head -1
sha256sum $src/armv7-eabihf--musl--stable-2018.02-2.tar.bz2
git -C "$src" worktree add --detach "$work" "${AIRY_REV:-v05/dual-dvr}" || exit 2
cd "$work"; git rev-parse HEAD | tee "$logs/commit.txt"; git status --porcelain > "$logs/status.txt"
ln -s "$src/toolchain" toolchain
find lib -type f -print0 | sort -z | xargs -0 sha256sum > "$logs/lib-sha256.txt"
bash setup.sh > "$logs/setup.log" 2>&1; echo "setup_exit=$?" | tee -a "$logs/setup.log"
grep -E '^AIRYFIRM_ENABLE_NO_OSD' build_boxpro/CMakeCache.txt | tee "$logs/gate.txt"
make -C build_boxpro -j8 > "$logs/build.log" 2>&1; b=$?; echo "build_exit=$b" | tee -a "$logs/build.log"
grep -E 'warning:|error:|undefined reference' "$logs/build.log" > "$logs/diagnostics.txt" || true
[ -d build_boxpro/out ] && (cd build_boxpro/out && ls -la && sha256sum *) > "$logs/out.txt" 2>&1
echo "tests=$(date -u +%FT%TZ)"
cd "$work/test"; : > "$logs/tests.txt"
for d in */; do d=${d%/}; [ -f "$d/Makefile" ] || continue
  make -C "$d" clean >/dev/null 2>&1
  if make -C "$d" run CC=gcc >"$logs/test-$d.log" 2>&1; then r=PASS; else r=FAIL; fi
  echo "$d $r" | tee -a "$logs/tests.txt"; done
for py in safety/test_*.py; do
  if python3 "$py" >"$logs/test-$(basename $py .py).log" 2>&1; then r=PASS; else r=FAIL; fi
  echo "$py $r" | tee -a "$logs/tests.txt"; done
echo "completed=$(date -u +%FT%TZ)"; touch "$logs/done"
