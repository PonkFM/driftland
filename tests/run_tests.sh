#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# DRIFTLAND's host tests (no hardware), after ./build.sh: the app on the host, the backup, and the update path
# (the package's entry, the update loader from another firmware to this one, the loader's screen).
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }

PKG=$(ls build/driftland*.fwsc 2>/dev/null | head -1)
[ -n "$PKG" ] || { echo "run ./build.sh first"; exit 1; }

run "DRIFTLAND on the host: keys, chords, screens and sound" sh tests/run_host.sh
$CC -fsanitize=address,undefined -fno-sanitize-recover=all -DDINGHY_HOST -DAPP_VER='"test"' -Ifirmware/hal -Ifirmware/src \
    -Ifirmware/gen -o "$OUT/boot_order_test" tests/boot_order_test.c
run "boot order: audio before app_main, as on the FM-1 (a crash here is a crash at boot)" "$OUT/boot_order_test" "$OUT/boot_order"
$CC -Ifirmware/hal -Ifirmware/src -o "$OUT/backup_test" tests/backup_test.c
run "backup over SysEx (kit_backup.h)" "$OUT/backup_test"
$CC -o "$OUT/ota_test" tests/ota_test.c
run "M-UPGRADE entry (FM-1): $PKG" "$OUT/ota_test" "$PKG"
head -c 60000 build/dinghy.bin > "$OUT/old_app.bin"
python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
$CC -o "$OUT/ldr_screen_test" tests/ldr_screen_test.c
run "update loader's screen: UPDATE MODE, WRITING and its bar, UPDATE FAILED" "$OUT/ldr_screen_test" "$OUT"
$CC -o "$OUT/ldr_test" tests/ldr_test.c
run "update loader (FM-1): another firmware -> DRIFTLAND" "$OUT/ldr_test" "$OUT/old.fwsc" "$PKG"

[ "$fail" = 0 ] && echo "ALL TESTS PASSED" || echo "SOME TESTS FAILED"
exit "$fail"
