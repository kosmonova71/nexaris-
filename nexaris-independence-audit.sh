#!/usr/bin/env bash
# Nexaris DE Independence Audit — Fedora 45+
# Read-only: does not uninstall packages or modify system configuration.
# Usage: bash nexaris-independence-audit.sh [report-directory]
set -uo pipefail

REPORT_DIR="${1:-$HOME/nexaris/audit-results}"
mkdir -p "$REPORT_DIR" || { echo "Cannot create report directory: $REPORT_DIR" >&2; exit 1; }
STAMP="$(date +%Y%m%d-%H%M%S)"
REPORT="$REPORT_DIR/nexaris-independence-$STAMP.txt"
TMP="$(mktemp)"
trap 'rm -f "$TMP"' EXIT

PASS=0 WARN=0 FAIL=0
section() { printf '\n\n===== %s =====\n' "$1" | tee -a "$REPORT"; }
check() {
    local status="$1" title="$2" detail="${3:-}"
    printf '[%s] %s\n' "$status" "$title" | tee -a "$REPORT"
    [[ -n "$detail" ]] && printf '      %s\n' "$detail" | tee -a "$REPORT"
    case "$status" in PASS) ((PASS+=1));; WARN) ((WARN+=1));; FAIL) ((FAIL+=1));; esac
}
run_cmd() {
    local label="$1"; shift
    printf '\n--- %s ---\n' "$label" | tee -a "$REPORT"
    if command -v "$1" >/dev/null 2>&1; then
        "$@" 2>&1 | tee -a "$REPORT" || true
    else
        printf 'Command unavailable: %s\n' "$1" | tee -a "$REPORT"
    fi
}
file_check() {
    local path="$1" label="$2"
    if [[ -e "$path" ]]; then check PASS "$label exists" "$path"
    else check WARN "$label not found" "$path"; fi
}

{
    echo "NEXARIS DE INDEPENDENCE AUDIT"
    echo "Timestamp: $(date --iso-8601=seconds)"
    echo "Host: $(hostname)"
    echo "User: $(id -un) (UID $(id -u))"
    echo "OS: $(cat /etc/fedora-release 2>/dev/null || cat /etc/os-release | head -2)"
    echo "Kernel: $(uname -r)"
    echo "Audit mode: READ-ONLY"
} | tee "$REPORT"

section "1. Active desktop/session identity"
for var in XDG_SESSION_TYPE XDG_CURRENT_DESKTOP XDG_SESSION_DESKTOP WAYLAND_DISPLAY DISPLAY XDG_CONFIG_HOME; do
    printf '%s=%s\n' "$var" "${!var-<unset>}" | tee -a "$REPORT"
done
[[ "${XDG_SESSION_TYPE:-}" == wayland ]] && check PASS "Session is Wayland" || check WARN "Session is not identified as Wayland" "${XDG_SESSION_TYPE:-unset}"
[[ "${XDG_CURRENT_DESKTOP:-}" == *Nexaris* ]] && check PASS "Current desktop identifies Nexaris" "$XDG_CURRENT_DESKTOP" || check WARN "Current desktop string does not identify Nexaris" "${XDG_CURRENT_DESKTOP:-unset}"
[[ "${XDG_SESSION_DESKTOP:-}" == *nexaris* ]] && check PASS "Session desktop ID is Nexaris" "$XDG_SESSION_DESKTOP" || check WARN "Session desktop ID is not Nexaris-specific" "${XDG_SESSION_DESKTOP:-unset}"

section "2. Compositor and display state"
if pgrep -a -x wayfire | tee -a "$REPORT"; then
    check PASS "Wayfire process found"
else
    check FAIL "Wayfire process not found"
fi
run_cmd "Wayfire version" wayfire --version
run_cmd "Output inventory (wlr-randr)" wlr-randr
run_cmd "Wayfire IPC output listing" wayfire-msg get_outputs
run_cmd "Wayland protocol inventory (if installed)" wayland-info

