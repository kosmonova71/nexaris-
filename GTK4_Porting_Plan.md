# Nexaris Desktop GTK4 Porting Plan

> **⚠️ SUPERSEDED — read `GTK4_Porting_Status.md` for the accurate state.**
> This plan predates the actual porting work: Phase 1 (libNexaris-desktop),
> Nexarissession-manager, Nexarispanel, libwnck-gtk4, and Nexarismenus now all
> build and link under GTK4. Kept for historical reference only.

## Executive Summary
This plan outlines the steps to port Nexaris Desktop from GTK3 to GTK4, following the 5-phase roadmap from the existing Nexaris Desktop GTK4 Migration Plan. The foundation library `libNexaris-desktop` is the first component to be ported.

## Current State

### ✅ Already Configured
- `Nexarisdesktop-master/meson_options.txt`: `gtk4=true`, `libadapta-theme=true`, `enable-deprecation-flags=true`
- `Nexarisdesktop-master/meson.build`: Conditional GTK4 support already implemented (lines 100-104)
- GTK dependency switches from `gtk+-3.0` to `gtk-4.0` based on `gtk4` option

### 📊 Codebase Analysis (from search of 1194 files)

#### GTK3 Patterns Found Across Codebase:
1. **GdkColor** - 8 occurrences (needs → GdkRGBA)
2. **gtk_init** - 46 occurrences (needs → gtk_init_with_app)
3. **GtkStyle** - 86 occurrences (needs → GtkStyleContext)  
4. **gtk_stock** - 5 occurrences (needs → gtk_dialog_add_response)
5. **gtk_fixed** - 1 occurrence (needs → gtk_layout)
6. **gtk_widget_show/hide** - 100+ occurrences (mostly compatible)
7. **gtk_window_new** - 28 occurrences (compatible with GTK4)
8. **gtk_container_add** - 100+ occurrences (compatible with GTK4)
9. **gtk_main** - 46 occurrences (needs → app-specific)
10. **gtk_widget_set_size_request** - 30 occurrences (compatible with GTK4)
11. **cairo_t** - 69 occurrences (compatible with GTK4)

## Phase 1: libNexaris-desktop Foundation Port

### 1.1 meson_options.txt Changes (Already Done)
```meson
option('gtk4',   type: 'boolean',   value: 'true',   description: 'Build with GTK4 support (experimental)')
option('libadapta-theme', type: 'boolean', value: 'true', description: 'Enable libAdapta theme support')
option('enable-deprecation-flags', type: 'boolean', value: 'true', description: 'Enable GTK3 deprecation flags')
```

### 1.2 meson.build Changes (Already Partially Done)
- Lines 100-104: Conditional GTK dependency
- Lines 91-98: libAdapta theme support define

### 1.3 Source Code Changes Required

#### A. Replace GdkColor with GdkRGBA
**Files affected**: Various across codebase
**Pattern**: `GdkColor` → `GdkRGBA`
**Example change**:
```c
// GTK3
GdkColor color;
gdk_color_parse("blue", &color);

// GTK4
GdkRGBA rgba;
rgba = (GdkRGBA) {0, 0, 1, 1};  // r, g, b, alpha (0.0-1.0)
```

#### B. Replace gtk_init with gtk_init_with_app
**Files affected**: test files, main entry points
**Pattern**: Single `gtk_init(&argc, &argv)` → `GApplication` approach
**Example change**:
```c
// GTK3
int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);
    // ... rest of main
}

// GTK4 requires GApplication
int main(int argc, char *argv[]) {
    GApplication *app = gtk_application_new("org.nexaris.desktop", G_APPLICATION_DEFAULT);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
```

#### C. Replace GtkStyle with GtkStyleContext
**Status**: Already partially implemented (many files use `gtk_widget_get_style_context()`)
**Remaining**: Update any direct `GtkStyle` struct accesses
**Pattern**: `gtk_widget_get_style()` → `gtk_widget_get_style_context()`

