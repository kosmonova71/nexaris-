#!/bin/bash
# Nexaris DE Migration Toolkit - Audit nexaris  References
# Phase 9: Complete independence audit

set -e

nexaris _ROOT="/home/shadowyfigure/nexaris "
AUDIT_DIR="audit-results"
SEARCH_PATTERN='nexaris |org\.nexaris |libnexaris |marco'

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 9: Complete independence audit"
echo ""
echo "Searching for remaining nexaris  references..."
echo ""

# Create audit directory
rm -rf "$AUDIT_DIR"
mkdir -p "$AUDIT_DIR"

# Track findings
TOTAL_nexaris =0
FILE_COUNT=0

# Search in source files (exclude images, svgs)
echo "Searching source files for nexaris  references..."
find "$nexaris _ROOT" -type f \( -name "*.c" -o -name "*.h" -o -name "*.py" -o -name "*.vala" -o -name "*.gs" -o -name "*.mm" -o -name "*.hpp" -o -name "*.cpp" -o -name "Makefile.am" -o -name "CMakeLists.txt" -o -name "meson.build" \) 2>/dev/null | while read -r file; do
    FILE_COUNT=$((FILE_COUNT + 1))
    
    # Get relative path
    rel_path="${file#$nexaris _ROOT/}"
    
    # Search for nexaris  references
    matches=$(grep -n -iE 'nexaris |org\.nexaris |libnexaris |marco' "$file" 2>/dev/null || true)
    
    if [ -n "$matches" ]; then
        TOTAL_nexaris =$((TOTAL_nexaris  + 1))
        echo "FOUND: $rel_path" >> "$AUDIT_DIR/nexaris -references.txt"
        echo "$matches" >> "$AUDIT_DIR/nexaris -references.txt"
        echo "---" >> "$AUDIT_DIR/nexaris -references.txt"
    fi
done

echo ""
echo "=== Audit Summary ==="
echo "Total source files examined: $FILE_COUNT"
echo "Files with nexaris  references: $TOTAL_nexaris "
echo ""
echo "Audit results in: $AUDIT_DIR/nexaris -references.txt"
echo ""
echo "If $TOTAL_nexaris  = 0, Nexaris DE is fully independent!"
echo "If $TOTAL_nexaris  > 0, review the references and decide which to keep/replace."
echo ""
echo "Categories of references to check:"
echo "  1. Branding: nexaris - project names, nexaris  logos, trademarks -> Replace"
echo "  2. Internal IDs: org.nexaris  namespaces, D-Bus services -> Replace"
echo "  3. Libraries: libnexaris  -> Check if GTK4 fork needed -> Replace or keep"
echo "  4. Window manager: marco -> Already retired (use Wayfire) -> Remove"
echo "  5. Historical: Copyright notices, attribution -> Keep as-is"
