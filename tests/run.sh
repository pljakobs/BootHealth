#!/bin/sh
# Build and run the BootHealth host test suite as a Sming application.
#
# The suite is a Host-only Sming app (tests/component.mk selects the library
# through COMPONENT_DEPENDS, exactly like the samples), so this exercises the
# same component.mk path selection real firmware uses.
#
# Requirements: SMING_HOME pointing at the Sming framework root.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

if [ -z "${SMING_HOME:-}" ]; then
    echo "SMING_HOME is not set: please configure it as an environment variable" >&2
    exit 1
fi

make -C "$ROOT" SMING_ARCH=Host
"$ROOT/out/Host/debug/firmware/app" --nonet --pause=0 --exitpause=0 --loopcount=1