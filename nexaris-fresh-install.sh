#!/usr/bin/env bash
set -euo pipefail

MODE=dry-run
PREFIX=/usr
CLEAR_SESSION=1
RESTART_GDM=0
YES=0
BACKUP_ROOT=/var/backups
SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)

usage() {
    cat <<EOF
Usage: ./nexaris-fresh-install.sh [options]

Default is a dry run. Use --apply to perform the clean reinstall (run via sudo).

Options:
  --apply              Perform removal, session cleanup, and reinstall
  --dry-run            Print the plan without changing anything (default)
  --prefix PATH        Install prefix for the new build (default: /usr)
  --no-session-clean   Keep current session state
  --restart-gdm        Stop/start GDM after the install to refresh the login screen
  --yes                Skip confirmation prompts
  -h, --help           Show this help
EOF
}

log() {
    printf '\n==> %s\n' "$*"
}

warn() {
    printf 'WARNING: %s\n' "$*" >&2
}

run() {
    if [[ "$MODE" == dry-run ]]; then
        printf '  +'
        printf ' %q' "$@"
        printf '\n'
    else
        "$@"
    fi
}

confirm() {
    [[ "$YES" == true ]] && return 0
    local answer
    read -r -p "$1 [type YES to continue] " answer || true
    [[ "$answer" == "YES" ]]
}

collect_candidates() {
    local out=$1
    {
        python3 - "$SCRIPT_DIR" <<'PY'
import glob
import json
import os
import sys

root = sys.argv[1]
seen = set()
for manifest in glob.glob(os.path.join(root, "*/builddir_installer/meson-info/intro-installed.json")):
    try:
        with open(manifest) as handle:
            data = json.load(handle)
    except Exception:
        continue
    for _source, destination in data.items():
        if destination.startswith("/usr/"):
            seen.add(destination)
for path in sorted(seen):
    if os.path.lexists(path):
        print(path)
PY
        find /usr -xdev \( \
            -iname '*nexaris*' -o \
            -iname 'mozo*' -o \
            -iname 'caja*' -o \
            -iname 'libmatemixer*' -o \
            -iname 'libmatekbd*' -o \
            -path '*/mate-common/*' -o \
            -path '*/aclocal/mate-*.m4' -o \
            -path '*/share/applications/mate-*.desktop' -o \
            -path '*/share/xsessions/mate*.desktop' -o \
            -path '*/share/wayland-sessions/mate*.desktop' \
        \) -print 2>/dev/null
        for path in \
            /usr/share/glib-2.0/schemas/gschemas.compiled \
            /usr/share/icons/hicolor/icon-theme.cache; do
            if [[ -e "$path" ]]; then printf '%s\n' "$path"; fi
        done
    } | sort -u > "$out" || true
}

