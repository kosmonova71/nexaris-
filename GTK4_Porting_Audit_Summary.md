# GTK4 Porting Audit Summary

Based on analysis of the Nexaris codebase (as of 2026-12-26), this document summarizes GTK4 porting status across capplets in nexaris-control-center.

> `GTK4_Porting_Status.md` is the source of truth for verified build/runtime status. This audit summary records per-capplet GTK4 API/deprecation findings.

## Build wiring (all capplets)

All 13 capplet directories are wired into `capplets/meson.build` and build under GTK4 (`dependency('gtk4', version: '>= 4.0.0')`, `-include nexariscc-gtk4-compat.h` forced on every C file):

- `about-me`, `accessibility/at-properties`, `appearance`, `common`, `default-applications`, `display`, `keybindings`, `keyboard`, `mouse`, `network`, `system-info`, `time-admin`
- `windows` capplet removed (X11/marco-dependent; see GTK4_Porting_Status.md)

`time-admin` was ported and added to the build on 2026-12-09 (GTK4_Porting_Status.md pass log). No capplet dir is excluded solely for being GTK3.

## GTK4 `.ui` readiness by capplet

| Capplet | `.ui` requires gtk4 4.0 | Notes |
|---------|------------------------|-------|
| about-me | `nexaris-about-me-*.ui` (3 files) | `mate-about-me-*.ui` remain GTK3-format (`version="1.0"`) |
| accessibility | `at-enable-dialog.ui` | GTK4-compatible |
| appearance | `appearance.ui` (in `data/`) | GTK4 |
| default-applications | `nexaris-default-applications-properties.ui` | GTK4 |
| display | `display-capplet.ui` | GTK4; wlrandr backend only |
| keybindings | `nexaris-keybinding-properties.ui` | GTK4 |
| keyboard | `nexaris-keyboard-properties-*.ui` | GTK4 |
| mouse | `nexaris-mouse-properties.ui` | GTK4 |
| network | `nexaris-network-properties.ui` | GTK4 |
| system-info | `nexaris-system-info.ui` | Still `version="1.0"` (GTK3-format) |
| time-admin | `time-admin.ui` | GTK4 cleanup applied (2026-12-09); 1 residual gtk3 comment |

## Source-code GTK4 deprecation findings by capplet

### about-me (`capplets/about-me/nexaris-about-me.c`)
**GTK4 Deprecations Found:**
- `GdkPixbuf *image` in struct - deprecated in GTK4
- `gdk_pixbuf_new_from_file()` - deprecated in GTK4
- `gdk_pixbuf_loader_new()` - deprecated in GTK4
- `gdk_pixbuf_loader_get_pixbuf()` - deprecated in GTK4
- `gdk_pixbuf_get_height()/get_width()` - deprecated in GTK4
- `gdk_pixbuf_scale_simple()` - deprecated in GTK4
- `gtk_file_filter_add_pixbuf_formats()` - deprecated in GTK4

**Fixes Applied:**
- Changed `GdkPixbuf *image` to `GdkTexture *texture` in `NexarisAboutMe` struct
- Updated `about_me_load_photo()` to convert GdkPixbuf to GdkTexture using `gdk_texture_new_from_pixbuf()`

**Remaining Work:**
- `about_me_update_photo()` needs significant refactoring - contains extensive deprecated GdkPixbuf API:
  - `gdk_pixbuf_loader_new()/write()/close()/get_pixbuf()`
  - `gdk_pixbuf_get_height()/get_width()`
  - `gdk_pixbuf_scale_simple()`
  - `gdk_pixbuf_save_to_buffer()`
  This function handles image scaling and saving to the user's face file and requires careful conversion to GdkTexture/Cairo or keeping GdkPixbuf with deprecation warnings suppressed.

### Accessibility Capplet (`capplets/accessibility/at-properties/`)
**GTK4 Status:**
- UI file (`at-enable-dialog.ui`) is GTK4 compatible (`<requires lib="gtk4" version="4.0"/>`)
- No critical GDK/X11 deprecated API found in main.c

### Default-applications Capplet (`capplets/default-applications/nexaris-da-capplet.c`)
**GTK4 Deprecations Found:**
- `gdk_screen_get_default()` (line 349 in show_dialog()) - should use `gdk_display_get_default()`

**Fixes Applied:**
- Fixed `screen_changed_cb()` to use `gtk_icon_theme_get_for_display()` instead of `gtk_icon_theme_get_for_screen()`
- Replaced `gdk_screen_get_default()` with `gtk_widget_get_display()` + `gdk_display_get_primary_screen()`
- Function signature changed from `(GtkWidget* widget, GdkScreen* screen)` to `(GtkWidget* widget, gpointer capplet_gpointer)`
- Changed `gtk_cell_renderer_pixbuf_new()` to `gtk_cell_renderer_icon_new()` for GTK4 compatibility

### Network Capplet (`capplets/network/nexaris-network-properties.c`)
**GTK4 Status:**
- UI file (`nexaris-network-properties.ui`) is GTK4 compatible
- `gtk_list_store_new()`, `gtk_cell_renderer_text_new()`, `gtk_tree_view_insert_column_with_attributes()` are deprecated GTK3 widget-family APIs still in use; need `GListStore`/`GtkDropDown`/`GtkListView` port

### system-info Capplet (`capplets/system-info/`)
**GTK4 Status:**
- UI file (`nexaris-system-info.ui`) still `version="1.0"` (GTK3-format)
- `GdkScreen` migration needed; `GtkStatusIcon` → `MsdStatusIcon` pattern; `.ui` updates needed
- Source still uses `mate-system-info` naming; partial GTK4 rename applied

## Deprecation status (all capplets)

- No capplet is yet free of deprecated GTK3 API usage (GTK4_Porting_Status.md).
- Remaining deprecated families across capplets: `GtkTreeView`/`GtkListStore`/`GtkComboBoxText`, `GtkDialog`/`GtkMessageDialog` response APIs, `gtk_widget_get_allocation`, `gdk_cairo_set_source_pixbuf`, `gtk_widget_show/hide` (container-level, non-recursive in GTK4 — see caja visibility fix).
- `capplets/common/meson.build` still references `GTK_ENGINE_DIR="/usr/lib/gtk-3.0/3.0.0/theming-engines"` (GTK3 theming engine path; GTK4 has no theming engines).

## Recommended Action Plan

### Phase 1 - Immediate
1. Complete time-admin capplet port (already wired into build; verify runtime under GTK4)
2. Port system-info capplet - `.ui` still GTK3-format, `GdkScreen` migration needed

### Phase 2 - High Priority
3. Port about-me capplet - `about_me_update_photo()` GdkPixbuf refactor
4. Address accessibility capplet settings dialog integration

### Phase 3 - Remaining
5. Port default-applications capplet - `gdk_screen_get_default()` + widget-family APIs
6. Port network capplet - `GtkTreeView`/`GtkListStore` → `GListStore`/`GtkListView`

## Key Success Criteria
- All capplets compile with `-Denable-deprecation-flags=true` → zero new warnings
- All capplets link against `libgtk-4.so.1`
- All `.ui` files carry `<requires lib="gtk4" version="4.0"/>`
- No GDK/X11-only code without `#ifdef` guards
- `meson test` passes for nexaris-control-center

(End of file)
