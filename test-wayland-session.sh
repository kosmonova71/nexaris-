#!/usr/bin/env bash
# test-wayland-session.sh — boot a nested/headless/real-DRM Nexaris Wayland session for testing.
#
# Usage: ./test-wayland-session.sh [--nested|--drm|--drm-check] [--test [SCENARIO]]
#   --nested   run wayfire as a window inside the current session (needs cage/weston)
#   --drm      run wayfire directly on a real logind seat (run from a TTY)
#   --drm-check
#              validate that the current environment can start a real-DRM session
#   --test     boot a session, run all scenarios, then stop it
#   SCENARIO: workspaces, caja, terminal, control-center, gtk4-apps, or all
#   default    run wayfire on the headless wlroots backend (no visible output,
#              good for smoke-testing that the session comes up)
#
# Requires: wayfire installed, stage/ populated (install.sh or manual meson install).

set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
STAGE="$ROOT/stage/usr"
STAGE_LOCAL="$ROOT/stage/usr/local"

# Common staged paths (PATH, LD_LIBRARY_PATH, PKG_CONFIG_PATH, XDG_*,
# GSETTINGS_SCHEMA_DIR) — shared with nexaris-env.sh.
# shellcheck source=nexaris-env.sh
source "$ROOT/nexaris-env.sh"

# wayfire is unpacked under local-rpms (no system install); point it at the
# vendored plugin dir and the staged plugin metadata.
export WAYFIRE_PLUGIN_PATH="$ROOT/stage/usr/lib64/nexaris-compositor"
export WAYFIRE_PLUGIN_XML_PATH="$STAGE/share/nexaris-compositor/metadata"
export WAYFIRE_DEFAULT_CONFIG_BACKEND="$ROOT/stage/usr/lib64/nexaris-compositor/libdefault-config-backend.so"
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=Nexaris
# The private session has no at-spi bus; keep GTK from trying to activate
# org.a11y.Bus for every client (which just fails with "Permission denied").
export GTK_A11Y=none

MODE=--headless
RUN_TESTS=false
TEST_SCENARIO=all
while (($#)); do
    case "$1" in
        --headless|--headless-inner|--nested|--drm|--drm-check)
            MODE="$1"
            shift
            ;;
        --test)
            RUN_TESTS=true
            shift
            case "${1:-}" in
                all|workspaces|caja|terminal|control-center|gtk4-apps)
                    TEST_SCENARIO="$1"
                    shift
                    ;;
            esac
            ;;
        --help|-h)
            sed -n '1,19p' "$0"
            exit 0
            ;;
        *)
            echo "ERROR: unknown argument '$1'" >&2
            exit 1
            ;;
    esac
done

if [[ "$MODE" == --drm-check && "$RUN_TESTS" == true ]]; then
    echo "ERROR: --test cannot be combined with --drm-check" >&2
    exit 1
fi

drm_check() {
    local failures=0

    if [[ $EUID -eq 0 ]]; then
        echo "FAIL: do not run the DRM session as root"
        failures=$((failures + 1))
    else
        echo "PASS: running as $USER (uid $(id -u))"
    fi

    if [[ -n "${WAYLAND_DISPLAY:-}" || -n "${DISPLAY:-}" ]]; then
        echo "FAIL: an existing graphical session is active (WAYLAND_DISPLAY=${WAYLAND_DISPLAY:-unset}, DISPLAY=${DISPLAY:-unset})"
        echo "      Switch to a TTY and run: ./test-wayland-session.sh --drm"
        failures=$((failures + 1))
    else
        echo "PASS: no existing X11/Wayland display is inherited"
    fi

    if [[ -n "$(ls -A /dev/dri 2>/dev/null)" ]]; then
        echo "PASS: DRM devices found:"
        ls -l /dev/dri 2>/dev/null
        failures=$((failures + 0))
    else
        echo "FAIL: /dev/dri is missing or empty"
        failures=$((failures + 1))
    fi

    if command -v loginctl >/dev/null && [[ -n "${XDG_SESSION_ID:-}" ]]; then
        echo "PASS: logind session XDG_SESSION_ID=$XDG_SESSION_ID"
    elif command -v loginctl >/dev/null; then
        echo "FAIL: XDG_SESSION_ID is not set; start this validation from a logind-managed TTY"
        failures=$((failures + 1))
    else
        echo "FAIL: loginctl/logind is not available"
        failures=$((failures + 1))
    fi

    if command -v nexaris-compositor >/dev/null; then
        echo "PASS: nexaris-compositor=$(command -v nexaris-compositor)"
    else
        echo "FAIL: nexaris-compositor is not in PATH"
        failures=$((failures + 1))
    fi

    if [[ $failures -eq 0 ]]; then
        echo "DRM validation preflight passed"
        return 0
    fi

    echo "DRM validation preflight failed ($failures check(s))"
    return 1
}

