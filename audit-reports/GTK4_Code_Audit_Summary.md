# GTK4 Code Audit - Summary Report

**Audit Date**: 2026-12-24
**Scope**: All GTK4-portable Nexaris components

---

## Critical Issues (Must Fix)

### 1. 6 Unported Capplets in nexaris-control-center (HIGH)

| Capplet | Complexity | Action Required |
|---------|-----------|----------------|
| about-me | Medium | GtkAboutDialog UI update, .ui property migration |
| accessibility | High | X11-specific code rewriting (GdkScreen → GdkDisplay/GdkMonitor) |
| default-applications | Medium | GtkRecentManager API updates, .ui property stripping |
| network | High | StatusIcon → MsdStatusIcon, .ui migration, NetworkManager D-Bus |
| system-info | Moderate | GdkScreen migration, GtkStatusIcon → MsdStatusIcon, .ui updates |
| typing-break | Low | Never wired into build; deletion sufficient |

### 2. Deprecation Warning Cleanup

**Verify**: Run `meson compile -C builddir` with `-Denable-deprecation-flags=true`

**Remaining cleanup items**:
- `gtk_widget_show()/gtk_widget_hide() → gtk_widget_set_visible` (110 sites)
- `gtk_show_uri()/gtk_show_uri_full() → g_app_info_launch_default_for_uri`
- `gtk_css_provider_load_from_data() → gtk_css_provider_load_from_string()`

### 3. GtkComboBoxText → GtkDropDown Migration

**Locations**: panel-run-dialog.c, clock applets, time-admin template

**Pattern**: Replace GtkComboBoxText with GtkDropDown + GListStore

### 4. GtkEntryCompletion Removal

**Locations**: panel-run-dialog.c, terminal-search-dialog.c

**Action**: Replace with inline completer driven by existing `completion_items` list

### 5. GtkTreeView → GtkListView Migration

**Critical lists**: clock cities list, run-dialog program list, applet application lists

**Pattern**: GtkListView + GListStore + GtkFilterListModel/GtkCustomFilter + GtkSignalListItemFactory

---

## X11-Only Code (Accepted for Wayland-only target)

### GDK/X11 Patterns Without Wayland Support

| Pattern | Files | Status |
|---------|-------|--------|
| `GDK_IS_X11_DISPLAY` | libwnck-gtk4, nexaris-kbd-gtk4 | X11-only; unused on Wayland |
| `gdk_x11_display_get_xdisplay()` | multiple | Keep behind `#ifdef GDK_WINDOWING_X11` |
| `gdk_screen_get_*` | 60+ files | Replace with `gdk_display_get_monitor_*` + `GdkMonitor` |
| `XKBlib.h` includes | nexaris-settings-daemon/plugins/keyboard/ | X11-only; keyboard bridge bypasses |

### Accepted Limitations

- `libwnck-gtk4` links but X11-only (wncklet uses xfw-lite shim instead)
- `nexaris-kbd-gtk4` keyboard visuals are X11-only
- Marco window manager removed (Wayland-only direction via Wayfire)

---

## Theme Support Status

### libAdapta Theming

- **19 desktop themes** in package
- **17** provide `gtk-4.0/libadapta-1.5/{general,other,border}.css`
- **Only 2** (YaruGreen, YaruOk) provide complete native GTK4 `gtk.css` theme
- Theme validation: `python3 nexaris-themes-master/desktop-themes/validate-theme-css.py --gtk-version 4`

**Recommendation**: Prefer libAdapta for new GTK4 apps on traditional desktops

### GTK3 Theme Fallback

- Themes fall back to normal Adwaita look if no libAdapta support
- During transition, themes should ship both GTK3 and GTK4 variants

---

## Build & Test Commands

### Verify Zero Deprecation Warnings

```bash
source ./nexaris-env.sh
meson setup builddir -Denable-deprecation-flags=true
meson compile -C builddir
# Check for zero deprecation warnings in build output
```

### Check X11-Only Code Patterns

```bash
# Search for GDK_X11 usage without proper guards
grep -rn "GDK_IS_X11_DISPLAY" --include="*.c" --include="*.h" | grep -v "#ifdef" | grep -v "#endif"

# Search for gdk_x11 without conditional compilation
grep -rn "gdk_x11_display_get_xdisplay" --include="*.c" --include="*.h" | grep -v "#ifdef GDK_WINDOWING_X11"

# Search for deprecated GTK3-only .ui properties
grep -rn "can-focus\|visible.*True\|receives_default\|use_underline\|homogeneous" --include="*.ui"
```

### Run Component-Specific Tests

```bash
# For nexaris-control-center
cd nexaris-control-center-master
meson setup builddir -Ddisable-applet=true  # or specific capplets
meson test -C builddir

# For Nexarispanel
cd nexaris-panel-master
meson setup builddir
meson compile -C builddir
meson test -C builddir
```

---

## Success Criteria Checklist

- [ ] All 6 unported capplets ported or removed
- [ ] Zero deprecation warnings with `-Denable-deprecation-flags=true`
- [ ] All capplets link against `libgtk-4.so.1`
- [ ] No GDK/X11-only code without `#ifdef` guards
- [ ] All `.ui` files GTK4-compatible
- [ ] `meson test` passes for Nexariscontrol-center
- [ ] Runtime-verified in headless wayfire session
- [ ] libAdapta theming support verified