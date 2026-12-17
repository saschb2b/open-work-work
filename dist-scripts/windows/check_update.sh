#!/usr/bin/env bash
# On the Linux publisher, check the exact ZIP that existing launchers will receive.
# 0.16.0 and 0.17.0 shipped the same reader. Keep that reader here until those copies can update.
set -euo pipefail

zip=${1:?usage: check_update.sh archive.zip}
mkdir -p build
work=$(mktemp -d build/check-update.XXXXXX)
trap 'rm -rf "$work"' EXIT
git archive v0.16.0 common shared | tar -x -C "$work"

check_reader() {
    local src=$1 name=$2
    gcc -O2 -Wall -Werror -I"$src/common" -I"$src/shared" -I"$src/shared/types" \
        tests/check_update_archive.c "$src/common/update.c" "$src/common/update_apply.c" -lz -o "$work/$name"
    "$work/$name" "$zip" "$work/$name-files"
}

check_reader "$work" installed
check_reader . current
diff -qr "$work/installed-files" "$work/current-files"