if [[ "$MODE" == --drm-check ]]; then
    drm_check
    exit $?
fi

# --nested re-execs inside cage before TEST_HOME exists, so the outer
# process doesn't leak a temp dir; the inner run (--headless-inner)
# creates and cleans up its own.
if [[ "$MODE" == --nested ]]; then
    if command -v cage >/dev/null; then
        if [[ "$RUN_TESTS" == true ]]; then
            exec cage -- "$0" --headless-inner --test "$TEST_SCENARIO"
        fi
        exec cage -- "$0" --headless-inner
    fi
    echo "WARNING: cage not found; falling back to headless backend" >&2
    MODE=--headless
fi

if [[ "$MODE" == --drm ]]; then
    drm_check
fi

# Private config dir so we don't touch the user's real config.
TEST_HOME="$(mktemp -d /tmp/nexaris--wayland-test.XXXXXX)"
TEST_APP_PIDS=()
stop_test_processes() {
    local pid attempt state
    for pid in "${TEST_APP_PIDS[@]}"; do
        kill -TERM "$pid" 2>/dev/null || true
    done
    for pid in "${TEST_APP_PIDS[@]}"; do
        for ((attempt = 0; attempt < 20; attempt++)); do
            state="$(ps -o stat= -p "$pid" 2>/dev/null || true)"
            [[ -z "$state" || "$state" == Z* ]] && break
            sleep 0.1
        done
        state="$(ps -o stat= -p "$pid" 2>/dev/null || true)"
        if [[ -n "$state" && "$state" != Z* ]]; then
            kill -KILL "$pid" 2>/dev/null || true
        fi
        wait "$pid" 2>/dev/null || true
    done
    TEST_APP_PIDS=()
}

cleanup_test_home() {
    stop_test_processes
    if ! rm -rf "$TEST_HOME" 2>/dev/null; then
        sleep 0.2
        rm -rf "$TEST_HOME"
    fi
}
trap cleanup_test_home EXIT
# Sweep test homes leaked by runs killed with SIGKILL/SIGTERM before the
# signal-handling below existed (or by crashes). Anything older than 2h
# cannot belong to a live run — sessions are smoke tests, not daemons.
find /tmp -maxdepth 1 -type d -name 'nexaris--wayland-test.*' -mmin +120 \
    -exec rm -rf {} + 2>/dev/null || true
export HOME="$TEST_HOME"
export XDG_CONFIG_HOME="$TEST_HOME/.config"
export XDG_CACHE_HOME="$TEST_HOME/.cache"
mkdir -p "$XDG_CONFIG_HOME/Nexaris/wayfire"

# Headless scenario runs get a private runtime directory as well as a private
# HOME, so Wayland and Wayfire IPC sockets cannot collide with another session.
# Nested and DRM sessions must keep the caller's runtime directory.
if [[ "$RUN_TESTS" == true && "$MODE" == --headless ]]; then
    export XDG_RUNTIME_DIR="$TEST_HOME/runtime"
    mkdir -m 700 -p "$XDG_RUNTIME_DIR"
fi

