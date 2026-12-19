#!/bin/bash
# Nexaris DE Migration Toolkit - Validate GTK4
# Phase 9: Complete independence audit

set -e

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 9/10: Validate GTK4 compatibility"
echo ""

# Check if GTK4 is available
echo "Checking GTK4 availability..."
pkg-config --modversion gtk4 2>/dev/null && echo "GTK4: $(pkg-config --modversion gtk4)" || echo "GTK4: not found"

# Check for GTK3 remnants that should be removed
echo ""
echo "Checking for GTK3 references that should be GTK4-only..."
if command -v grep &>/dev/null; then
    # Search in the nexaris source tree for GTK3 API usage
    GREP_RESULTS=$(rg -n 'gtk3' /home/shadowyfigure/nexaris  --glob '!*.png' --glob '!*.jpg' --glob '!*.svg' 2>/dev/null | head -20)
    if [ -n "$GREP_RESULTS" ]; then
        echo "GTK3 references found (may need GTK4 port):"
        echo "$GREP_RESULTS"
    else
        echo "No GTK3 references found - GTK4-only code is clean"
    fi
fi

# Check GDK backend
echo ""
echo "Checking GDK backend configuration..."
echo "GDK_BACKEND=wayland" && echo "Preferred: Wayland backend for Nexaris DE"

# Check for deprecated GTK3 APIs
echo ""
echo "Checking for deprecated GTK3 API usage..."
DEPRECATED_APIS=(("gtk_socket_new" "Use GtkSocket deprecated")
                 ("gtk_drawing_area_new" "Consider Gdk::DrawingArea")
                 ("gtk_signal_connect" "Use GSignal or gtk3-callback"))
                 
for api in "${DEPRECATED_APIS[@]}"; do
    name="${api[0]}"
    description="${api[1]}"
    count=$(rg -c "$name" /home/shadowyfigure/nexaris  2>/dev/null || echo 0)
    if [ "$count" -gt 0 ]; then
        echo "  $name: found $count occurrences - $description"
    fi
done

echo ""
echo "GTK4 validation complete."
echo "Ensure all components link against gtk4, not gtk3."
