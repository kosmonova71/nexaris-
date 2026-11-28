#!/usr/bin/env bash
# test-wayland-session.sh — boot a nested/headless MATE Wayland session for testing.
#
# Usage: ./test-wayland-session.sh [--nested]
#   --nested   run wayfire as a window inside the current session (needs cage/weston)
#   default    run wayfire on the headless wlroots backend (no visible output,
#              good for smoke-testing that the session comes up)
#
# Requires: wayfire installed, stage/ populated (install.sh or manual meson install).

set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
STAGE="$ROOT/stage/usr"
STAGE_LOCAL="$ROOT/stage/usr/local"

export PATH="$STAGE/bin:$STAGE_LOCAL/bin:$ROOT/local-rpms/usr/bin:$PATH"
export LD_LIBRARY_PATH="$STAGE/lib64:$STAGE/lib:$STAGE_LOCAL/lib64:$STAGE_LOCAL/lib:$ROOT/local-rpms/usr/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LIBRARY_PATH="$LD_LIBRARY_PATH"
export PKG_CONFIG_PATH="$STAGE/lib64/pkgconfig:$STAGE/lib/pkgconfig:$STAGE/share/pkgconfig:$STAGE_LOCAL/lib64/pkgconfig:$STAGE_LOCAL/share/pkgconfig:$ROOT/local-rpms/usr/lib64/pkgconfig:$ROOT/local-rpms/usr/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export XDG_DATA_DIRS="$STAGE/share:$STAGE_LOCAL/share:$ROOT/local-rpms/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
export XDG_CONFIG_DIRS="$STAGE/etc/xdg:$STAGE_LOCAL/etc/xdg:${XDG_CONFIG_DIRS:-/etc/xdg}"
export GSETTINGS_SCHEMA_DIR="$STAGE/share/glib-2.0/schemas:$STAGE_LOCAL/share/glib-2.0/schemas${GSETTINGS_SCHEMA_DIR:+:$GSETTINGS_SCHEMA_DIR}"
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=MATE
# wayfire is unpacked under local-rpms (no system install); point it at the
# vendored plugin dir and the staged plugin metadata.
export WAYFIRE_PLUGIN_PATH="$ROOT/local-rpms/usr/lib64/wayfire"
export WAYFIRE_PLUGIN_XML_PATH="$STAGE/share/wayfire/metadata"
export WAYFIRE_DEFAULT_CONFIG_BACKEND="$ROOT/local-rpms/usr/lib64/wayfire/libdefault-config-backend.so"

# Private config dir so we don't touch the user's real config.
TEST_HOME="$(mktemp -d /tmp/mate-wayland-test.XXXXXX)"
export HOME="$TEST_HOME"
export XDG_CONFIG_HOME="$TEST_HOME/.config"
export XDG_CACHE_HOME="$TEST_HOME/.cache"
mkdir -p "$XDG_CONFIG_HOME/mate/wayfire"

# wayfire.ini template -> user config (mirrors startmatewayland behavior)
cp "$STAGE_LOCAL/share/mate-session-manager/wayfire.ini" \
   "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini" 2>/dev/null || \
cp "$ROOT/mate-session-manager-master/builddir_gtk4/wayfire/wayfire.ini" \
   "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini"

MODE="${1:---headless}"
case "$MODE" in
    --headless)
        export WLR_BACKENDS=headless WLR_RENDERER=pixman
        ;;
    --nested)
        # run inside cage if available so we get a visible window
        if command -v cage >/dev/null; then
            exec cage -- "$0" --headless-inner
        fi
        ;;
    --headless-inner)
        # nested inside cage: run wayfire as a wayland client of the cage
        # compositor instead of the headless backend
        export WLR_BACKENDS=wayland
        ;;
esac

echo "Test home: $TEST_HOME"
echo "Config:    $XDG_CONFIG_HOME/mate/wayfire/wayfire.ini"
echo "Session bus + wayfire starting; mate-session autostarts via wayfire.ini"
echo "Press Ctrl-C to end. Logs: $TEST_HOME/wayfire.log"

# wayfire's [autostart] session line runs `mate-session; killall wayfire`.
# Run the compositor under a private session bus; everything it spawns
# inherits the staged PATH/LD_LIBRARY_PATH above.
exec dbus-run-session -- wayfire -c "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini" \
    >"$TEST_HOME/wayfire.log" 2>&1