# wayfire.ini template -> user config (mirrors startnexaris-wayland behavior).
# Prefer the staged install (stage/usr); stage/usr/local is a stale
# leftover tree kept only as a last resort. nexaris-* spellings come
# first: older staged nexaris-* trees may hold a stale/mangled template.
WAYFIRE_INI=""
for candidate in \
    "$STAGE/share/nexaris-session-manager/wayfire.ini" \
    "$STAGE/share/nexaris-session-manager/wayfire.ini" \
    "$STAGE_LOCAL/share/nexaris-session-manager/wayfire.ini" \
    "$STAGE_LOCAL/share/nexaris-session-manager/wayfire.ini" \
    "$ROOT/nexaris-session-manager-master/builddir_installer/wayfire/wayfire.ini" \
    "$ROOT/nexaris-session-manager-master/builddir_gtk4/wayfire/wayfire.ini" \
    "$ROOT/nexaris-session-manager-master/builddir_gtk4/wayfire/wayfire.ini"; do
    if [[ -f "$candidate" ]]; then
        WAYFIRE_INI="$candidate"
        break
    fi
done
if [[ -z "$WAYFIRE_INI" ]]; then
    echo "ERROR: wayfire.ini not found under stage/ or session-manager build dirs; run ./install.sh first" >&2
    exit 1
fi
cp "$WAYFIRE_INI" "$XDG_CONFIG_HOME/Nexaris/wayfire/wayfire.ini"

case "$MODE" in
    --headless)
        export WLR_BACKENDS=headless
        ;;
    --headless-inner)
        # nested inside cage: run wayfire as a wayland client of the cage
        # compositor instead of the headless backend
        export WLR_BACKENDS=wayland
        ;;
    --drm)
        export WLR_BACKENDS=drm
        ;;
esac

echo "Test home: $TEST_HOME"
echo "Config:    $XDG_CONFIG_HOME/Nexaris/wayfire/wayfire.ini"
echo "Session bus + wayfire starting; nexaris-session autostarts via wayfire.ini"
if [[ "$RUN_TESTS" == true ]]; then
    echo "Running Wayland scenarios. Logs: $TEST_HOME/wayfire.log"
    unset WAYFIRE_SOCKET
else
    echo "Press Ctrl-C to end. Logs: $TEST_HOME/wayfire.log"
fi

# The compositor names its IPC socket nexaris-compositor-<display>-.socket
# (plugins/ipc/ipc.cpp); upstream wayfire builds still use wayfire-<display>-.socket.
# Match both, and prefer the newest socket so a leftover session's socket
# cannot be mistaken for the one this run just started.
compositor_ipc_sockets() {
    local socket_path
    for socket_path in "${XDG_RUNTIME_DIR:-/nonexistent}"/{nexaris-compositor,wayfire}-*.socket; do
        [[ -S "$socket_path" ]] && printf '%s\n' "$socket_path"
    done
}

declare -A PREEXISTING_WAYFIRE_SOCKETS=()
while IFS= read -r socket_path; do
    [[ -n "$socket_path" ]] && PREEXISTING_WAYFIRE_SOCKETS["$socket_path"]=1
done < <(compositor_ipc_sockets)

discover_session_display() {
    local socket_path socket_name display newest="" newest_mtime=0 mtime
    while IFS= read -r socket_path; do
        [[ -n "${PREEXISTING_WAYFIRE_SOCKETS[$socket_path]:-}" ]] && continue
        mtime="$(stat -c %Y "$socket_path" 2>/dev/null || echo 0)"
        if ((mtime > newest_mtime)); then
            newest="$socket_path"
            newest_mtime=$mtime
        fi
    done < <(compositor_ipc_sockets)
    [[ -n "$newest" ]] || return 1

    socket_name="${newest##*/}"
    socket_name="${socket_name#nexaris-compositor-}"
    socket_name="${socket_name#wayfire-}"
    display="${socket_name%.socket}"
    display="${display%-}"
    WAYFIRE_SOCKET="$newest"
    WAYLAND_DISPLAY="$display"
    export WAYFIRE_SOCKET WAYLAND_DISPLAY
    return 0
}

