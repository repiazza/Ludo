#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d)
flags=(-Isrc -std=c89 -Wall -Wextra -pedantic -O2 -ffp-contract=off)
"${CC:-gcc}" "${flags[@]}" tests/laboratorio.c -lm -o "$out/lab"
"$out/lab" --selftest
"${CC:-gcc}" "${flags[@]}" tests/trajectory.c -lm -o "$out/replay"
"$out/replay" > "$out/events"
echo "bf71e95d4719e21a8cc101a3c7f84cfcbd1b2a96610801b67193200157b7d9aa  $out/events" | sha256sum -c -
wc -l "$out/events"
