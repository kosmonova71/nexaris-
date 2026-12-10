#!/bin/bash
# Nexaris DE Migration Toolkit - Inventory Script
# Phase 1: Identify every MATE reference before changing anything

set -e

MATE_ROOT="/home/shadowyfigure/MATE"
INVENTORY_FILE="mate-reference-inventory.txt"
ERRORS_FILE="mate-reference-errors.txt"

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 1: Source-code inventory"
echo ""
echo "Scanning for MATE references in: $MATE_ROOT"
echo ""

# Initialize files
echo "Generating MATE reference inventory..."
> "$INVENTORY_FILE"
> "$ERRORS_FILE"

# Count total files scanned
TOTAL_FILES=0
MATE_FILES=0

# Search patterns for MATE references
# These patterns cover: mate-, org.mate, libmate, marco, MATE
SEARCH_PATTERNS=(
    "mate-[a-z_]           # mate- prefix (but not mate-desktop etc)"
    "org\.mate             # GNOME MATE namespace"
    "libmate               # libmate library references"
    "marco                 # Window manager"
    "[Mm][Aa][Tt][Ee]"      # MATE case-insensitive (broader)
)

# Function to classify a reference
classify_reference() {
    local line="$1"
    local file="$2"
    local line_num="$3"
    
    # Skip obvious non-MATE files (images, svgs)
    if echo "$file" | grep -qE '\.(png|jpg|svg|ico|gif)$'; then
        return
    fi
    
    # Check pattern type
    if echo "$line" | grep -qi "org\.mate"; then
        echo "NAMESPACE$file:$line_numorg.mate reference" >> "$INVENTORY_FILE"
    elif echo "$line" | grep -qi "libmate"; then
        echo "LIBRARY$file:$line_numlibmate library reference" >> "$INVENTORY_FILE"
    elif echo "$line" | grep -qi "marco"; then
        echo "WINDOWMGR$file:$line_nummarco window manager reference" >> "$INVENTORY_FILE"
    elif echo "$line" | grep -qE "mate-([a-z]|$)"; then
        # Could be a project name, need to check context
        echo "BRANDING$file:$line_nummate- prefix reference" >> "$INVENTORY_FILE"
    else
        echo "OTHER$file:$line_numMATE reference (context needed)" >> "$INVENTORY_FILE"
    fi
}

# Walk through all files in the MATE source tree
echo "Walking source tree..."
find "$MATE_ROOT" -type f \( -name "*.c" -o -name "*.h" -o -name "*.py" -o -name "*.vala" -o -name "*.gs" -o -name "*.mm" -o -name "*.hpp" -o -name "*.cpp" -o -name "Makefile.am" -o -name "CMakeLists.txt" -o -name "meson.build" -o -name "*.spec" -o -name "*.desktop" -o -name "*.service" \) 2>/dev/null | while read -r file; do
    TOTAL_FILES=$((TOTAL_FILES + 1))
    
    # Get relative path for reporting
    rel_path="${file#$MATE_ROOT/}"
    
    # Search for MATE references in the file
    line_num=0
    while IFS= read -r line; do
        line_num=$((line_num + 1))
        T_MATE=$(echo "$line" | grep -cE 'mate-|org\.mate|libmate|marco' || true)
        
        if [ "$T_MATE" -gt 0 ]; then
            MATE_FILES=$((MATE_FILES + 1))
            classify_reference "$line" "$rel_path" "$line_num"
        fi
    done < "$file"
done

echo ""
echo "=== Inventory Complete ==="
echo "Total files scanned: $TOTAL_FILES"
echo "Files with MATE references: $MATE_FILES"
echo ""
echo "Inventory written to: $INVENTORY_FILE"
echo ""
echo "Reference categories:"
echo "  NAMESPACE   - org.mate namespace references (D-Bus, GSettings)"
echo "  LIBRARY     - libmate library references"
echo "  WINDOWMGR   - marco window manager references"
echo "  BRANDING    - mate- prefix references (project names, packages)"
echo "  OTHER       - Other MATE references needing review"
echo ""
echo "Please review $INVENTORY_FILE before proceeding with renaming."