wayfire_ipc() {
    python3 - "$WAYFIRE_SOCKET" "$1" "${2:-}" <<'PY'
import json
import socket
import struct
import sys

path, method, data = sys.argv[1:]
request = json.dumps({"method": method, "data": json.loads(data or "{}")}).encode()

def receive_exact(connection, size):
    chunks = bytearray()
    while len(chunks) < size:
        chunk = connection.recv(size - len(chunks))
        if not chunk:
            raise RuntimeError("Wayfire closed its IPC connection")
        chunks.extend(chunk)
    return bytes(chunks)

with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as connection:
    connection.settimeout(2)
    connection.connect(path)
    connection.sendall(struct.pack("<I", len(request)) + request)
    size = struct.unpack("<I", receive_exact(connection, 4))[0]
    if size > 32 * 1024 * 1024:
        raise RuntimeError(f"Wayfire IPC response is too large: {size} bytes")
    response = json.loads(receive_exact(connection, size))

if isinstance(response, dict) and response.get("error"):
    raise RuntimeError(f"Wayfire IPC {method} failed: {response['error']}")
print(json.dumps(response))
PY
}

wait_for_session() {
    local attempt
    for ((attempt = 0; attempt < 30; attempt++)); do
        if [[ -s "$TEST_HOME/dbus-address" ]]; then
            export DBUS_SESSION_BUS_ADDRESS
            DBUS_SESSION_BUS_ADDRESS="$(<"$TEST_HOME/dbus-address")"
        fi
        if discover_session_display && wayfire_ipc window-rules/list-wsets >/dev/null 2>&1; then
            return 0
        fi
        if ! nexaris_compositor_running; then
            echo "ERROR: Wayfire exited before the session became ready"
            return 1
        fi
        sleep 1
    done
    echo "ERROR: timed out waiting for the Wayfire IPC socket and workspace service" >&2
    return 1
}

wait_for_view() {
    local app_pattern="$1"
    local attempt views match
    for ((attempt = 0; attempt < 40; attempt++)); do
        if views="$(wayfire_ipc window-rules/list-views 2>/dev/null)"; then
            if match="$(python3 -c '
import json
import sys

pattern = sys.argv[1].casefold()
for view in json.load(sys.stdin):
    if view.get("role") != "toplevel":
        continue
    app_id = str(view.get("app-id", "")).casefold()
    title = str(view.get("title", "")).casefold()
    if pattern in app_id or pattern in title:
        print("Found Wayfire view: app-id={} title={}".format(
            view.get("app-id"), view.get("title")))
        sys.exit(0)
sys.exit(1)
' "$app_pattern" <<<"$views")"; then
                echo "$match"
                return 0
            fi
        fi
        sleep 0.5
    done
    echo "No Wayfire toplevel matched '$app_pattern' within 20 seconds" >&2
    return 1
}

session_has_process() {
    local expected="$1" process_id arguments
    while read -r process_id arguments; do
        [[ "$arguments" == *"$expected"* ]] || continue
        if tr '\0' '\n' <"/proc/$process_id/environ" 2>/dev/null |
            grep -Fxq "WAYLAND_DISPLAY=$WAYLAND_DISPLAY"; then
            return 0
        fi
    done < <(ps -eo pid=,args=)
    return 1
}

