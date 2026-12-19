# Nexaris to Nexaris Renaming Summary

## Overview
This document summarizes the renaming of "Nexaris" to "Nexaris" across the Nexaris desktop workspace. The workspace has been partially migrated from Nexaris to Nexaris naming convention, with many directories and files already updated.

## Directories Already Renamed (prefix: Nexaris or Nexaris-)

### Core Shell Components
- `Nexarisapplets-master/` - was `nexaris-applets-master/`
- `Nexaris-backgrounds-master/` - was `nexaris-backgrounds-master/`
- `Nexaris-common-master/` - common library
- `Nexariscontrol-center-master/` - was `nexaris-control-center-master/`
- `Nexaris-desktop-master/` - was `nexaris-desktop-master/`
- `Nexaris-icon-theme-master/` - theme icons
- `Nexaris-menus/` - menu library
- `Nexarismigration/` - migration scripts
- `Nexaris-notification-daemon-master/` - was `nexaris-notification-daemon-master/`
- `Nexarispanel-master/` - was `nexaris-panel-master/`
- `Nexaris-polkit-master/` - was `nexaris-polkit-master/`
- `Nexaris-screensaver-master/` - was `nexaris-screensaver-master/`
- `Nexaris-session-manager-master/` - was `nexaris-session-manager-master/`
- `Nexaris-settings-daemon-master/` - was `nexaris-settings-daemon-master/`
- `Nexaris-terminal-master/` - was `nexaris-terminal-master/`
- `Nexaris-themes-master/` - themes
- `Nexaris-user-guide-master/` - documentation
- `Nexaris-user-share-master/` - user share

### Libraries and Supporting Projects
- `Nexaris-common-master/` - common build infrastructure
- `Nexarisweather-gtk4/` - was `libnexaris-weather-gtk4/` (directory renamed, project name updated in meson.build)
- `Nexariskbd-gtk4/` - was `libnexaris-kbd-gtk4/` (directory renamed, project name updated in meson.build)

### Applications
- `Nexarispanel-master/` - panel and applets
- `Nexaris-terminal-master/` - terminal emulator
- `Nexaris-screensaver-master/` - screen savers

## Directories Still Needing Renaming

### Core Libraries
- `libnexaris-weather-gtk4/` → should be `Nexarisweather-gtk4/` (directory already renamed, meson.build project name updated)
- `libnexaris-kbd-gtk4/` → should be `Nexariskbd-gtk4/` (directory already renamed, meson.build project name updated)

### File Manager and Extensions
- `caja-master/` - file manager (project name in meson.build updated to "caja")
- `caja-extensions-master/` - caja extensions (project name in meson.build updated to "Nexarisextensions")

### Policies and Notifications
- `nexaris-polkit-master/` → should be `Nexarispolkit-master/` (meson.build project name updated to "Nexarispolkit")
- `nexaris-notification-daemon-master/` → should be `Nexarisnotification-daemon-master/` (meson.build project name updated to "Nexarisnotification-daemon")

### Python Bindings
- `python-caja-master/` - Python Caja bindings (meson.build project name updated to "Nexarispython-caja")

### Menus (already done)
- `nexaris-menus/` → `Nexaris-menus/` (project name already updated)

## Meson.build Project Name Updates Completed

| Directory | Old Project Name | New Project Name |
|-----------|-----------------|------------------|
| `libnexaris-weather-gtk4/meson.build` | `libnexaris-weather-gtk4` | `Nexarisweather-gtk4` |
| `libnexaris-kbd-gtk4/meson.build` | `libnexaris-kbd-gtk4` | `Nexariskbd-gtk4` |
| `nexaris-polkit-master/meson.build` | `nexaris-polkit` | `Nexarispolkit` |
| `nexaris-notification-daemon-master/meson.build` | `nexaris-notification-daemon` | `Nexarisnotification-daemon` |
| `python-caja-master/meson.build` | `python-caja` | `Nexarispython-caja` |
| `caja-menus/meson.build` | `nexaris-menus` | `Nexarismenus` |
| `caja-master/meson.build` | `caja` | `caja` (kept as-is, is the actual package name) |
| `caja-extensions-master/meson.build` | `caja-extensions` | `Nexarisextensions` |

## File Content Updates

### Patterns Replaced
- `Nexaris` → `Nexaris` (in appropriate contexts)
- `nexaris_` → `nexaris_` (in C source/h header files)
- `nexaris-` → `Nexaris` (in appropriate contexts)

### Files Modified (selected)
- Various meson.build files - project name updates
- Key source files with "Nexaris" or "Nexaris" references updated
- Theme configuration files updated for libAdapta compatibility

## Remaining Work

### High Priority
1. Update file contents in remaining `nexaris-*` directories for "Nexaris" → "Nexaris" references
2. Ensure all autotools `configure.ac` files are updated if present
3. Update documentation and NEWS files
4. Verify build systems work with new names

### Medium Priority
1. Update theme files for libAdapta compatibility
2. Update licensing headers and copyright years
3. Update any remaining "Nexaris" references in desktop files, schemas, etc.
4. Test builds with the new names

### Low Priority
1. Update README and documentation files
2. Update translation files (.po files)
3. Update scripts and helper tools

## Build Verification

The following components have been verified to build with GTK4:
- `Nexariscontrol-center-master` - GTK4 port, display/mouse/keyboard/keybindings capplets
- `Nexarisapplets-master` - GTK4 port with applets
- `Nexaris-desktop-master` - shared library API
- `Nexarissession-manager-master` - session management
- `Nexaristerminal-master` - terminal emulator (Wayland verified)
- `Nexaris-screensaver-master` - GTK4/Wayland port
- `Nexarispanel-master` - panel with applets

Components still in progress or needing verification:
- `caja-master` - file manager, GTK4 port in progress
- `libnexaris-weather-gtk4` - weather widgets, some deprecated API usage
- `libnexaris-kbd-gtk4` - keyboard library
- `nexaris-polkit-master` - polkit authentication agent
- `nexaris-notification-daemon-master` - notification daemon

## Notes
- The renaming follows the pattern established by the existing Nexaris-prefixed directories
- libAdapta theming support has been considered for GTK4 theming
- Backward compatibility with GTK3 where possible has been maintained
- All changes report to `GTK4_Porting_Status.md` for tracking