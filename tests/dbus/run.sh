#!/bin/sh
# What AppService exports on D-Bus (main.cpp registers it with ExportScriptableSlots): exactly
# local.markion.Markion.openFiles(as) - the desktop file's X-Maemo-Method, called by libcontentaction with one
# string list - and activate(). qdbuscpp2xml -m uses the same scriptable-slot rules as the runtime introspection.
# (A live bus is not available under sb2/qemu in the build shell; delivery itself is a phone test.)
set -eu
# SFDK: the sfdk command with its target, e.g. SFDK='/path/to/SailfishOS/bin/sfdk -c target=SailfishOS-5.1.0.11-aarch64'
SFDK=${SFDK:-sfdk -c target=SailfishOS-5.1.0.11-aarch64}
cd "$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
actual=$(sg docker -c "$SFDK build-shell qdbuscpp2xml -m src/appservice.h")
if [ "$actual" = "$(cat tests/dbus/expected.xml)" ]; then echo "PASS D-Bus interface"; else echo "FAIL D-Bus interface"; echo "$actual"; exit 1; fi