run_workspaces_scenario() {
    # The panel is a required component started in GSM's Panel phase,
    # after the Initialization phase (settings daemon) completes, so it
    # may not exist yet when the compositor IPC first becomes ready.
    # Poll like the other scenarios instead of checking exactly once.
    local panel_attempt
    for ((panel_attempt = 0; panel_attempt < 30; panel_attempt++)); do
        if session_has_process nexaris-panel; then
            break
        fi
        if ! nexaris_compositor_running; then
            break
        fi
        sleep 1
    done
    if ! session_has_process nexaris-panel; then
        echo "Nexarispanel is not running on $WAYLAND_DISPLAY" >&2
        return 1
    fi

    local workspace_info group_index output_id original_x original_y
    local grid_width grid_height target_x target_y target current attempt groups
    if ! workspace_info="$(wayfire_ipc window-rules/list-wsets |
        python3 -c '
import json
import sys

groups = json.load(sys.stdin)
group = next(item for item in groups if isinstance(item, dict) and
             isinstance(item.get("workspace"), dict))
workspace = group["workspace"]
print("{} {} {} {} {} {}".format(
    group["index"], group.get("output-id", -1),
    workspace.get("x", 0), workspace.get("y", 0),
    workspace.get("grid_width", 1), workspace.get("grid_height", 1)))
')"; then
        echo "Wayfire did not report an active workspace group" >&2
        return 1
    fi
    read -r group_index output_id original_x original_y grid_width grid_height \
        <<<"$workspace_info"
    if ((output_id < 0)); then
        echo "Wayfire workspace group is not attached to an output" >&2
        return 1
    fi
    if ((original_x + 1 < grid_width)); then
        target_x=$((original_x + 1))
        target_y="$original_y"
    elif ((original_y + 1 < grid_height)); then
        target_x="$original_x"
        target_y=$((original_y + 1))
    else
        echo "Only one workspace is available (${grid_width}x${grid_height})" >&2
        return 1
    fi

    wait_for_position() {
        local expected="$1"
        for ((attempt = 0; attempt < 50; attempt++)); do
            if groups="$(wayfire_ipc window-rules/list-wsets 2>/dev/null)" &&
                current="$(python3 -c '
import json
import sys

index = int(sys.argv[1])
group = next(item for item in json.load(sys.stdin)
             if item.get("index") == index)
workspace = group.get("workspace", {})
print("{},{}".format(workspace.get("x", -1), workspace.get("y", -1)))
' "$group_index" <<<"$groups")" && [[ "$current" == "$expected" ]]; then
                return 0
            fi
            sleep 0.1
        done
        return 1
    }

    target="$target_x,$target_y"
    original="$original_x,$original_y"
    if ! wayfire_ipc vswitch/set-workspace \
        "{\"x\":$target_x,\"y\":$target_y,\"output-id\":$output_id}" >/dev/null ||
        ! wait_for_position "$target"; then
        echo "Panel workspace did not switch to $target" >&2
        wayfire_ipc vswitch/set-workspace \
            "{\"x\":$original_x,\"y\":$original_y,\"output-id\":$output_id}" \
            >/dev/null 2>&1 || true
        return 1
    fi
    echo "Panel workspace switched from $original to $target"

    if ! wayfire_ipc vswitch/set-workspace \
        "{\"x\":$original_x,\"y\":$original_y,\"output-id\":$output_id}" >/dev/null ||
        ! wait_for_position "$original"; then
        echo "Failed to restore original workspace $original" >&2
        return 1
    fi
    echo "Restored original workspace $original"
}

launch_window_scenario() {
    local name="$1"
    local app_pattern="$2"
    shift 2
    local output="$TEST_HOME/$name.log"

    command -v "$1" >/dev/null || {
        echo "$1 is not available in PATH" >&2
        return 1
    }
    "$@" >"$output" 2>&1 &
    TEST_APP_PIDS+=("$!")
    if wait_for_view "$app_pattern"; then
        return 0
    fi
    if [[ -s "$output" ]]; then
        echo "Launch output ($name):" >&2
        sed -n '1,30p' "$output" >&2
    fi
    return 1
}

run_caja_scenario() {
    local folder="$TEST_HOME/caja-scenario-$SESSION_PID"
    mkdir -p "$folder"
    launch_window_scenario caja "caja-scenario-$SESSION_PID" \
        caja --no-desktop --browser "$folder"
}

run_terminal_scenario() {
    launch_window_scenario terminal terminal nexaris-terminal --disable-factory
}

run_control_center_scenario() {
    launch_window_scenario control-center control nexaris-control-center
}