#### D. Replace gtk_stock with modern alternatives
**Files affected**: Nexarissettings-daemon plugins
**Pattern**: `gtk_stock_add()` → `gtk_dialog_add_button()` with named responses
**Example**:
```c
// GTK3
gtk_dialog_add_buttons(GTK_DIALOG(dialog),
    "_Cancel", GTK_RESPONSE_CANCEL,
    "_OK", GTK_RESPONSE_OK, NULL);

// GTK4 - same API still works!
```

#### E. Replace gtk_fixed with gtk_layout
**Files affected**: Nexarispanel/panel-widget.c line 2637
**Pattern**: `GtkFixed` + `gtk_fixed_put()` → `GtkLayout`
**Example**:
```c
// GTK3
GtkFixed *fixed = gtk_fixed_new();
gtk_fixed_put(GTK_FIXED(fixed), widget, x, y);
gtk_container_add(container, GTK_WIDGET(fixed));

// GTK4
GtkLayout *layout = gtk_layout_new(NULL, NULL);
gtk_layout_put(GTK_LAYOUT(layout), widget, x, y);
gtk_container_add(container, GTK_WIDGET(layout));
```

### 1.4 libAdapta Theme Support
**Already configured** in meson_options.txt with `enable_libadapta` option
**Requirements for themes**:
- Themes need `libadapta-1.5` subdirectory inside active GTK theme
- Example: `/usr/share/themes/<theme-name>/libadapta-1.5/`
- Fallback to Adwaita if no libAdapta support

### 1.5 Testing the GTK4 Build
```bash
# From Nexarisdesktop-master directory
meson setup builddir_gtk4 --prefix=/usr -Dgtk4=true -Dintrospection=true -Dgtk-doc=true -Denable-deprecation-flags=true
meson compile -C builddir_gtk4
```

## Phase 2-5: Subsequent Components

### Phase 2: Nexarissession-manager
- Port session management to GTK4
- Update dialog creation patterns
- Replace any GdkColor usage

### Phase 3: marco (Window Manager)
- Major work required for X11 extensions
- Wayland support via Wayfire path
- Replace GdkColor with GdkRGBA

### Phase 4: Nexarispanel + 6 essential applets
- Main menu applet
- Window list / tasklist applet (wncklet)
- Workspace switcher applet
- Notification area / StatusNotifier applet
- Clock applet
- Show Desktop applet
- Evaluate libwnck replacement

### Phase 5: Key Applications
- **Caja** (file manager) - large but high value
- **Nexaristerminal** - if resources allow

### Phase 6: Integration & Polish
- Full libAdapta theming support
- Packaging for major distros
- Dual-stack period (GTK3 + GTK4 builds simultaneously)
- Migration guide for users

## Commands for GTK4 Port

### Build GTK4 version of libNexaris-desktop:
```bash
cd /home/shadowyfigure/Nexaris/Nexarisdesktop-master
meson setup builddir_gtk4 --prefix=/usr \
    -Dgtk4=true \
    -Dintrospection=true \
    -Dgtk-doc=true \
    -Denable-deprecation-flags=true
meson compile -C builddir_gtk4
meson test -C builddir_gtk4
```

### Install GTK4 version:
```bash
meson install -C builddir_gtk4
```

## Priority Order for Porting

1. **libNexaris-desktop** - Foundation library used everywhere
2. **Nexarissession-manager** - Session management critical
3. **Nexarissettings-daemon** - Control center backend
4. **marco** - Window manager (X11 first, then Wayland)
5. **Nexarispanel + 6 applets** - Core shell
6. **Caja** - File manager (large but high value)
7. **Nexaristerminal** - Terminal emulator (if resources allow)

## Timeline EstiNexaris
- **Phase 1 (libNexaris-desktop)**: 2-3 months
- **Phase 2-3 (core shell)**: 6-12 months
- **Phase 4-5 (applications)**: 12-24 months
- **Full migration**: 3-5+ years with 2-4 dedicated developers

## Next Steps
1. Start with libNexaris-desktop GTK4 build testing
2. Fix GdkColor → GdkRGBA replacements
3. Fix gtk_init → gtk_init_with_app where needed
4. Verify libAdapta theme support works
5. Progress to Nexarissession-manager
