#!/bin/sh
# Real Silica UI flows, headless (QT_QPA_PLATFORM=minimal), as an aarch64 binary in the SDK build shell.
set -eu
# SFDK: the sfdk command with its target, e.g. SFDK='/path/to/SailfishOS/bin/sfdk -c target=SailfishOS-5.1.0.11-aarch64'
SFDK=${SFDK:-sfdk -c target=SailfishOS-5.1.0.11-aarch64}
cd "$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
sg docker -c "$SFDK build-shell sh -c 'mkdir -p tests/gui/build && cd tests/gui/build && qmake ../smoke.pro && make -j4 >/dev/null && QT_QPA_PLATFORM=minimal timeout 300 ./markion-ui-tests'"
