#!/usr/bin/env bash
# run-mate.sh — launch a MATE Wayland session from the terminal.
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
source "$ROOT/mate-env.sh"
export WAYFIRE_PLUGIN_PATH="$ROOT/local-rpms/usr/lib64/wayfire"
export WAYFIRE_PLUGIN_XML_PATH="$ROOT/stage/usr/share/wayfire/metadata"
export WAYFIRE_DEFAULT_CONFIG_BACKEND="$ROOT/local-rpms/usr/lib64/wayfire/libdefault-config-backend.so"
fusermount3 -u /run/user/"${UID}"/gvfs 2>/dev/null || true
export XDG_SESSION_TYPE=wayland
export XDG_CURRENT_DESKTOP=MATE
export NO_AT_BRIDGE=1
export GVFS_DISABLE_FUSE=1
export GIO_USE_VFS=local
export GTK_USE_PORTAL=0
exec dbus-run-session -- wayfire -c "$HOME/.config/mate/wayfire/wayfire.ini"