filter_orphans() {
    local in=$1
    local out=$2
    python3 - "$in" "$out" <<'PY'
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

source, destination = sys.argv[1], sys.argv[2]
paths = [line.rstrip("\n") for line in open(source) if line.strip()]

def is_owned(path):
    result = subprocess.run(
        ["rpm", "-qf", "--qf", "%{NAME}", path],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    return result.returncode == 0

with ThreadPoolExecutor(max_workers=16) as pool:
    keep = [path for path, owned in zip(paths, pool.map(is_owned, paths)) if not owned]

with open(destination, "w") as handle:
    for path in keep:
        handle.write(path + "\n")
PY
}

backup_list() {
    local list=$1
    local destination=$2
    [[ -s "$list" ]] || return 0
    tar -cf "$destination" -T "$list" 2>/dev/null
}

remove_list() {
    local list=$1
    local count=0
    local path
    while IFS= read -r path; do
        [[ -n "$path" ]] || continue
        if [[ -d "$path" && ! -L "$path" ]]; then
            rm -rf -- "$path"
        else
            rm -f -- "$path"
        fi
        count=$((count + 1))
    done < "$list"
    log "Removed $count paths"
}

clean_session_state() {
    local backup=$1
    local user=${SUDO_USER:-}
    local home=
    local list
    list=$(mktemp)
    if [[ -n "$user" && "$user" != "root" ]]; then
        home=$(getent passwd "$user" | cut -d: -f6)
    fi
    if [[ -n "$home" ]]; then
        {
            for path in \
                "$home/.local/share/gnome-shell/application_state" \
                "$home/.local/share/gnome-shell/session.gvdb" \
                "$home/.config/mate/wayfire/wayfire.ini"; do
                [[ -e "$path" ]] && printf '%s\n' "$path"
            done
            find "$home/.local/share/xsessions" "$home/.local/share/wayland-sessions" \
                -maxdepth 1 -type f 2>/dev/null
            find "$home/.cache/gdm" "$home/.cache/gnome-shell" \
                -mindepth 1 2>/dev/null
        } | sort -u > "$list"
        backup_list "$list" "$backup/session-state.tar" || return 1
        while IFS= read -r path; do
            [[ -n "$path" ]] || continue
            if [[ -d "$path" && ! -L "$path" ]]; then
                rm -rf -- "$path"
            else
                rm -f -- "$path"
            fi
        done < "$list"
    else
        warn "Could not determine the original user; skipping per-user session cleanup"
    fi
    rm -f "$list"

    if [[ "$RESTART_GDM" == 1 && -d /var/lib/gdm/seat0 ]]; then
        mkdir -p "$backup/gdm-seat0"
        cp -a /var/lib/gdm/seat0/. "$backup/gdm-seat0/" 2>/dev/null || true
        systemctl stop gdm 2>/dev/null || true
        find /var/lib/gdm/seat0 -mindepth 1 -delete 2>/dev/null || true
        systemctl start gdm 2>/dev/null || true
    fi
}

clean_build_dirs() {
    log "Cleaning build directories and staged install"
    find "$SCRIPT_DIR" -maxdepth 2 -type d \( -name 'builddir_*' -o -name 'build-*' \) \
        -prune -exec rm -rf {} + 2>/dev/null || true
    rm -rf "$SCRIPT_DIR/stage" 2>/dev/null || true
    local mate_ws="$SCRIPT_DIR/../MATE"
    if [[ -e "$mate_ws" ]]; then
        if tar -cf "$backup/old-mate-workspace.tar" -C "$(dirname "$mate_ws")" "$(basename "$mate_ws")" 2>/dev/null; then
            rm -rf -- "$mate_ws"
        else
            warn "Could not back up $mate_ws; leaving it in place"
        fi
    fi
}

run_install() {
    log "Building and installing Nexaris to $PREFIX"
    if [[ "$EUID" -eq 0 ]]; then
        local user=${SUDO_USER:-}
        [[ -n "$user" ]] || {
            warn "Run via sudo so the build runs as the original user"
            return 1
        }
        runuser -u "$user" -- bash -c 'cd "$1" && ./install.sh --prefix="$2"' \
            _ "$SCRIPT_DIR" "$PREFIX" 2>&1 | tee "$backup/install.log"
    else
        (
            cd "$SCRIPT_DIR" && ./install.sh --prefix="$PREFIX"
        ) 2>&1 | tee "$backup/install.log"
    fi
}

verify_install() {
    local ok=1
    [[ -x "$PREFIX/bin/startnexariswayland" ]] || {
        warn "Missing $PREFIX/bin/startnexariswayland"
        ok=0
    }
    [[ -f "$PREFIX/share/wayland-sessions/nexaris-wayland.desktop" ]] || {
        warn "Missing Nexaris session entry"
        ok=0
    }
    if compgen -G "$PREFIX/share/wayland-sessions/nexaris-debug*.desktop" >/dev/null; then
        warn "Debug session entries are still present"
        ok=0
    fi
    [[ -f "$PREFIX/share/glib-2.0/schemas/gschemas.compiled" ]] || {
        warn "Missing compiled GSettings schema cache"
        ok=0
    }
    [[ "$ok" == 1 ]] && log "Verification passed"
    return $((1 - ok))
}

main() {
    while (($#)); do
        case "$1" in
            --apply) MODE=apply; shift ;;
            --dry-run) MODE=dry-run; shift ;;
            --prefix) PREFIX=$2; shift 2 ;;
            --prefix=*) PREFIX=${1#*=}; shift ;;
            --no-session-clean) CLEAR_SESSION=0; shift ;;
            --restart-gdm) RESTART_GDM=1; shift ;;
            --yes) YES=1; shift ;;
            -h|--help) usage; exit 0 ;;
            *) printf 'Unknown option: %s\n' "$1" >&2; usage >&2; exit 1 ;;
        esac
    done

    if [[ "$MODE" == apply ]]; then
        [[ "$EUID" -eq 0 ]] || {
            printf 'Apply mode must be run with sudo: sudo ./nexaris-fresh-install.sh --apply\n' >&2
            exit 1
        }
        [[ -n "${SUDO_USER:-}" ]] || {
            printf 'Apply mode must be run via sudo so the build user can be detected\n' >&2
            exit 1
        }
    fi

    local stamp backup candidates orphans count
    stamp=$(date +%Y%m%d-%H%M%S)
    backup="$BACKUP_ROOT/nexaris-fresh-install-$stamp"
    candidates=$(mktemp)
    orphans=$(mktemp)
    trap 'rm -f "${candidates:-}" "${orphans:-}"' EXIT

    if [[ "$MODE" == apply ]]; then
        install -d "$backup"
        rpm -qa > "$backup/packages.txt" 2>/dev/null || true
    fi

    log "Collecting installed Nexaris/Caja files"
    collect_candidates "$candidates"
    log "Filtering RPM-owned files"
    filter_orphans "$candidates" "$orphans"
    count=$(wc -l < "$orphans")
    log "Found $count unowned Nexaris/Caja paths to remove"

    if [[ "$count" -gt 0 ]]; then
        log "Examples:"
        head -30 "$orphans" | sed 's/^/  /'
        if [[ "$count" -gt 30 ]]; then
            printf '  ... and %d more\n' "$((count - 30))"
        fi
    fi

    if [[ "$MODE" == dry-run ]]; then
        log "DRY RUN: no changes made"
        log "Backup would be: $backup"
        log "Build directories and stage/ would be removed"
        if [[ "$CLEAR_SESSION" == 1 ]]; then
            log "Session state would be cleared"
        else
            log "Session state would be kept"
        fi
        log "Reinstall command: ./install.sh --prefix=$PREFIX"
        if [[ "$RESTART_GDM" == 1 ]]; then
            log "GDM would be restarted"
        else
            log "GDM would not be restarted; restart it manually to refresh the login screen"
        fi
        exit 0
    fi

    confirm "This removes the old /usr Nexaris/Caja install, clears session state, and rebuilds" || exit 1

    backup_list "$orphans" "$backup/orphans.tar" || {
        warn "Failed to create the backup; aborting without removing anything"
        exit 1
    }
    if [[ "$CLEAR_SESSION" == 1 ]]; then
        clean_session_state "$backup" || exit 1
    fi
    remove_list "$orphans"
    clean_build_dirs
    run_install
    verify_install
    if [[ "$RESTART_GDM" == 1 ]]; then
        log "Starting GDM"
        systemctl start gdm 2>/dev/null || systemctl restart gdm 2>/dev/null || true
        log "GDM started; log out/in or reboot to select the Nexaris session"
    fi
    log "Done. Backup: $backup"
}

main "$@"