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

# Common staged paths (PATH, LD_LIBRARY_PATH, PKG_CONFIG_PATH, XDG_*,
# GSETTINGS_SCHEMA_DIR) — shared with mate-env.sh.
# shellcheck source=mate-env.sh
source "$ROOT/mate-env.sh"

# wayfire is unpacked under local-rpms (no system install); point it at the
# vendored plugin dir and the staged plugin metadata.
export WAYFIRE_PLUGIN_PATH="$ROOT/local-rpms/usr/lib64/wayfire"
export WAYFIRE_PLUGIN_XML_PATH="$STAGE/share/wayfire/metadata"
export WAYFIRE_DEFAULT_CONFIG_BACKEND="$ROOT/local-rpms/usr/lib64/wayfire/libdefault-config-backend.so"
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=MATE

MODE="${1:---headless}"
if [[ "$MODE" != --headless && "$MODE" != --headless-inner && "$MODE" != --nested ]]; then
    echo "ERROR: unknown mode '$MODE' (expected --nested)" >&2
    exit 1
fi

# --nested re-execs inside cage before TEST_HOME exists, so the outer
# process doesn't leak a temp dir; the inner run (--headless-inner)
# creates and cleans up its own.
if [[ "$MODE" == --nested ]]; then
    if command -v cage >/dev/null; then
        exec cage -- "$0" --headless-inner
    fi
    echo "WARNING: cage not found; falling back to headless backend" >&2
    MODE=--headless
fi

# Private config dir so we don't touch the user's real config.
TEST_HOME="$(mktemp -d /tmp/mate-wayland-test.XXXXXX)"
trap 'rm -rf "$TEST_HOME"' EXIT
# Sweep test homes leaked by runs killed with SIGKILL/SIGTERM before the
# signal-handling below existed (or by crashes). Anything older than 2h
# cannot belong to a live run — sessions are smoke tests, not daemons.
find /tmp -maxdepth 1 -type d -name 'mate-wayland-test.*' -mmin +120 \
    -exec rm -rf {} + 2>/dev/null || true
export HOME="$TEST_HOME"
export XDG_CONFIG_HOME="$TEST_HOME/.config"
export XDG_CACHE_HOME="$TEST_HOME/.cache"
mkdir -p "$XDG_CONFIG_HOME/mate/wayfire"

# wayfire.ini template -> user config (mirrors startmatewayland behavior).
# Prefer the staged install (stage/usr); stage/usr/local is a stale
# leftover tree kept only as a last resort.
cp "$STAGE/share/mate-session-manager/wayfire.ini" \
   "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini" 2>/dev/null || \
cp "$STAGE_LOCAL/share/mate-session-manager/wayfire.ini" \
   "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini" 2>/dev/null || \
cp "$ROOT/mate-session-manager-master/builddir_gtk4/wayfire/wayfire.ini" \
   "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini"

case "$MODE" in
    --headless)
        export WLR_BACKENDS=headless
        # Do not force WLR_RENDERER=pixman: the headless backend can use
        # GLES2 through surfaceless EGL when a GPU is present, and wlroots
        # falls back to pixman automatically when it is not. Forcing pixman
        # makes wayfire reject the GLES2-only plugins (invert, switcher)
        # and downgrades animate. Set WLR_RENDERER=pixman explicitly to
        # test the software path.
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
# at-spi-bus-launcher is started explicitly because the private bus has
# no systemd --user instance, so dbus activation of org.a11y.Bus fails
# with "Failed to execute program org.a11y.Bus: Permission denied".
# Not exec'd so the EXIT trap can clean up TEST_HOME afterwards.
# setsid puts the session in its own process group so the signal traps
# below can kill wayfire and everything it spawned (mate-session,
# mate-panel, applets) — a bare `timeout` TERM would otherwise orphan
# them and leak TEST_HOME.
setsid dbus-run-session -- bash -c '
    for p in /usr/libexec/at-spi-bus-launcher /usr/lib/at-spi-bus-launcher; do
        if [ -x "$p" ]; then "$p" & break; fi
    done
    exec wayfire -c "$1"
' _ "$XDG_CONFIG_HOME/mate/wayfire/wayfire.ini" \
    >"$TEST_HOME/wayfire.log" 2>&1 &
SESSION_PID=$!

# Forward termination to the session's process group, then let the EXIT
# trap remove TEST_HOME. `timeout` sends TERM to this script only.
trap 'kill -TERM -- -"$SESSION_PID" 2>/dev/null; exit 130' INT TERM HUP
wait "$SESSION_PID" 2>/dev/null || true
