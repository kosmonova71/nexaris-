#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="/usr"
DRY_RUN=false
KEEP_GOING=false

usage() {
    cat <<'EOF'
Usage: ./uninstall.sh [options]

Uninstalls the local Nexaris desktop projects previously installed by install.sh.

Options:
  --prefix PATH          Installation prefix (default: /usr)
  --dry-run              Print commands without uninstalling
  --keep-going           Continue after a failure
  -h, --help             Show this help
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix) PREFIX="$2"; shift 2 ;;
        --prefix=*) PREFIX="${1#*=}"; shift ;;
        --dry-run) DRY_RUN=true; shift ;;
        --keep-going) KEEP_GOING=true; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage; exit 1 ;;
    esac
done

run() {
    if [[ "$DRY_RUN" == true ]]; then
        printf '  %q' "$@"
        printf '\n'
    else
        "$@"
    fi
}

status=0
for dir in "$SCRIPT_DIR"/*-master; do
    [[ -d "$dir" ]] || continue
    bdir="$dir/builddir_installer"
    if [[ -d "$bdir" ]]; then
        echo "==> Uninstalling $dir"
        if [[ -f "$bdir/build.ninja" ]] && command -v ninja >/dev/null 2>&1; then
            (cd "$bdir" && run ninja uninstall) || { status=1; [[ "$KEEP_GOING" == true ]] || exit 1; }
        else
            echo "  (no build.ninja, skipping)" >&2
        fi
    fi
done

# Refresh caches
if [[ "$DRY_RUN" == false ]]; then
    command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$PREFIX/share/applications" 2>/dev/null || true
    command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f "$PREFIX/share/icons/hicolor" 2>/dev/null || true
    command -v ldconfig >/dev/null 2>&1 && ldconfig 2>/dev/null || true
fi

exit $status
