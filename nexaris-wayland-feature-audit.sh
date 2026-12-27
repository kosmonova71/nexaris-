#!/usr/bin/env bash
# Nexaris Wayland Compositor Feature Audit
# Fedora-oriented, read-only by default. Creates a report and optional scaffold.
set -Eeuo pipefail

VERSION="0.1.0"
DRY_RUN=0
CREATE_SCAFFOLD=0
ROOT="${HOME}/nexaris"
OUT="${HOME}/nexaris-wayland-audit-$(date +%Y%m%d-%H%M%S)"
ROLLBACK=0

usage() {
  cat <<'EOF'
Usage: nexaris-wayland-feature-audit.sh [options]
  --root PATH          Nexaris source root (default: ~/nexaris)
  --out PATH           Report directory
  --dry-run            Print planned writes; do not create files
  --scaffold           Create a starter project layout in ROOT
  --rollback           Remove only the scaffold created by this script (requires manifest)
  -h, --help           Show help

Audit commands are read-only. Scaffold creation never overwrites existing files.
EOF
}
while (($#)); do
  case "$1" in
    --root) ROOT="${2:?Missing path}"; shift 2 ;;
    --out) OUT="${2:?Missing path}"; shift 2 ;;
    --dry-run) DRY_RUN=1; shift ;;
    --scaffold) CREATE_SCAFFOLD=1; shift ;;
    --rollback) ROLLBACK=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
done

write_file() {
  local path="$1"; shift
  if [[ -e "$path" ]]; then
    echo "SKIP (already exists): $path"
  elif (( DRY_RUN )); then
    echo "WOULD CREATE: $path"
  else
    mkdir -p "$(dirname "$path")"
    cat > "$path" <<< "$*"
    echo "CREATED: $path"
  fi
}

if (( ROLLBACK )); then
  manifest="$ROOT/.nexaris-audit-scaffold-manifest"
  [[ -f "$manifest" ]] || { echo "No scaffold manifest found at $manifest"; exit 1; }
  while IFS= read -r f; do
    [[ -n "$f" ]] && rm -f -- "$f"
  done < "$manifest"
  rm -f "$manifest"
  echo "Removed files listed in scaffold manifest. Directories were left intact."
  exit 0
fi

mkdir -p "$OUT"
report="$OUT/audit.txt"
{
  echo "Nexaris Wayland Compositor Feature Audit v$VERSION"
  echo "Date: $(date --iso-8601=seconds)"
  echo "Host: $(hostnamectl --static 2>/dev/null || hostname)"
  echo "OS: $(grep -E '^(NAME|VERSION|VERSION_ID)=' /etc/os-release 2>/dev/null | tr '\n' ' ')"
  echo "Source root: $ROOT"
  echo
  echo "=== Installed versions ==="
  for pkg in wayfire wlroots wlroots0.19 gtk4 gdm; do
    rpm -q "$pkg" 2>&1 || true
  done
  wayfire --version 2>&1 || true
  echo
  echo "=== Wayland / session environment ==="
  env | grep -E '^(WAYLAND_DISPLAY|XDG_SESSION_TYPE|XDG_CURRENT_DESKTOP|XDG_SESSION_DESKTOP|DESKTOP_SESSION|GDK_BACKEND)=' || true
  echo
  echo "=== Protocol XML locations ==="
  for d in /usr/share/wayland-protocols /usr/share/wayfire/metadata \
           /usr/share/wlroots /usr/include/wlroots*; do
    [[ -e "$d" ]] && { echo "--- $d"; find "$d" -maxdepth 3 -type f \( -name '*.xml' -o -name '*.h' \) 2>/dev/null | sort; }
  done
  echo
  echo "=== Wayfire plugin inventory ==="
  find /usr/lib64/wayfire /usr/lib/wayfire /usr/share/wayfire \
       -maxdepth 3 -type f 2>/dev/null | sort || true
  echo
  echo "=== Relevant installed packages ==="
  rpm -qa | grep -Ei 'wayfire|wlroots|wayland|sway|labwc|kwin|mutter|gnome-shell|gtk4|xdg-desktop-portal' | sort || true
  echo
  echo "=== Source-tree hints ==="
  if [[ -d "$ROOT" ]]; then
    find "$ROOT" -maxdepth 4 -type f \( -name 'meson.build' -o -name '*.xml' -o -name '*.ini' -o -name 'README*' \) 2>/dev/null | sort | head -500
  else
    echo "Source root does not exist: $ROOT"
  fi
  echo
  echo "=== Feature audit checklist ==="
  cat <<'CHECK'
[ ] Output management (zwlr_output_manager_v1 / ext-output-management)
[ ] Session lock (ext-session-lock-v1)
[ ] Screencopy (zwlr_screencopy_manager_v1)
[ ] Screen capture / image copy protocols
[ ] Foreign toplevel / task switching
[ ] Data control / clipboard
[ ] Primary selection
[ ] Relative pointer / pointer constraints
[ ] Tablet / gestures / input method
[ ] XDG activation and window management
[ ] Color management / HDR
[ ] Security context / sandbox integration
[ ] XDG desktop portals and PipeWire
[ ] Multi-monitor hotplug, scale, rotation, mixed refresh
[ ] Suspend/resume and lock recovery
CHECK
} > "$report"

echo "Audit report: $report"

if (( CREATE_SCAFFOLD )); then
  manifest="$ROOT/.nexaris-audit-scaffold-manifest"
  files=(
    "$ROOT/nexaris-compositor/README.md"
    "$ROOT/nexaris-compositor/protocol-extensions/README.md"
    "$ROOT/nexaris-compositor/display-management/README.md"
    "$ROOT/nexaris-compositor/session-lock/README.md"
    "$ROOT/nexaris-wayland-services/README.md"
    "$ROOT/nexaris-wayland-services/display-service/README.md"
    "$ROOT/nexaris-wayland-services/session-service/README.md"
    "$ROOT/nexaris-shell-gtk4/README.md"
    "$ROOT/docs/wayland-feature-matrix.md"
  )
  if (( ! DRY_RUN )); then : > "$manifest"; fi
  for f in "${files[@]}"; do
    case "$f" in
      */wayland-feature-matrix.md)
        content=$'# Nexaris Wayland Feature Matrix\n\nTrack each item as: Native / Missing / Extractable / Backport / New implementation.\n\n| Feature | Wayfire | wlroots | Candidate source | Nexaris status | Notes |\n|---|---|---|---|---|---|\n| Output management | Audit | Audit | Sway/KWin | Pending | |\n| Session lock | Audit | Audit | wlroots compositors | Pending | |\n| Screen capture | Audit | Audit | wlroots compositors | Pending | |\n| Foreign toplevel | Audit | Audit | wlroots compositors | Pending | |\n| Color management | Audit | Audit | KWin/Mutter | Pending | |\n| Security context | Audit | Audit | wlroots compositors | Pending | |\n| Desktop portals | Audit | N/A | GNOME/KDE | Pending | |\n'
        ;;
      *)
        content=$'# Nexaris Wayland enhancement area\n\nThis directory is a planning scaffold. Do not copy compositor code here until its license, dependencies, protocol version, and compatibility with the installed Wayfire/wlroots branch have been checked.\n'
        ;;
    esac
    if [[ ! -e "$f" ]]; then
      write_file "$f" "$content"
      (( ! DRY_RUN )) && echo "$f" >> "$manifest"
    else
      echo "SKIP (already exists): $f"
    fi
  done
  echo "Scaffold complete. Rollback uses: $0 --root '$ROOT' --rollback"
fi
