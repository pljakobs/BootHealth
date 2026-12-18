#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CXX=${CXX:-c++}
OUT=${BOOTHEALTH_SAMPLE_OUT:-${TMPDIR:-/tmp}/boothealth-samples}
mkdir -p "$OUT"

SOURCES="$ROOT/src/boot_health.cpp \
$ROOT/src/crash_report.cpp \
$ROOT/src/Arch/Host/crash_report_format.cpp \
$ROOT/src/Arch/Host/crash_evidence_store.cpp \
$ROOT/src/Arch/Host/boot_state_store.cpp"

for sample in crash-report boot-partition-management ota-integration boot-loop-guard; do
    printf '\n== %s ==\n' "$sample"
    "$CXX" -std=c++17 -Wall -Wextra -Werror -I"$ROOT/include" -I"$ROOT/samples" \
        "$ROOT/samples/$sample/main.cpp" $SOURCES -o "$OUT/$sample"
    "$OUT/$sample"
done
