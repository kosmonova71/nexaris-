#!/bin/bash
# Nexaris DE Migration Toolkit - Rollback
# Phase 10: Rollback to original nexaris  state

set -e

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 10: Rollback to original nexaris  state"
echo ""

# Check for backup
echo "Looking for backup archives..."
BACKUP_FOUND=false

if [ -d "/home/shadowyfigure/nexaris /nexaris-migration-backup-*" ]; then
    LAST_BACKUP=$(ls -td /home/shadowyfigure/nexaris /nexaris-migration-backup-* 2>/dev/null | head -1)
    echo "Found backup directory: $LAST_BACKUP"
    BACKUP_FOUND=true
fi

if [ -f "/home/shadowyfigure/nexaris /nexaris-migration-backup-*.tar.gz" ]; then
    echo "Found tar.gz backup archive"
    BACKUP_FOUND=true
fi

if [ ! "$BACKUP_FOUND" = true ]; then
    echo "ERROR: No backup found! Rollback impossible."
    echo "Available backups:"
    ls -d /home/shadowyfigure/nexaris /nexaris-migration-backup-* 2>/dev/null || echo "  No directories matching pattern"
    ls /home/shadowyfigure/nexaris /nexaris-migration-backup-*.tar.gz 2>/dev/null || echo "  No tar.gz files matching pattern"
    exit 1
fi

echo ""
echo "Rolling back..."

# Restore from tar.gz if it exists
if [ -f "/home/shadowyfigure/nexaris /nexaris-migration-backup-*.tar.gz" ]; then
    # Find the most recent backup
    BACKUP_TAR=$(ls -t /home/shadowyfigure/nexaris /nexaris-migration-backup-*.tar.gz 2>/dev/null | head -1)
    echo "Restoring from: $BACKUP_TAR"
    
    # Create a snapshot of current state before restoring
    mkdir -p /home/shadowyfigure/nexaris /rollback-snapshot
    cp -a /home/shadowyfigure/nexaris /. /home/shadowyfigure/nexaris /rollback-snapshot/. 2>/dev/null || true
    
    # Restore
    tar xzf "$BACKUP_TAR" -C /home/shadowyfigure/nexaris /
    echo "Restored from $BACKUP_TAR"
fi

# Restore from directory backup if no tar.gz
if [ -d "$LAST_BACKUP" ]; then
    echo "Restoring from directory: $LAST_BACKUP"
    cp -a "$LAST_BACKUP"/. /home/shadowyfigure/nexaris /. 2>/dev/null || true
    echo "Restored from $LAST_BACKUP"
fi

# Clean up Nexaris migration artifacts that may have been created
echo ""
echo "Cleaning up Nexaris migration toolkit artifacts..."

# Remove migration toolkit (optional - ask user)
echo "Migration artifacts in nexaris-migration/:"
ls /home/shadowyfigure/nexaris /nexaris-migration/ 2>/dev/null | head -10

echo ""
echo "Rollback complete. Nexaris DE source tree restored to nexaris  state."
echo "To restart the migration, re-run the inventory and plan phase."
