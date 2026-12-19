#!/bin/bash
# Nexaris DE Migration Toolkit - Inventory Script
# Phase 1: Identify every nexaris  reference before changing anything

set -e

nexaris _ROOT="/home/shadowyfigure/nexaris "
INVENTORY_FILE="nexaris -reference-inventory.txt"
ERRORS_FILE="nexaris -reference-errors.txt"

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 1: Source-code inventory"
echo ""
echo "Scanning for nexaris  references in: $nexaris _ROOT"
echo ""

# Initialize files
echo "Generating nexaris  reference inventory..."
> "$INVENTORY_FILE"
> "$ERRORS_FILE"

# Count total files scanned
TOTAL_FILES=0
nexaris _FILES=0

# Search patterns for nexaris  references
# These patterns cover: nexaris -, org.nexaris , libnexaris , marco, nexaris 
SEARCH_PATTERNS=(
    "nexaris -[a-z_]           # nexaris - prefix (but not nexaris -desktop etc)"
    "org\.nexaris              # GNOME nexaris  namespace"
    "libnexaris                # libnexaris  library references"
    "marco                 # Window manager"
    "[Mm][Aa][Tt][Ee]"      # nexaris  case-insensitive (broader)
)

# Function to classify a reference
classify_reference() {
    local line="$1"
    local file="$2"
    local line_num="$3"
    
    # Skip obvious non-nexaris  files (images, svgs)
    if echo "$file" | grep -qE '\.(png|jpg|svg|ico|gif)$'; then
        return
    fi
    
    # Check pattern type
    if echo "$line" | grep -qi "org\.nexaris "; then
        echo "NAMESPACE$file:$line_numorg.nexaris  reference" >> "$INVENTORY_FILE"
    elif echo "$line" | grep -qi "libnexaris "; then
        echo "LIBRARY$file:$line_numlibnexaris  library reference" >> "$INVENTORY_FILE"
    elif echo "$line" | grep -qi "marco"; then
        echo "WINDOWMGR$file:$line_nummarco window manager reference" >> "$INVENTORY_FILE"
    elif echo "$line" | grep -qE "nexaris -([a-z]|$)"; then
        # Could be a project name, need to check context
        echo "BRANDING$file:$line_numnexaris - prefix reference" >> "$INVENTORY_FILE"
    else
        echo "OTHER$file:$line_numnexaris  reference (context needed)" >> "$INVENTORY_FILE"
    fi
}

# Walk through all files in the nexaris  source tree
echo "Walking source tree..."
find "$nexaris _ROOT" -type f \( -name "*.c" -o -name "*.h" -o -name "*.py" -o -name "*.vala" -o -name "*.gs" -o -name "*.mm" -o -name "*.hpp" -o -name "*.cpp" -o -name "Makefile.am" -o -name "CMakeLists.txt" -o -name "meson.build" -o -name "*.spec" -o -name "*.desktop" -o -name "*.service" \) 2>/dev/null | while read -r file; do
    TOTAL_FILES=$((TOTAL_FILES + 1))
    
    # Get relative path for reporting
    rel_path="${file#$nexaris _ROOT/}"
    
    # Search for nexaris  references in the file
    line_num=0
    while IFS= read -r line; do
        line_num=$((line_num + 1))
        T_nexaris =$(echo "$line" | grep -cE 'nexaris -|org\.nexaris |libnexaris |marco' || true)
        
        if [ "$T_nexaris " -gt 0 ]; then
            nexaris _FILES=$((nexaris _FILES + 1))
            classify_reference "$line" "$rel_path" "$line_num"
        fi
    done < "$file"
done

echo ""
echo "=== Inventory Complete ==="
echo "Total files scanned: $TOTAL_FILES"
echo "Files with nexaris  references: $nexaris _FILES"
echo ""
echo "Inventory written to: $INVENTORY_FILE"
echo ""
echo "Reference categories:"
echo "  NAMESPACE   - org.nexaris  namespace references (D-Bus, GSettings)"
echo "  LIBRARY     - libnexaris  library references"
echo "  WINDOWMGR   - marco window manager references"
echo "  BRANDING    - nexaris - prefix references (project names, packages)"
echo "  OTHER       - Other nexaris  references needing review"
echo ""
echo "Please review $INVENTORY_FILE before proceeding with renaming."
