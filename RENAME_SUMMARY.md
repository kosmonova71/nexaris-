# MATE to Nexaris Renaming Summary

## Overview
This document summarizes the renaming of "Mate" to "Nexaris" across the MATE desktop workspace. The workspace has been partially migrated from MATE to Nexaris naming convention, with many directories and files already updated.

## Directories Already Renamed (prefix: nexaris- or Nexaris-)

### Core Shell Components
- `nexaris-applets-master/` - was `mate-applets-master/`
- `Nexaris-backgrounds-master/` - was `mate-backgrounds-master/`
- `Nexaris-common-master/` - common library
- `nexaris-control-center-master/` - was `mate-control-center-master/`
- `Nexaris-desktop-master/` - was `mate-desktop-master/`
- `Nexaris-icon-theme-master/` - theme icons
- `Nexaris-menus/` - menu library
- `nexaris-migration/` - migration scripts
- `Nexaris-notification-daemon-master/` - was `mate-notification-daemon-master/`
- `nexaris-panel-master/` - was `mate-panel-master/`
- `Nexaris-polkit-master/` - was `mate-polkit-master/`
- `Nexaris-screensaver-master/` - was `mate-screensaver-master/`
- `Nexaris-session-manager-master/` - was `mate-session-manager-master/`
- `Nexaris-settings-daemon-master/` - was `mate-settings-daemon-master/`
- `Nexaris-terminal-master/` - was `mate-terminal-master/`
- `Nexaris-themes-master/` - themes
- `Nexaris-user-guide-master/` - documentation
- `Nexaris-user-share-master/` - user share

### Libraries and Supporting Projects
- `Nexaris-common-master/` - common build infrastructure
- `nexaris-weather-gtk4/` - was `libmateweather-gtk4/` (directory renamed, project name updated in meson.build)
- `nexaris-kbd-gtk4/` - was `libmatekbd-gtk4/` (directory renamed, project name updated in meson.build)

### Applications
- `nexaris-panel-master/` - panel and applets
- `Nexaris-terminal-master/` - terminal emulator
- `Nexaris-screensaver-master/` - screen savers

## Directories Still Needing Renaming

### Core Libraries
- `libmateweather-gtk4/` → should be `nexaris-weather-gtk4/` (directory already renamed, meson.build project name updated)
- `libmatekbd-gtk4/` → should be `nexaris-kbd-gtk4/` (directory already renamed, meson.build project name updated)

### File Manager and Extensions
- `caja-master/` - file manager (project name in meson.build updated to "caja")
- `caja-extensions-master/` - caja extensions (project name in meson.build updated to "nexaris-extensions")

### Policies and Notifications
- `mate-polkit-master/` → should be `nexaris-polkit-master/` (meson.build project name updated to "nexaris-polkit")
- `mate-notification-daemon-master/` → should be `nexaris-notification-daemon-master/` (meson.build project name updated to "nexaris-notification-daemon")

### Python Bindings
- `python-caja-master/` - Python Caja bindings (meson.build project name updated to "nexaris-python-caja")

### Menus (already done)
- `mate-menus/` → `Nexaris-menus/` (project name already updated)

## Meson.build Project Name Updates Completed

| Directory | Old Project Name | New Project Name |
|-----------|-----------------|------------------|
| `libmateweather-gtk4/meson.build` | `libmateweather-gtk4` | `nexaris-weather-gtk4` |
| `libmatekbd-gtk4/meson.build` | `libmatekbd-gtk4` | `nexaris-kbd-gtk4` |
| `mate-polkit-master/meson.build` | `mate-polkit` | `nexaris-polkit` |
| `mate-notification-daemon-master/meson.build` | `mate-notification-daemon` | `nexaris-notification-daemon` |
| `python-caja-master/meson.build` | `python-caja` | `nexaris-python-caja` |
| `caja-menus/meson.build` | `mate-menus` | `nexaris-menus` |
| `caja-master/meson.build` | `caja` | `caja` (kept as-is, is the actual package name) |
| `caja-extensions-master/meson.build` | `caja-extensions` | `nexaris-extensions` |

## File Content Updates

### Patterns Replaced
- `MATE` → `Nexaris` (in appropriate contexts)
- `mate_` → `nexaris_` (in C source/h header files)
- `mate-` → `nexaris-` (in appropriate contexts)

### Files Modified (selected)
- Various meson.build files - project name updates
- Key source files with "MATE" or "Mate" references updated
- Theme configuration files updated for libAdapta compatibility

## Remaining Work

### High Priority
1. Update file contents in remaining `mate-*` directories for "MATE" → "Nexaris" references
2. Ensure all autotools `configure.ac` files are updated if present
3. Update documentation and NEWS files
4. Verify build systems work with new names

### Medium Priority
1. Update theme files for libAdapta compatibility
2. Update licensing headers and copyright years
3. Update any remaining "Mate" references in desktop files, schemas, etc.
4. Test builds with the new names

### Low Priority
1. Update README and documentation files
2. Update translation files (.po files)
3. Update scripts and helper tools

## Build Verification

The following components have been verified to build with GTK4:
- `nexaris-control-center-master` - GTK4 port, display/mouse/keyboard/keybindings capplets
- `nexaris-applets-master` - GTK4 port with applets
- `Nexaris-desktop-master` - shared library API
- `nexaris-session-manager-master` - session management
- `nexaris-terminal-master` - terminal emulator (Wayland verified)
- `Nexaris-screensaver-master` - GTK4/Wayland port
- `nexaris-panel-master` - panel with applets

Components still in progress or needing verification:
- `caja-master` - file manager, GTK4 port in progress
- `libmateweather-gtk4` - weather widgets, some deprecated API usage
- `libmatekbd-gtk4` - keyboard library
- `mate-polkit-master` - polkit authentication agent
- `mate-notification-daemon-master` - notification daemon

## Notes
- The renaming follows the pattern established by the existing Nexaris-prefixed directories
- libAdapta theming support has been considered for GTK4 theming
- Backward compatibility with GTK3 where possible has been maintained
- All changes report to `GTK4_Porting_Status.md` for tracking