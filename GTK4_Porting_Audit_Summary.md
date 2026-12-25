# GTK4 Porting Audit Summary

Based on analysis of the Nexaris codebase (as of 2026-12-24), this document summarizes GTK4 porting issues found across capplets in nexaris-control-center.

## Component-Specific Issues

### 1. About-me Capplet (`capplets/about-me/nexaris-about-me.c`)
**GTK4 Deprecations Found:**
- `GdkPixbuf *image` in struct (line 49) - deprecated in GTK4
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
  This function handles image scaling and saving to user's face file and requires careful conversion to GdkTexture/Cairo or keeping GdkPixbuf with deprecation warnings suppressed.

### 2. Accessibility Capplet (`capplets/accessibility/at-properties/`)
**GTK4 Status:**
- UI file (`at-enable-dialog.ui`) is GTK4 compatible (`<requires lib="gtk4" version="4.0"/>`)
- No critical GDK/X11 deprecated API found in main.c

### 3. Default-applications Capplet (`capplets/default-applications/nexaris-da-capplet.c`)
**GTK4 Deprecations Found:**
- `gdk_screen_get_default()` (line 349 in show_dialog()) - should use `gdk_display_get_default()`

**Fixes Applied:**
- Fixed `screen_changed_cb()` to use `gtk_icon_theme_get_for_display()` instead of `gtk_icon_theme_get_for_screen()`
- Replaced `gdk_screen_get_default()` with `gtk_widget_get_display()` + `gdk_display_get_primary_screen()`
- Function signature changed from `(GtkWidget* widget, GdkScreen* screen)` to `(GtkWidget* widget, gpointer capplet_gpointer)`
- Changed `gtk_cell_renderer_pixbuf_new()` to `gtk_cell_renderer_icon_new()` for GTK4 compatibility

### 4. Network Capplet (`capplets/network/nexaris-network-properties.c`)
**GTK4 Status:**
- UI file (`nexaris-network-properties.ui`) is GTK4 compatible
- `gtk_list_store_new()`, `gtk_cell_renderer_text_new()`, `gtk_tree_view_insert_column_with_attributes()` should work in GTK4

## Critical Unported Capplets

Per TODOs_Audit.md, these 6 capplets remain unported:

1. **about-me** - Medium complexity, GtkAboutDialog UI update, .ui property migration
2. **accessibility** - High complexity, X11-specific code needs rewriting (GdkScreen → GdkDisplay/GdkMonitor)
3. **default-applications** - Medium complexity, GtkRecentManager API updates, .ui property stripping
4. **network** - High complexity, StatusIcon → MsdStatusIcon pattern, .ui migration, NetworkManager D-Bus integration
5. **system-info** - Moderate complexity, GdkScreen migration, GtkStatusIcon → MsdStatusIcon, .ui updates
6. **typing-break** - Deleted entirely (never wired into build)

## Recommended Action Plan (from ANALYSIS_SUMMARY.md)

### Phase 1 - Immediate (Highest Impact)
1. Complete time-admin capplet port - .ui already GTK4-ready, reuse libNexarisweather widgets
2. Port system-info capplet - moderate complexity, reuses common patterns

### Phase 2 - High Priority
3. Port about-me capplet - Medium complexity, GtkAboutDialog UI update
4. Address accessibility capplet - High complexity, X11-specific code rewriting

### Phase 3 - Remaining
5. Port default-applications capplet - Medium complexity
6. Port network capplet - High complexity, StatusIcon + D-Bus

### Key Success Criteria
- All capplets compile with `-Denable-deprecation-flags=true` → zero warnings
- All capplets link against `libgtk-4.so.1`
- All capplets runtime-verified in headless wayfire session
- No GDK/X11-only code without `#ifdef` guards
- All `.ui` files GTK4-compatible (no GTK3-only properties)
- `meson test` passes for Nexariscontrol-center