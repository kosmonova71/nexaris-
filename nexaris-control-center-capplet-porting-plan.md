# Nexariscontrol-center Capplet Porting Plan

## Overview
Porting the 7 remaining GTK3-era capplets from Nexariscontrol-center to GTK4.
Current status: 5/12 capplets ported (appearance, display, keybindings, keyboard, mouse + shell).
Target: Port all 7 remaining capplets to GTK4.

## Capplets to Port

### 1. about-me
- GTK3→GTK4: GtkAboutDialog UI update, .ui property migration, GtkStatusIcon replacement
- Key changes: .ui files - remove border_width, window_position, destroy_with_parent, type_hint, use_underline
- GtkFontDialogButton/GtkColorDialogButton → GtkFontChooser/GtkColorChooser

### 2. accessibility
- GTK3→GTK4: GdkScreen → GdkDisplay/GdkMonitor, X11 guards, Clipboard protocol migration
- Key changes: Replace gdk_screen_get_* with gdk_display_get_monitor_* + GdkMonitor
- Migrate GdkSelection clipboard to zwlr-data-control-manager-v1

### 3. default-applications
- GTK3→GTK4: GtkRecentManager API updates, .ui property stripping
- Key changes: Recent manager API shifts, MIME type handling updates

### 4. network
- GTK3→GTK4: StatusIcon → MsdStatusIcon pattern, .ui migration, NM D-Bus
- Key changes: Use MsdStatusIcon (already in msd-wlrandr), replace GtkStatusIcon

### 5. system-info
- GTK3→GTK4: GdkScreen migration, GtkStatusIcon → MsdStatusIcon, .ui updates
- Key changes: Same patterns as accessibility + about-me combos

### 6. time-admin
- GTK3→GTK4: Reuse libNexarisweather location widgets, .ui migration, GdkPixbuf→GdkTexture
- Key changes: libNexarisweather already ported - NexarisWeatherLocationEntry, NexarisWeatherTimezoneMenu patterns

### 7. windows
- GTK3→GTK4: GtkTreeView→GtkListView, GtkCellRenderer→list-item factory, .ui migration
- Key changes: Same patterns as Nexarispanel port (GtkListView + GSignalListItemFactory)

## Common Patterns Across All Caplets

### UI File Migration (.ui → GTK4)
- Strip GTK3-only properties: <packing>, border_width, window_position, destroy_with_parent, type_hint, use_underline
- GtkButtonBox → GtkBox
- Remove dangling model refs, GtkTreeSelection as treeview child
- Grid children lost <packing> → attach in code

### Deprecation Cleanup
- Full meson compile with -Denable-deprecation-flags=true → zero warnings target
- Wrap deprecated calls with G_GNUC_BEGIN/END_IGNORE_DEPRECATIONS

### GDK/X11 → GDK/Wayland Porting
- gdk_x11_display_get_xdisplay() → gdk_display_get_platform_data()
- GDK_IS_X11_DISPLAY() runtime checks with #ifdef guards
- gdk_screen_get_* → gdk_display_get_monitor_* + GdkMonitor

### GtkStatusIcon → MsdStatusIcon Pattern
- Already implemented in Nexarissettings-daemon wlrandr plugin
- Use MsdStatusIcon as StatusNotifierItem + dbusmenu implementation

### GtkDialog → PanelDialog/PanelMessageDialog
- gtk_widget_destroy → gtk_window_destroy
- gtk_container_add → gtk_box_append
- gtk_widget_show_all → gtk_window_present
- No widget destroy signal → use unrealize + close-request

### GtkFileChooser → GtkFileDialog
- GtkFileChooserNative/GtkFileChooser → GtkFileDialog async

### GtkMessageDialog → PanelDialog/PanelMessageDialog
- Helpers in libpanel-util and libNexaris-panel-applet

## Implementation Priority

1. time-admin (reuse libNexarisweather patterns - lowest hanging fruit)
2. system-info (moderate complexity)
3. about-me (medium complexity)
4. accessibility (high - X11 specific code)
5. default-applications (medium complexity)
6. network (high - StatusIcon + D-Bus)
7. windows (medium - GtkListView migration)

## Success Criteria
- All 7 capplets compile with -Denable-deprecation-flags=true → zero warnings
- All 7 capplets link against libgtk-4.so.1
- All 7 capplets runtime-verified in headless wayfire session
- No GDK/X11-only code without #ifdef guards
- All .ui files GTK4-compatible
- meson test passes for Nexariscontrol-center
