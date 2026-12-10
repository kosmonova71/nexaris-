#!/bin/bash
# Nexaris DE Migration Toolkit - Audit Runtime Dependencies
# Phase 9: Complete independence audit

set -e

MATE_ROOT="/home/shadowyfigure/MATE"
AUDIT_DIR="audit-results"

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 9: Audit runtime dependencies"
echo ""
echo "Checking for MATE runtime dependencies..."
echo ""

# Initialize audit files
rm -rf "$AUDIT_DIR"
mkdir -p "$AUDIT_DIR"

# Check package dependencies (RPM/YUM based)
echo "Checking RPM package dependencies..."
rpm -qa | grep -iE 'mate-' > "$AUDIT_DIR/mate-rpms.txt" 2>/dev/null || true
echo "Found $(wc -l < "$AUDIT_DIR/mate-rpms.txt") MATE RPM packages installed"
echo ""

# Check for MATE-related files in standard locations
echo "Checking for MATE configuration files..."
find /etc -iname "*mate*" 2>/dev/null | head -20 > "$AUDIT_DIR/mate-configs.txt" 2>/dev/null || true
find /usr/share -iname "*mate*" -not -path "*/meson*" 2>/dev/null | head -20 > "$AUDIT_DIR/mate-share.txt" 2>/dev/null || true
find /usr/lib -iname "*mate*" 2>/dev/null | head -20 > "$AUDIT_DIR/mate-lib.txt" 2>/dev/null || true

echo "MATE config files in /etc: $(wc -l < "$AUDIT_DIR/mate-configs.txt")"
echo "MATE share files in /usr/share: $(wc -l < "$AUDIT_DIR/mate-share.txt")"
echo "MATE lib files in /usr/lib: $(wc -l < "$AUDIT_DIR/mate-lib.txt")"
echo ""

# Check GSettings schemas
echo "Checking GSettings schema registries..."
glib-compile --target=glib2.0 /usr/share/glib-2.0/schemas/ 2>/dev/null || true

# Check D-Bus services
echo "Checking D-Bus service configurations..."
find /usr/share/dbus-1/system-services -name "*mate*" 2>/dev/null > "$AUDIT_DIR/dbus-services.txt" 2>/dev/null || true
find /usr/share/dbus-1/system-services -name "*nexaris*" 2>/dev/null >> "$AUDIT_DIR/dbus-services.txt" 2>/dev/null || true
echo "MATE D-Bus services: $(grep -c mate '$AUDIT_DIR/dbus-services.txt' 2>/dev/null || echo 0)"
echo "Nexaris D-Bus services: $(grep -c nexaris '$AUDIT_DIR/dbus-services.txt' 2>/dev/null || echo 0)"
echo ""

# Check session files
echo "Checking Wayland session files..."
find /usr/share/wayland-sessions -name "*mate*" 2>/dev/null > "$AUDIT_DIR/wayland-sessions.txt" 2>/dev/null || true
find /usr/share/wayland-sessions -name "*nexaris*" 2>/dev/null >> "$AUDIT_DIR/wayland-sessions.txt" 2>/dev/null || true
echo "MATE Wayland sessions: $(wc -l < "$AUDIT_DIR/wayland-sessions.txt")"
echo ""

echo "=== Runtime Dependency Audit Complete ==="
echo "Review $AUDIT_DIR/ for remaining MATE dependencies."
echo "Critical: Ensure no MATE runtime packages are pulled in during installation."
