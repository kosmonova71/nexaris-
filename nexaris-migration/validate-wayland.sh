#!/bin/bash
# Nexaris DE Migration Toolkit - Validate Wayland
# Phase 9/10: Wayland compatibility validation

set -e

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 9/10: Validate Wayland compatibility"
echo ""

# Check wayland compositor availability
echo "Checking Wayland compositor..."
if [ -x "$(command -v wayfire)" ]; then
    echo "Wayfire: installed"
else
    echo "Wayfire: not found - may need to install"
fi

if [ -x "$(command -v sway)" ]; then
    echo "Sway: installed (alternative compositor)"
else
    echo "Sway: not found"
fi

# Check for Wayland protocol support
echo ""
echo "Checking Wayland protocol support..."

# Check zwlr-foreign-toplevel-management (used by wncklet)
if pkg-config --list-all 2>/dev/null | grep -i "foreign-toplevel" >/dev/null; then
    echo "zwlr-foreign-toplevel-management: available"
else
    echo "zwlr-foreign-toplevel-management: not found"
fi

# Check wlroots
if pkg-config --modversion wlroots 2>/dev/null; then
    echo "wlroots: $(pkg-config --modversion wlroots)"
else
    echo "wlroots: not found"
fi

# Check zwp-relative-pointer-unstable-v1 (for relative pointer)
if pkg-config --modversion libwayland-client++ >/dev/null 2>&1; then
    echo "libwayland-client: available"
else
    echo "libwayland-client: not found"
fi

# Check for xdg-shell
if pkg-config --modversion xdg-shell >/dev/null 2>&1; then
    echo "xdg-shell: available"
else
    echo "xdg-shell: not found"
fi

# Check for libadapta (theming)
echo ""
echo "Checking libAdapta (theming bridge)..."
if [ -d "/usr/include/libadapta-1.5" ] || pkg-config --list-all 2>/dev/null | grep -i "libadapta" >/dev/null; then
    echo "libAdapta: available (for GTK4 theming)"
else
    echo "libAdapta: not found (needed for theming on non-GNOME desktops)"
fi

# Check session setup
echo ""
echo "Checking Nexaris session setup..."
if [ -f "/usr/share/wayland-sessions/nexaris.desktop" ]; then
    echo "Nexaris Wayland session: configured"
else
    echo "Nexaris Wayland session: NOT configured - needs nexaris.desktop"
fi

# Check environment variables
echo ""
echo "Expected environment variables for Nexaris DE:"
echo "  XDG_SESSION_TYPE=wayland"
echo "  GDK_BACKEND=wayland"
echo "  MOZ_ENABLE_WAYLAND=1 (for Firefox)"
echo "  _JAVA_AWT_WM_NONREPARENTING=1 (for Java apps)"

echo ""
echo "Wayland validation complete."
echo "Nexaris DE requires Wayfire compositor + GTK4 + Wayland protocol support."
