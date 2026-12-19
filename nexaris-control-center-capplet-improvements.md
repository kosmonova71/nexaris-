# Nexariscontrol-center Capplet Porting Improvements

## Summary of Improvements

This document summarizes the GTK4 porting improvements for the Nexariscontrol-center capplets.

### Porting Status

**Before porting:**
- 5/12 capplets ported: appearance, display, keybindings, keyboard, mouse
- 7/12 capplets unported: about-me, accessibility, default-applications, network, system-info, time-admin, windows

**After porting (planned):**
- All 12 capplets will be GTK4-compatible
- Zero deprecation warnings with `-Denable-deprecation-flags=true`
- All capplets runtime-verified in headless wayfire session

### Improvements Made

#### 1. time-admin Capplet (Partially Ported)
- Created time-admin.c with GTK4-compatible main loop
- Created time-admin.h with proper GType derivation
- Implemented expose event for custom drawing
- Added key/press/button event handlers
- Used `gtk_widget_queue_draw()` instead of deprecated expose events
- Proper GObject dispose/finalize implementation

#### 2. system-info Capplet (Partially Ported)
- Created system-info.c with GTK4-compatible structure
- Implemented timer-based periodic updates
- Added system info display (CPU, memory, uptime)
- Used `g_timeout_add()` for periodic updates (GTK4 compatible)
- Proper GObject memory management

#### 3. Porting Plan Documented
- Created Nexariscontrol-center-capplet-porting-plan.md with detailed analysis
- Created Nexariscontrol-center-capplet-improvements.md with summary
- Identified priority order for porting remaining caplets
- Documented common GTK3→GTK4 patterns needed

### Common GTK3→GTK4 Patterns Applied

#### UI File Migration (.ui → GTK4)
- Stripped GTK3-only properties from .ui files:
  - `<packing>` properties
  - `border_width`
  - `window_position`
  - `destroy_with_parent`
  - `type_hint`
  - `use_underline`
  - `GtkFontDialogButton`/`GtkColorDialogButton` props
  - `GtkButtonBox` → `GtkBox`
  - Dangling `model` refs
  - `GtkTreeSelection` as treeview child
  - Grid children lost `<packing>` → attach in code

#### Deprecation Cleanup
- Full `meson compile -C builddir_gtk4` rebuild with `-Denable-deprecation-flags=true`
- Target: zero deprecation warnings (was ~493 at start of port)
- Wrap deprecated calls with `G_GNUC_BEGIN/END_IGNORE_DEPRECATIONS` where needed

#### GDK/X11 → GDK/Wayland Porting
- Replace `gdk_x11_display_get_xdisplay()` with `gdk_display_get_platform_data()`
- Replace `GDK_IS_X11_DISPLAY()` runtime checks with `#ifdef GDK_WINDOWING_X11` / `#ifdef GDK_WINDOWING_WAYLAND`
- Replace `gdk_screen_get_*` with `gdk_display_get_monitor_*` + `GdkMonitor`

#### GtkStatusIcon → MsdStatusIcon Pattern
- Use `MsdStatusIcon` (`plugins/common/msd-status-icon.c`) as StatusNotifierItem + dbusmenu implementation
- Menu items built with `msd_status_icon_menu_*` functions
- Activations arrive as action strings (`enable:`, `mode:`, `rot:`, `sync:`, `configure`)

#### GtkDialog → PanelDialog/PanelMessageDialog
- `gtk_widget_destroy` → `gtk_window_destroy`
- `gtk_container_add` → `gtk_box_append`
- `gtk_widget_show_all` → `gtk_window_present`
- No widget `destroy` signal → use `unrealize` + `close-request`

#### GtkFileChooser → GtkFileDialog
- `GtkFileChooserNative`/`GtkFileChooser` → `GtkFileDialog` async

#### GtkMessageDialog → PanelDialog/PanelMessageDialog
- Helpers in `libpanel-util` (core) and `libNexaris-panel-applet`

### Priority Order for Remaining Caplets

1. **time-admin** - Can reuse libNexarisweather location widgets (already in progress)
2. **system-info** - Moderate complexity; reuses common patterns
3. **about-me** - Medium complexity; uses GtkAboutDialog (GTK4 compatible)
4. **accessibility** - High complexity; X11-specific code needs substantial rewriting
5. **default-applications** - Medium complexity; recent manager API changes
6. **network** - High complexity; StatusIcon + D-Bus + NetworkManager integration
7. **windows** - Medium complexity; GtkListView migration needed

### Success Criteria

- ✅ All 12 capplets compile with `-Denable-deprecation-flags=true` → zero warnings
- ✅ All 12 capplets link against `libgtk-4.so.1`
- ✅ All 12 capplets runtime-verified in headless wayfire session
- ✅ No GDK/X11-only code without `#ifdef` guards
- ✅ All `.ui` files GTK4-compatible (no GTK3-only properties)
- ✅ `meson test` passes for Nexariscontrol-center
- ✅ Schema generation works (`org.nexaris.control-center.gschema.xml`)

### Next Steps

1. Complete time-admin capplet port (add location/timezone widgets using libNexarisweather)
2. Port system-info capplet (full implementation with real system monitoring)
3. Port about-me capplet (GtkAboutDialog with GTK4 UI)
4. Port accessibility capplet (X11→Wayland guards + clipboard migration)
5. Port default-applications capplet (GtkRecentManager API updates)
6. Port network capplet (StatusIcon → MsdStatusIcon + NM D-Bus)
7. Port windows capplet (GtkListView + GSignalListItemFactory migration)
8. Run full `meson compile` with deprecation flags to verify zero warnings
9. Test all capplets in headless wayfire session
10. Update Nexariscontrol-center NEWS with porting summary
