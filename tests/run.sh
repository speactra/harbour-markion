#!/bin/sh
# Builds and runs the core tests as a real aarch64 binary in the Sailfish SDK build shell.
set -eu
# SFDK: the sfdk command with its target, e.g. SFDK='/path/to/SailfishOS/bin/sfdk -c target=SailfishOS-5.1.0.11-aarch64'
SFDK=${SFDK:-sfdk -c target=SailfishOS-5.1.0.11-aarch64}
cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
sg docker -c "$SFDK build-shell sh -c 'mkdir -p tests/build && cd tests/build && qmake ../tests.pro && make -j4 >/dev/null && ./markion-tests'"
