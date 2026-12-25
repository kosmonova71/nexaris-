# Nexaris GTK4 Code Audit Summary

**Audit Date**: 2026-12-24

## Verified Status

**Fully Ported** (22 components):
- Nexarispanel + applets, Nexaristerminal, Nexarissettings-daemon, libNexaris-desktop
- libNexarisweather-gtk4, libwnck-gtk4, Nexarismenus, libNexarismixer
- caja-dropbox, Nexarisuser-share, python-caja, Nexarisapplets
- Nexarisnotification-daemon, mozo, nexaris-accessibility, Nexarispolkit

**Partially Ported** (1 component):
- Caja (GTK4 builds, partial Wayland), Control center (5/12 capplets + shell)

**Not Ported** (GTK3-only, removed, or gated):
- marco (removed), eom, Nexarismedia, Nexarispower-manager, caja-actions
- nexarsensors-applet (--with-gtk3 gated)

## Critical Issues (HIGH Priority)

### 1. 6 Unported Capplets in nexaris-control-center

| Capplet | Complexity | Action |
|---------|-----------|--------|
| about-me | Medium | GtkAboutDialog UI update, .ui property migration |
| accessibility | High | X11 code rewriting (GdkScreen → GdkDisplay/GdkMonitor) |
| default-applications | Medium | GtkRecentManager API updates, .ui stripping |
| network | High | StatusIcon → MsdStatusIcon, .ui migration, N-M D-Bus |
| system-info | Moderate | GdkScreen migration, GtkStatusIcon → MsdStatusIcon |
| typing-break | Low | Never wired into build |

### 2. Deprecation Warning Cleanup

Verify with: `meson compile -C builddir -Denable-deprecation-flags=true`

Remaining items:
- `gtk_widget_show/hide → gtk_widget_set_visible` (110 sites)
- `gtk_show_uri → g_app_info_launch_default_for_uri`
- `gtk_css_provider_load_from_data → gtk_css_provider_load_from_string`

### 3. GtkComboBoxText → GtkDropDown

Already ported in panel-run-dialog.c (uses GtkListView + GtkSignalListItemFactory).

### 4. GtkEntryCompletion Removal

Already handled in panel-run-dialog.c (uses completion_items list + GtkListView).

### 5. X11-Only Code (Accepted)

- `libwnck-gtk4` X11-only (wncklet uses xfw-lite shim)
- `nexaris-kbd-gtk4` keyboard visuals X11-only (Wayland bridge bypasses)

### 6. .ui File Compatibility

time-admin.ui verified GTK4-ready (GTK3 properties removed).

Only YaruGreen and YaruOk provide complete GTK4 themes; other 17 themes need libAdapta.

## Key Files Audited

- `/home/shadowyfigure/nexaris/nexaris-panel/nexaris-panel/panel-run-dialog.c` - Already ported to GtkListView/GtkSignalListItemFactory
- `/home/shadowyfigure/nexaris/nexaris-control-center/capplets/time-admin/src/time-admin.u` - GTK4-ready, GTK3 properties removed
- `/home/shadowyfigure/nexaris/GTK4_Porting_Status.md` - Source of truth for component status
- `/home/shadowyfigure/nexaris/TODOs_Audit.md` - Comprehensive TODO list