#!/bin/sh
# Build and run every BootHealth sample as a Sming application.
#
# Host samples are built with SMING_ARCH=Host and executed headless
# (--nonet --pause=0 --exitpause=0 --loopcount=1), so this script doubles as
# the host test entry point. Target builds (Esp8266/Esp32) are compile-only
# here; use SMING_ARCH=Esp8266|Esp32 with make inside each sample directory.
#
# Requirements: SMING_HOME pointing at the Sming framework root.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

if [ -z "${SMING_HOME:-}" ]; then
    echo "SMING_HOME is not set: please configure it as an environment variable" >&2
    exit 1
fi

SAMPLES="crash-report boot-partition-management ota-integration boot-loop-guard"

for sample in $SAMPLES; do
    printf '\n== %s ==\n' "$sample"
    make -C "$ROOT/samples/$sample" SMING_ARCH=Host
    "$ROOT/samples/$sample/out/Host/debug/firmware/app" \
        --nonet --pause=0 --exitpause=0 --loopcount=1
done
