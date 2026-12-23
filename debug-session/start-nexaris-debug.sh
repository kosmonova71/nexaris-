#!/bin/sh
# start-nexaris-debug.sh -- Debug launcher for bare-metal Wayfire testing.
#
# Mirrors the environment setup of startnexariswayland, then execs wayfire
# with whatever arguments the session desktop file passes (e.g. -d -c ini).

export XDG_SESSION_TYPE=wayland
[ -n "$XDG_CURRENT_DESKTOP" ] || export XDG_CURRENT_DESKTOP=Nexaris

if [ -z "$XDG_RUNTIME_DIR" ] || [ ! -d "$XDG_RUNTIME_DIR" ]; then
    runtime_dir="/tmp/${USER:-Nexaris}-runtime"
    mkdir -p "$runtime_dir" 2>/dev/null && chmod 700 "$runtime_dir"
    export XDG_RUNTIME_DIR="$runtime_dir"
fi

# TEST: disable dma-fence/explicit sync - xe KMD + wlroots atomic commits
# return EBUSY in bursts which can wedge the output.
export WLR_RENDER_NO_EXPLICIT_SYNC=1

sock_dir="$XDG_RUNTIME_DIR"
before=$(ls "$sock_dir" 2>/dev/null)

# This session runs the compositor without nexaris-session, so nothing
# exports WAYLAND_DISPLAY into the D-Bus activation environment and every
# bus-activated GUI app (settings-daemon, etc.) fails with
# "Failed to open display".  Start wayfire, wait for its socket, then
# publish the environment ourselves.
wayfire "$@" &
wf_pid=$!

wayland_display=""
tries=0
while [ "$tries" -lt 200 ]; do
    kill -0 "$wf_pid" 2>/dev/null || break
    for s in "$sock_dir"/*; do
        [ -S "$s" ] || continue
        name="${s##*/}"
        case "$name" in
            *.lock|*.socket) continue ;;
        esac
        case " $before " in
            *" $name "*) continue ;;
        esac
        wayland_display="$name"
        break
    done
    [ -n "$wayland_display" ] && break
    tries=$((tries + 1))
    sleep 0.1 2>/dev/null || sleep 1
done

if [ -n "$wayland_display" ]; then
    export WAYLAND_DISPLAY="$wayland_display"
    dbus-update-activation-environment --systemd \
        WAYLAND_DISPLAY XDG_CURRENT_DESKTOP XDG_SESSION_TYPE 2>/dev/null \
    || dbus-update-activation-environment \
        WAYLAND_DISPLAY XDG_CURRENT_DESKTOP XDG_SESSION_TYPE 2>/dev/null \
    || true
fi

wait "$wf_pid"