start_settings_daemon_for_tests() {
    local owner attempt daemon="$STAGE/libexec/nexaris-settings-daemon"

    for ((attempt = 0; attempt < 20; attempt++)); do
        owner="$(gdbus call --session \
            --dest org.freedesktop.DBus \
            --object-path /org/freedesktop/DBus \
            --method org.freedesktop.DBus.NameHasOwner org.nexaris.SettingsDaemon \
            2>/dev/null || true)"
        [[ "$owner" == "(true,)" ]] && return 0
        if ((attempt == 0)); then
            [[ -x "$daemon" ]] || {
                echo "Staged nexaris-settings-daemon is not executable: $daemon" >&2
                return 1
            }
            # The private headless session does not autostart the settings daemon.
            "$daemon" >"$TEST_HOME/settings-daemon.log" 2>&1 &
            TEST_APP_PIDS+=("$!")
        fi
        sleep 0.5
    done

    echo "nexaris-settings-daemon did not acquire its D-Bus name" >&2
    if [[ -s "$TEST_HOME/settings-daemon.log" ]]; then
        sed -n '1,30p' "$TEST_HOME/settings-daemon.log" >&2
    fi
    return 1
}

run_gtk4_apps_scenario() {
    local folder="$TEST_HOME/caja-settings-$SESSION_PID"
    local failures=0
    mkdir -p "$folder"

    start_settings_daemon_for_tests || return 1
    launch_window_scenario accessibility accessibility nexaris-accessibility || failures=1
    launch_window_scenario menu "main menu" mozo || failures=1
    launch_window_scenario display-properties "monitor preferences" nexaris-display-properties || failures=1
    # capplets/keyboard was dropped from the GTK4 tree; only run it if a
    # staged binary is actually installed. Check $STAGE explicitly: a stale
    # pre-port binary left in /usr/bin must not satisfy the guard.
    if [[ -x "$STAGE/bin/nexaris-keyboard-properties" ]]; then
        launch_window_scenario keyboard-properties "keyboard preferences" "$STAGE/bin/nexaris-keyboard-properties" || failures=1
    else
        echo "SKIP: nexaris-keyboard-properties is not installed"
    fi
    launch_window_scenario mouse-properties "mouse preferences" nexaris-mouse-properties || failures=1
    launch_window_scenario appearance-properties "appearance preferences" nexaris-appearance-properties || failures=1
    launch_window_scenario keybinding-properties "keyboard shortcuts" nexaris-keybinding-properties || failures=1
    # nexaris-window-properties was a marco capplet; marco was removed from
    # the workspace, so only run it if a staged binary is actually installed.
    if [[ -x "$STAGE/bin/nexaris-window-properties" ]]; then
        launch_window_scenario window-properties "window preferences" "$STAGE/bin/nexaris-window-properties" || failures=1
    else
        echo "SKIP: nexaris-window-properties is not installed"
    fi
    launch_window_scenario notification-properties notification nexaris-notification-properties || failures=1
    launch_window_scenario network-properties "network proxy" nexaris-network-properties || failures=1
    if [[ -x "$STAGE/bin/nexaris-system-info" ]]; then
        launch_window_scenario system-info "system information" "$STAGE/bin/nexaris-system-info" || failures=1
    else
        echo "SKIP: nexaris-system-info is not installed"
    fi
    launch_window_scenario default-applications "preferred applications" nexaris-default-applications-properties || failures=1
    launch_window_scenario about-me about nexaris-about-me || failures=1
    launch_window_scenario assistive-technology "assistive technologies preferences" nexaris-at-properties || failures=1
    launch_window_scenario time-admin "time and date manager" nexaris-time-admin || failures=1
    launch_window_scenario caja-settings file caja-file-management-properties || failures=1
    launch_window_scenario caja-window-settings "caja-settings-$SESSION_PID" caja --no-desktop --browser "$folder" || failures=1
    return "$failures"
}

run_scenario() {
    local name="$1"
    local runner="$2"
    if "$runner"; then
        echo "PASS: $name"
        return 0
    fi
    echo "FAIL: $name" >&2
    return 1
}

