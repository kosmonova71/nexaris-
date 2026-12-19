
#!/usr/bin/env bash
#
# Nexaris DE - Legacy MATE Desktop Uninstaller
# Fedora 45
#
# Preserves:
#   GNOME / GDM
#   Wayfire
#   Nexaris GTK4 source and installation
#   libmate libraries and development components
#   User configuration
#
# Usage:
#   ./nexaris-remove-old-mate.sh
#   ./nexaris-remove-old-mate.sh --dry-run
#   ./nexaris-remove-old-mate.sh --remove
#

set -euo pipefail

MODE="preview"

case "${1:-}" in
    --dry-run) MODE="preview" ;;
    --remove)  MODE="remove" ;;
    *)
        echo "Usage: $0 [--dry-run | --remove]"
        exit 1
        ;;
esac

if [[ $EUID -ne 0 ]]; then
    echo "Run with sudo:"
    echo "sudo $0 $MODE"
    exit 1
fi

echo "======================================"
echo " Nexaris DE - Legacy MATE Uninstaller"
echo "======================================"
echo

# Legacy MATE desktop packages.
REMOVE_PATTERNS=(
    mate-session-manager
    mate-panel
    mate-control-center
    mate-screensaver
    mate-settings-daemon
    mate-terminal
    mate-notification-daemon
    mate-power-manager
    mate-media
    mate-user-guide
    mate-backgrounds
    mate-themes
    mate-icon-theme
    mate-desktop
    caja
    marco
)

PACKAGES=()

for pattern in "${REMOVE_PATTERNS[@]}"; do
    while IFS= read -r pkg; do
        [[ -n "$pkg" ]] && PACKAGES+=("$pkg")
    done < <(rpm -qa --qf '%{NAME}\n' "$pattern" 2>/dev/null || true)
done

# Remove duplicates.
mapfile -t PACKAGES < <(
    printf '%s\n' "${PACKAGES[@]}" | sort -u
)

echo "Legacy MATE packages detected:"
echo

if [[ ${#PACKAGES[@]} -eq 0 ]]; then
    echo "No matching legacy MATE packages found."
else
    printf '  %s\n' "${PACKAGES[@]}"
fi

echo
echo "Nexaris and GNOME protection:"
echo "  GNOME / GDM"
echo "  Wayfire"
echo "  Nexaris GTK4"
echo "  libmate development libraries"
echo "  User configuration"
echo

# Old session files.
SESSION_FILES=(
    /usr/share/wayland-sessions/mate-wayland.desktop
    /usr/share/xsessions/mate.desktop
)

echo "Legacy session files:"
for file in "${SESSION_FILES[@]}"; do
    if [[ -f "$file" ]]; then
        echo "  $file"
    fi
done

echo

if [[ "$MODE" == "preview" ]]; then
    echo "DRY RUN: Nothing has been removed."
    echo
    echo "To uninstall the detected packages:"
    echo "sudo $0 --remove"
    exit 0
fi

echo "WARNING: Review the package list before proceeding."
echo "DNF may remove additional dependent packages."
echo
read -r -p "Type REMOVE-MATE to continue: " CONFIRM

if [[ "$CONFIRM" != "REMOVE-MATE" ]]; then
    echo "Cancelled."
    exit 0
fi

BACKUP="/root/nexaris-mate-removal-backup-$(date +%Y%m%d-%H%M%S)"

mkdir -p "$BACKUP"

echo "Backing up old session entries..."

for file in "${SESSION_FILES[@]}"; do
    if [[ -f "$file" ]]; then
        cp -a "$file" "$BACKUP/"
    fi
done

echo "Backup location: $BACKUP"

if [[ ${#PACKAGES[@]} -gt 0 ]]; then
    echo
    echo "Removing legacy MATE packages..."
    dnf remove --noautoremove "${PACKAGES[@]}"
fi

echo
echo "Removing obsolete MATE session entries..."

for file in "${SESSION_FILES[@]}"; do
    if [[ -f "$file" ]]; then
        rm -f "$file"
    fi
done

echo
echo "======================================"
echo " Legacy MATE removal completed"
echo "======================================"
echo
echo "GNOME / GDM and Nexaris were preserved."
echo "Backup: $BACKUP"
echo
echo "Reboot to refresh the login session list."