section "3. Session registration and Nexaris configuration"
file_check /usr/share/wayland-sessions/nexaris-wayland.desktop "Nexaris Wayland session file"
file_check /usr/share/wayland-sessions/nexaris.desktop "Alternate Nexaris session file"
file_check "$HOME/.config/Nexaris/wayfire/wayfire.ini" "Nexaris Wayfire config"
file_check "$HOME/.config/nexaris/wayfire.ini" "Lowercase Nexaris Wayfire config"
file_check "$HOME/nexaris" "Nexaris project directory"
if [[ -d /usr/share/wayland-sessions ]]; then
    grep -HnE '^(Name|Comment|Exec|TryExec|DesktopNames)=' /usr/share/wayland-sessions/*.desktop 2>/dev/null | tee -a "$REPORT" || true
fi

section "4. Relevant running processes"
ps -eo pid,ppid,comm,args --width 240 | grep -Ei 'wayfire|nexaris|mate|gnome|marco|mutter|caja|panel' | grep -v grep | tee -a "$REPORT" || true
if pgrep -a -f 'mate-session|mate-settings-daemon|mate-panel|marco|caja' > "$TMP"; then
    check WARN "MATE-related processes are running" "$(tr '\n' ' ' < "$TMP")"
else
    check PASS "No common MATE desktop processes detected"
fi
if pgrep -a -f 'gnome-session|gnome-shell|mutter' > "$TMP"; then
    check WARN "GNOME shell/session processes are running" "$(tr '\n' ' ' < "$TMP")"
else
    check PASS "No common GNOME shell/session processes detected"
fi

section "5. User services and autostart references"
run_cmd "User systemd services" systemctl --user --no-pager --type=service --state=running
run_cmd "User systemd service files mentioning MATE/GNOME/Nexaris" bash -c "grep -RilE 'mate|gnome|nexaris' ~/.config/systemd/user /usr/lib/systemd/user 2>/dev/null | head -100"
run_cmd "Autostart desktop entries" bash -c "find ~/.config/autostart /etc/xdg/autostart -maxdepth 1 -type f -name '*.desktop' -print 2>/dev/null"

section "6. Installed desktop packages (inventory, not removal advice)"
if command -v rpm >/dev/null 2>&1; then
    rpm -qa | sort | grep -Ei '^(mate|gnome|nexaris|wayfire|wlroots|gtk[34]|gdk-pixbuf|libwnck|marco|caja)' | tee -a "$REPORT" || true
    MATE_PKGS="$(rpm -qa | grep -Ei '^(mate-session-manager|mate-panel|mate-settings-daemon|marco|caja|mate-desktop)' || true)"
    if [[ -n "$MATE_PKGS" ]]; then
        check WARN "MATE desktop packages remain installed" "$(echo "$MATE_PKGS" | tr '\n' ' ')"
    else
        check PASS "No core MATE desktop packages found by package-name filter"
    fi
else
    check WARN "rpm unavailable; package inventory skipped"
fi

section "7. GTK / Wayland tooling"
run_cmd "GTK4 version" pkg-config --modversion gtk4
run_cmd "GTK4 Wayland backend package flags" pkg-config --libs gtk4-wayland
run_cmd "Wayfire and wlroots package versions" rpm -q wayfire wlroots
run_cmd "Wayland tools" bash -c "command -v wayland-info; command -v wlr-randr; command -v wayfire-msg"
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists gtk4; then
    check PASS "GTK4 development/runtime metadata available via pkg-config"
else
    check WARN "GTK4 pkg-config metadata unavailable"
fi

section "8. Nexaris source/config scan for legacy identifiers"
SCAN_DIRS=()
[[ -d "$HOME/nexaris" ]] && SCAN_DIRS+=("$HOME/nexaris")
[[ -d "$HOME/.config/Nexaris" ]] && SCAN_DIRS+=("$HOME/.config/Nexaris")
if ((${#SCAN_DIRS[@]})); then
    printf 'Scanning: %s\n' "${SCAN_DIRS[*]}" | tee -a "$REPORT"
    # Limit to text/config/build files and avoid large generated/build trees.
    find "${SCAN_DIRS[@]}" -type f \
      \( -name '*.c' -o -name '*.h' -o -name '*.cpp' -o -name '*.py' -o -name '*.sh' \
         -o -name '*.ini' -o -name '*.conf' -o -name '*.desktop' -o -name '*.xml' \
         -o -name '*.json' -o -name '*.meson' -o -name 'meson.build' -o -name 'configure.ac' \) \
      -not -path '*/build/*' -not -path '*/_build/*' -print0 2>/dev/null |
      xargs -0 grep -nI -E 'mate-session|mate-settings-daemon|mate-panel|marco|org\.mate|MATE_DESKTOP|XDG_CURRENT_DESKTOP=MATE' 2>/dev/null |
      head -250 | tee -a "$REPORT" || true
    check WARN "Legacy MATE string scan completed" "Matches may be compatibility names, upstream identifiers, comments, or actual dependencies. Review manually."
else
    check WARN "Nexaris source/config directories not found for scan"
fi

section "9. Core independence notes"
echo "This audit checks observable indicators; it cannot prove architectural independence by itself." | tee -a "$REPORT"
echo "Protocol advertisement does not prove every client or feature works end-to-end." | tee -a "$REPORT"
echo "MATE/GNOME packages installed on Fedora are not automatically Nexaris runtime dependencies." | tee -a "$REPORT"
echo "Strong evidence requires clean-session testing and dependency/linkage checks of Nexaris components." | tee -a "$REPORT"

section "10. Summary"
printf 'PASS=%d WARN=%d FAIL=%d\n' "$PASS" "$WARN" "$FAIL" | tee -a "$REPORT"
echo "Report saved: $REPORT" | tee -a "$REPORT"
echo
echo "Audit finished. No packages, services, or configuration files were changed."