# wayfire's [autostart] session line runs `nexaris-session; killall wayfire`.
# Run the compositor under a private session bus; everything it spawns
# inherits the staged PATH/LD_LIBRARY_PATH above.
# at-spi-bus-launcher is started explicitly because the private bus has
# no systemd --user instance, so dbus activation of org.a11y.Bus fails
# with "Failed to execute program org.a11y.Bus: Permission denied".
# Set NO_AT_BRIDGE=1 to skip it: the at-spi bus repeatedly tries (and
# fails) to reach org.freedesktop.systemd1 on the private bus, which
# floods the log; GTK apps then simply run without accessibility.
# Not exec'd so the EXIT trap can clean up TEST_HOME afterwards.
# setsid puts the session in its own process group so the signal traps
# below can kill wayfire and everything it spawned (nexaris--session,
# nexaris--panel, applets) — a bare `timeout` TERM would otherwise orphan
# them and leak TEST_HOME.
setsid dbus-run-session -- bash -c '
    printf "%s\n" "$DBUS_SESSION_BUS_ADDRESS" > "$2"
    if [ -z "${NO_AT_BRIDGE:-}" ]; then
        for p in /usr/libexec/at-spi-bus-launcher /usr/lib/at-spi-bus-launcher; do
            if [ -x "$p" ]; then "$p" & break; fi
        done
    fi
    exec nexaris-compositor -c "$1"
' _ "$XDG_CONFIG_HOME/Nexaris/wayfire/wayfire.ini" "$TEST_HOME/dbus-address" \
    >"$TEST_HOME/wayfire.log" 2>&1 &
SESSION_PID=$!

# setsid may fork, so the launcher PID can disappear while wayfire keeps
# running; track the session by its command line instead. The compositor's
# own "nexaris-compositor -c ..." cmdline only exists after the setsid → dbus-run-session
# → bash -c → exec chain finishes, so matching it alone makes wait_for_session
# declare a startup failure (and SIGTERM the compositor mid-launch) whenever
# it polls inside that window. dbus-run-session keeps the dbus-address path
# in its argv for the whole session, so it covers the pre-exec window too.
nexaris_compositor_running() {
    pgrep -f "nexaris-compositor -c $XDG_CONFIG_HOME/Nexaris/wayfire/wayfire.ini" >/dev/null 2>&1 ||
        pgrep -f "$TEST_HOME/dbus-address" >/dev/null 2>&1
}

stop_wayfire() {
    kill -TERM -- -"$SESSION_PID" 2>/dev/null || true
    pkill -TERM -f "nexaris-compositor -c $XDG_CONFIG_HOME/Nexaris/wayfire/wayfire.ini" 2>/dev/null || true
}

# Forward termination to the session's process group, then let the EXIT
# trap remove TEST_HOME. `timeout` sends TERM to this script only.
trap 'stop_wayfire; exit 130' INT TERM HUP

if [[ "$RUN_TESTS" == true ]]; then
    failures=0
    if ! wait_for_session; then
        failures=1
    else
        case "$TEST_SCENARIO" in
            all)
                scenarios=(workspaces caja terminal control-center gtk4-apps)
                ;;
            *)
                scenarios=("$TEST_SCENARIO")
                ;;
        esac
        for scenario in "${scenarios[@]}"; do
            case "$scenario" in
                workspaces) runner=run_workspaces_scenario ;;
                caja) runner=run_caja_scenario ;;
                terminal) runner=run_terminal_scenario ;;
                control-center) runner=run_control_center_scenario ;;
                gtk4-apps) runner=run_gtk4_apps_scenario ;;
            esac
            run_scenario "$scenario" "$runner" || failures=$((failures + 1))
        done
    fi

    stop_test_processes
    stop_wayfire
    for ((attempt = 0; attempt < 50; attempt++)); do
        nexaris_compositor_running || break
        sleep 0.1
    done
    if [[ "$failures" -eq 0 ]]; then
        echo "All Wayland scenarios passed"
        exit 0
    fi
    echo "Wayland scenario tests failed: $failures failure(s)" >&2
    echo "Wayfire log (last 40 lines):" >&2
    tail -n 40 "$TEST_HOME/wayfire.log" >&2
    exit 1
fi

# wayfire is spawned asynchronously through setsid/dbus-run-session, so it
# may not be visible to pgrep yet. Wait briefly for it to appear before
# entering the run loop, otherwise this script would exit immediately and
# the EXIT trap would delete TEST_HOME out from under the compositor.
for ((attempt = 0; attempt < 100; attempt++)); do
    nexaris_compositor_running && break
    sleep 0.2
done
while nexaris_compositor_running; do sleep 1; done
