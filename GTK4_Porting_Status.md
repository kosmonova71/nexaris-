# MATE Desktop GTK4 Porting Status

> **Updated after hands-on build audit + porting work.** Earlier revisions of
> this document overstated readiness (e.g. "marco: build only"). The table
> below reflects what was actually verified by building each component
> against GTK 4.24 in this environment.

## Executive Summary

- **mate-panel GTK4 build links and works**: `mate-panel`, `clock-applet`,
  `notification-area-applet`, and `wnck-applet` all compile and link.
- **Wayland support**: wncklet Wayland backend files are ported to GTK4 and
  syntax-verified, but remain **disabled at build time** — the released
  `libxfce4windowing-0` (4.20.7) is GTK3-only. meson now capability-checks
  for a GTK4-capable xfw before enabling the backend.
- **marco GTK4 does not build**: the WM core compiles, but `src/ui/` is
  mid-port. The frame layer (`frames.c`, `ui.c`) is an architectural port,
  not a mechanical one — see below.
- **libmateweather-gtk4 is a real port**: upstream sources vendored,
  builds and links; weather fetch + location/timezone widgets verified
  working (widgets still use GTK4's deprecated widget API — see below).

## Verified Build Status

| Component | GTK4 build | Notes |
|-----------|-----------|-------|
| libmate-desktop | ✅ links | |
| mate-session-manager | ✅ links | all binaries build |
| mate-panel | ✅ links | panel + 3 applets |
| libwnck-gtk4 | ✅ links | `libwnck-4.so` real port |
| mate-menus | ✅ links | |
| marco | ❌ fails | `src/ui/` GTK3-only remnants |
| libmateweather-gtk4 | ✅ links | real upstream port; widgets on deprecated GTK4 API |

## mate-panel — ported in this pass

- `mate-panel/wayland-backend.c` + `.h`: GTK4-compatible panel Wayland
  backend (gtk4-layer-shell / gtk-layer-shell detection).
- `applets/wncklet/wayland-backend.c`, `wayland-window-menu.c`,
  `wayland-workspace.c`: fully ported to GTK4 — `GtkPopover`/`GtkBox`
  context menus (replacing `GtkMenu`/`GtkMenuItem`), `GtkGestureClick`,
  `GtkEventControllerScroll`, `GtkDragSource`/`GtkDropTarget`, GTK4 icon
  APIs, `gtk_widget_add_tick_callback`, `gtk_box_reorder_child_after`,
  `gdk_content_provider_new_for_bytes`.
- `meson.build`: `gtk4-layer-shell-0`/`gtk-layer-shell-0` detection plus a
  compile capability check on xfw headers. **Honest gating**: a GTK3-only
  xfw makes the backend stay disabled instead of failing or silently
  mis-enabling.
- Tasklist grouping, workspace movement, scrolling, drag reorder,
  context-menu actions, and activation are preserved in the GTK4 path.

### Warning-cleanup pass (polish)

- `gtk_widget_show()`/`gtk_widget_hide()` → `gtk_widget_set_visible()`
  across mate-panel + clock applet (110 sites; exists in GTK 3.24 too, so
  dual-stack safe). Signal-callback uses got small wrappers.
- `gtk_show_uri()`/`gtk_show_uri_full()` → `g_app_info_launch_default_for_uri()`
  — this also revives the previously dead error-dialog paths (the old
  calls passed `NULL` for `GError **`).
- `gtk_css_provider_load_from_data()` → `gtk_css_provider_load_from_string()`.
- Fixed real bugs: uninitialized `GtkStyleContext` in clock.c
  `calculate_minimum_height()`, misleading-indentation `NORMALIZE()`
  macro in clock-sunpos.c, cairo signedness in window-list.c.
- Removed dead GTK3-only functions/variables and fixed const-correctness,
  unused-result, and missing-prototype warnings.
- **Deprecation cleanup complete**: full `meson compile -C builddir_gtk4`
  rebuild with `-Denable-deprecation-flags=true` now produces **zero**
  deprecation warnings and zero warnings overall (was ~493 at the start
  of the cleanup). Real ports done:
  - `GtkTreeView`/`GtkListStore`/`GtkTreeModelFilter` → `GtkListView` +
    `GListStore` + `GtkFilterListModel`/`GtkCustomFilter` +
    `GtkSignalListItemFactory` rows (clock cities list, run-dialog
    program list, add-to-panel applet/application lists).
  - `GtkComboBox`/`GtkComboBoxText` → `GtkDropDown` + `GListStore`
    (clock prefs, properties dialog, ditem editor) and a
    `GtkEntry` + history `GtkPopover`/`GtkListView` for the run dialog.
  - `GtkEntryCompletion` (fully removed from GTK4) → small inline
    completer in panel-run-dialog.c driven by the existing
    `completion_items` list.
  - `GtkFileChooserNative`/`GtkFileChooser` → `GtkFileDialog` async
    (ditem editor, properties dialog, run dialog).
  - `GtkMessageDialog`/`GtkDialog` → `PanelDialog`/`PanelMessageDialog`
    helpers in libpanel-util (core) and new `mate_panel_dialog_*` helpers
    in libmate-panel-applet (applets: fish, wncklet, clock).
  - `GtkCellRenderer*` columns → custom list-item factory rows;
    accel column rendered via `gtk_accelerator_get_label()`.
  - `gdk_x11_*`, pixbuf→texture/cairo, and unreplaceable style-context
    queries wrapped in `libmate-panel-applet/mate-panel-compat.h`
    (`panel_*` wrappers, deprecation warnings suppressed locally).
  - Hierarchical add-to-panel tree flattened to a single-level list
    with depth indentation (expand/collapse UI dropped; all add/drag/
    search behavior preserved).

**Blocked on**: a GTK4-capable `libxfce4windowing` (xfce git master; not
in any released tarball yet). Until then the wncklet Wayland backend
stays off — this is correct behavior, not a bug.

## marco — partial port, frame layer is the hard part

Ported and individually compiling under GTK4:

- `fixedtip.c` — GTK4 popup + CSS + Xlib positioning
- `resizepopup.c`, `tile-preview.c` — GTK4 drawing-area/event APIs
- `metaaccellabel` — reimplemented as `GtkBox` (no custom snapshot needed)
- `menu.c` — `GtkPopover` + `GtkBox` + `GtkButton`/`GtkCheckButton` window
  menu with nested workspace popover
- Aux GTK3-only programs gated out of the GTK4 build: theme-viewer,
  testgradient, wm-tester, tools

**Not done — `frames.c` / `ui.c` / `theme.c` / `tabpopup.c`:**

The frame layer cannot be mechanically ported. GTK3 created bare child
`GdkWindow`s per window frame and routed X input/draw through GTK event
vfuncs (`draw`, `button_press_event`, `motion_notify_event`, …) and
`gdk_window_set_user_data`. GTK4 removed `GdkWindow`, those vfuncs, and
event synthesis entirely (`display.c`'s `maybe_send_event_to_gtk` already
returns FALSE under GTK4).

`GtkWindow`-per-frame is **not viable**: a GtkWindow is always a toplevel,
so marco would try to manage its own frame windows (recursion), and GTK4
has no override-redirect. The required design — same as mutter — is:

- Frame windows stay **raw X11 windows** (they already are: `frame->xwindow`)
- Painting via **cairo-xlib** onto the frame window (the existing
  `meta_frames_paint_to_drawable` is already pure cairo)
- Input routed through marco's own `XNextEvent` loop in `display.c`
  (frame windows already select Button/Motion/Enter/Leave/Exposure via
  `core/frame.c` `EVENT_MASK`; events currently arrive with
  `window == NULL` and are dropped)
- GTK remains only for the offscreen `MetaFrames` style/pango hub,
  menus, and tooltips

This is a rewrite of ~2000 of frames.c's 3111 lines plus new plumbing
through `ui.c`, `ui.h`, and `display.c`. It is the single largest
remaining piece of the whole migration and needs a dedicated effort.

## libmateweather — real GTK4 port (was a stub)

`libmateweather-gtk4` now builds the **real upstream library**
(vendored from `mate-desktop/libmateweather` into `src/` + `data/`),
replacing the compile-only `stub.c` (deleted). Meson build generates
`mateweather-enum-types.{c,h}` via glib-mkenums and `Locations.xml`
via `xmllint --noblanks --dtdvalid` (English/C locale only — the
per-locale `Locations.<lang>.xml` msgfmt variants are not generated
yet; `po-locations/` was not vendored).

GTK3→GTK4 notes:

- The GTK-facing pieces (`location-entry.c`, `timezone-menu.c`,
  `mateweather-xml.c`) still use `GtkTreeModel`/`GtkTreeStore`/
  `GtkComboBox`/`GtkEntryCompletion`/`GtkCellRenderer`, which GTK4
  continues to ship in `gtk/deprecated/`. They compile and **work**
  under GTK4 (verified: both widgets instantiate and function on
  Wayland), but emit ~68 deprecation warnings — a future cleanup
  should move to `GListModel`/`GtkListView`/`GtkPopover`/`GtkDropDown`.
- Only mechanical fixes were needed: `gtk_entry_set_text()` →
  `gtk_editable_set_text()`, `ZONEINFO_DIR`/`GETTEXT_PACKAGE`/
  `MATELOCALEDIR`/`MATEWEATHER_XML_LOCATION_DIR` moved into a meson-
  generated `config.h`, `-lm` linked.
- `mateweather-xml.h` is now installed publicly (upstream does;
  the stub hadn't).
- libsoup-3.0 `-devel` files are vendored under `local-rpms/usr/`
  (headers + .pc + .so symlinks, `Requires.private` stripped since
  only shared linking is used).

**Verified**: `libmateweather.so` builds warning-free (except the
deprecated-widget notices), installs headers/lib/data/`.pc` correctly,
`mateweather_location_new_world()` parses the full Locations.xml
hierarchy (9 regions → countries → adm1 → cities → stations),
`weather_info_new()` fetches and parses live METAR data
(`KJFK` → valid, temp, icon), and `MateWeatherLocationEntry` /
`MateWeatherTimezoneMenu` instantiate and respond correctly under
GTK4 on Wayland. Installed to `stage/usr`; the clock applet resolves
it via `mate-env.sh`. Weather features in the clock applet should
now be functional — runtime verification in a full session pending.

## Wayland status

| Piece | State |
|-------|-------|
| mate-session-manager Wayland session | `startmatewayland` + `mate-wayland.desktop` + wayfire.ini shipped; builds |
| mate-panel core Wayland (layer-shell) | **builds and links** with `-Denable-wayland=enabled` (needs `source mate-env.sh` for vendored gtk4-layer-shell) |
| wncklet window list on Wayland | ported to GTK4, **disabled**: needs GTK4-capable xfw |
| marco on Wayland | not needed — Wayfire is the compositor; marco GTK4 still unbuildable |
| X11 runtime path | panel verified building; runtime smoke test pending a session |

### mate-panel Wayland fixes (this pass)

The GTK4 Wayland build had never been compiled (`install.sh` forced
`-Denable-wayland=false`, and even then passed invalid `true`/`false`
values to `feature` options). Fixes made to get a green
`-Denable-wayland=enabled` build:

- 12 files used the GTK3 header `<gdk/gdkwayland.h>` / `<gtk-layer-shell.h>`
  unconditionally under `HAVE_WAYLAND`; now `#ifdef HAVE_GTK4` selects
  `<gdk/wayland/gdkwayland.h>` / `<gtk4-layer-shell/gtk4-layer-shell.h>`.
- `panel-action-button.c`: the `HAVE_WAYLAND` shutdown dialog was GTK3 API
  (`gtk_button_set_image`, `gtk_box_pack_start`, `gtk_widget_destroy`,
  `gtk_widget_show_all`, `GTK_ICON_SIZE_*`). Ported to GTK4 with a
  image+label button helper (`gtk_button_set_child`, `gtk_box_append`,
  margins, `gtk_window_destroy`/`gtk_window_present`,
  `gtk_label_set_mnemonic_widget` for mnemonics).
- `wayland-backend.c`: `gtk_layer_set_keyboard_interactivity` →
  `gtk_layer_set_keyboard_mode(..., KEYBOARD_MODE_NONE)` on GTK4.
- `clock.c` `position_calendar_popup`: the Wayland branch used GTK3
  `GdkWindow` APIs that don't exist in GTK4. Rewrote for GTK4: reconstructs
  the panel rect from the panel's own layer-shell anchors/margins +
  monitor geometry, gets the button offset via `gtk_widget_compute_bounds`,
  applies the same placement rules as the X11 path, then anchors the popup
  top-left with margins and sets `KEYBOARD_MODE_ON_DEMAND`.
- `install.sh`: `feature` options now get `enabled`/`disabled`/`auto`
  (`-Denable-wayland=auto`, `-Denable-debug=disabled`, etc.); previously
  `true`/`false` made `meson setup` fail.

## Wayland runtime test — session boots (headless)

`test-wayland-session.sh` now boots a real session end-to-end:

- **wayfire 0.10.1** was not installed anywhere; `sudo dnf` was unavailable,
  so the Fedora RPM closure (`dnf download --resolve wayfire`, ~100 RPMs)
  was extracted into `local-rpms/usr` — only the libs missing from the
  system were copied (`libwlroots-0.19`, `libwf-utils`, `libwf-config`,
  `libseat`, `libliftoff`, `libxcb-errors`, `libwayfire-blur-base`,
  wf-shell gtkmm stack). Plugins live in `local-rpms/usr/lib64/wayfire`.
- `test-wayland-session.sh` exports `WAYFIRE_PLUGIN_PATH`,
  `WAYFIRE_PLUGIN_XML_PATH`, and `WAYFIRE_DEFAULT_CONFIG_BACKEND`
  (Fedora's wayfire hardcodes `/usr/lib64/wayfire` for the config backend).
- wayfire data (`share/wayfire` protocols/metadata/css) copied to
  `stage/usr/share/wayfire`.
- `wayfire.ini.in` updated for wayfire 0.10: removed `ext-toplevel`,
  `ext-workspace`, `security-context-v1` (not shipped in Fedora's
  wayfire package — they live in a separate plugin source) and converted
  `[command]` bindings to the `always_binding_*` API (`binding_*` is
  dead; `release/repeatable_binding_*` still log harmless "no default"
  errors per command).

Verified running (~40 s, headless/pixman): `wayfire`, `mate-session`,
`mate-panel` stable; `wf-background`, caja desktop instance, xdg-desktop-
portal, gvfs monitors, gnome-keyring, evolution-data-server all spawn.
Known noise: `org.freedesktop.systemd1` activation failures (no user
systemd in the dbus-run-session env), `org.a11y.Bus` permission denied,
GLES2-only plugins (invert/switcher/animate effects) disabled under the
pixman renderer, layer-shell exclusive-zone warning from mate-panel.

Since then: `cage` was vendored for the nested/visible path (see
"Wayland runtime test — nested session verified" below), and
`mate-terminal` + `mate-settings-daemon` GTK4 builds now exist and run
(see their sections). Remaining gaps for a *usable* session: the
cage-nested or real-DRM backend (no headless-visible output), the
and caja's unfinished GTK4 interactions. (The ext-* gap is smaller
than feared: `foreign-toplevel` — the ext-foreign-toplevel-management
implementation GTK4/wlroots clients need — is already vendored and
enabled in wayfire.ini. `ext-workspace-v1` has no wayfire plugin at
all; wayfire-plugins-extra requires wayfire >= 0.11 and doesn't ship
it either.)

## mate-terminal — GTK4 port: runtime-verified on Wayland

`mate-terminal` GTK4 builds clean and **runs under Wayland** (tested
inside the nested cage/wayfire session and standalone against
`wayland-2`). Fixes this pass:

- X11-only calls (`gdk_x11_display_get_xdisplay`, X11 window IDs,
  geometry) guarded by `#ifdef GDK_WINDOWING_X11` +
  `GDK_IS_X11_DISPLAY()` runtime checks in `terminal.c`,
  `terminal-app.c`, `terminal-util.c`, `terminal-window.c`.
- Shortcut actions: `gtk_shortcut_action_parse_string("win.*")`
  returns NULL — switched to `gtk_named_action_new()` and
  `gtk_callback_action_new()` for parameterized goto-tab.
- `gtk_shortcut_new()`/`gtk_shortcut_controller_add_shortcut()`
  ownership fixed (no premature unrefs; `managed_shortcuts` holds
  borrowed pointers owned by the controller).
- `terminal_window_list_screen_containers()`: `gtk_widget_get_first_child()`
  on a GtkNotebook returns internal widgets, not pages — switched to
  `gtk_notebook_get_n_pages()`/`gtk_notebook_get_nth_page()`.
- Tabs-menu notebook signal connects needed `G_CONNECT_SWAPPED`
  (callback receives the menu, not the notebook).
- `g_menu_item_set_action_and_target_value()` takes ownership of the
  target `GVariant` — removed three erroneous `g_variant_unref()`s that
  caused use-after-free crashes in the profile/encoding/size menus.
- `"dispose"`/`"contents-changed"` are not GTK4 signals — `dispose`
  connects changed to `"destroy"` (terminal-app.c, profile-editor.c,
  terminal-encoding.c); clipboard `contents-changed` connect guarded
  by `g_signal_lookup` (X11-only signal).

Remaining noise: one benign `gtk_widget_compute_bounds` critical
(non-fatal). Installed to `stage/usr/bin/mate-terminal`.

## mate-settings-daemon — GTK4 port: builds, runs on Wayland

The tree was already GTK4 (`gtk4` in configure.ac, gtk-layer-shell
Wayland hooks). Autotools build in `builddir/`, installed to stage
(`stage/usr/libexec/mate-settings-daemon`, plugins in
`stage/usr/lib/mate-settings-daemon/`).

Verified running inside the Wayland session — daemon stays alive,
plugins load. Expected Wayland limitations (graceful, by design):

- xsettings plugin disabled (X11-only).
- background plugin requires X11 — disabled.
- clipboard plugin needs `ext-data-control-v1` (not in wayfire) —
  disabled.
- `org.gnome.SessionManager`/media-keys GrabMediaPlayerKeys calls
  fail — no GNOME session services; mate-session provides its own
  endpoints where implemented.

`wlrandr` plugin deliberately not built: it is GTK3-only
(GtkMenu/GtkStatusIcon UI + ayatana-appindicator tray, which has no
GTK4 equivalent). The plugin source is kept for a future port;
`plugins/Makefile.am` lists it under `disabled_plugins`.

Follow-up fixes this pass:
- `configure.ac`: `gtk-layer-shell-0` → `gtk4-layer-shell-0`
  (the GTK3 .pc was injecting `-I/usr/include/gtk-3.0` ahead of GTK4
  and breaking every TU that included `<gdk/gdk.h>`), and the
  `gdk/gdkwayland.h` check updated to GTK4's
  `gdk/wayland/gdkwayland.h`.
- Wayland detection (`HAVE_WAYLAND`) kept for the clipboard plugin
  (ext-data-control-v1), but the GTK3-only Wayland background manager
  (`msd-background-manager-wayland.c`) is decoupled behind a new
  `BUILD_WAYLAND_BG` conditional that is currently false — wallpaper
  on Wayland is provided by wayfire's `wf-background` for now.

### X11/Wayland audit fixes (this pass)

A workspace-wide audit of unguarded X11 usage found the core shell is
almost entirely behind `GDK_WINDOWING_X11` + `GDK_IS_X11_DISPLAY()`
guards. Fixed the real leftovers:

- `plugins/xsettings/wm-common.c`: GTK4 compile break — `GDK_ROOT_WINDOW()`
  and `gdk_x11_get_xatom_by_name()` (removed in GTK4) replaced with
  `gdk_x11_display_get_xrootwindow()` and
  `gdk_x11_get_xatom_by_name_for_display()`; added `GDK_IS_X11_DISPLAY()`
  runtime bail-outs so it is a no-op on Wayland.
- `plugins/keyboard/delayed-dialog.c`: added missing
  `GDK_IS_X11_DISPLAY()` checks — previously called
  `GDK_DISPLAY_XDISPLAY()` on Wayland displays (NULL-deref crash when a
  delayed dialog appeared).
- `libmatekbd-gtk4`: `matekbd_indicator_global_init`,
  `matekbd_status_global_init`, and `matekbd_keyboard_drawing_init` no
  longer call `GDK_DISPLAY_XDISPLAY()`/`XkbQueryExtension` on non-X11
  displays (would have segfaulted on Wayland); removed a duplicate
  `gdkx.h` include and two stray `printf()`s in keyboard-drawing.c.
  Verified with `gcc -fsyntax-only` (0 errors).

Remaining known X11-only-with-no-fallback areas (by design or dormant):
panel force-quit stub, keybindings/media-keys/mouse/keyboard settings
plugins, clipboard (needs ext-data-control-v1), startup notification
(disabled in libmate-desktop), wncklet window list (needs GTK4
libxfce4windowing), libwnck itself is X11-only.

## Wayland runtime test — nested session verified

`test-wayland-session.sh --nested` runs wayfire inside `cage` (a
visible window on the host GNOME Wayland session), with wayfire using
`WLR_BACKENDS=wayland`. `XDG_CONFIG_DIRS` now includes
`stage/usr/etc/xdg` so xdg autostart entries (mate-settings-daemon,
etc.) are found — note the path must end in `/xdg`.

Verified stable (~60 s+): `wayfire`, `mate-session`, `mate-panel`,
`mate-settings-daemon`, caja (desktop instance exits early, as
before), gvfs/portal/keyring/evolution-data-server spawn.

Still needed for a *usable* session: real DRM seat or keep using the
cage-nested path, and finishing caja's GTK4 interactions (see the
caja section — it now gets through UI-manager/menu setup but still
dies in view construction).

Done: build files (gtk4/vte-2.91-gtk4, optional itstool/help),
TerminalInfoBar reimplemented as GtkBox (GtkInfoBar removed), close
button, tab label, screen container, search dialog, terminal.c
(g_main_loop, X11 _NET_CURRENT_DESKTOP via Xlib), terminal-encoding,
skey-popup + skey-challenge.ui, profile-manager/profile-new-dialog
.u, profile-preferences.ui (GtkDialog→GtkWindow, ComboBox→DropDown,
RadioButton→CheckButton, FileChooserButton→Entry, ColorButton→
ColorDialogButton, FontButton→FontDialogButton, Alignment→Box,
ListStores dropped) + profile-editor.c rewrite (dropdown string
models, GtkFileDialog icon picker, scroll gesture), terminal-util
(GtkUriLauncher, editable/color-dialog APIs).

Remaining (all GTK3-only APIs, intertwined):
- terminal-window.c + terminal-window.h (~1500 errors):
  GtkUIManager/GtkAction/GtkActionGroup/GtkToggleAction/GtkRadioAction
  menus & accels — needs GMenu/GSimpleAction + GtkShortcutController
  redesign. Largest single remaining chunk.
- terminal-accels.c (~100 errors): GtkAccelGroup/GtkAccelMap editor —
  needs custom accel store + GtkEventControllerKey matching.
- terminal-tabs-menu.c (~90 errors): tab "Windows" menu — needs GMenu
  rebuild.
- keybinding-editor.ui/find-dialog.ui still contain GtkTreeView —
  need GtkListView rewrites (encodings dialog too).

DONE this pass — terminal-screen.c compiles clean against GTK4+VTE 0.84:
- widget vfuncs: draw→snapshot (tiled GdkTexture bg via
  gtk_snapshot_append_texture), button_press/popup_menu→
  GtkGestureClick "pressed" (ctrl+click URL/hyperlink + right-click
  popup via SHOW_POPUP_MENU), drag_data_received→GtkDropTarget "drop"
  (G_TYPE_STRING/STRV/BYTES: uri lists, text, x-color), style_updated/
  hierarchy_changed removed (colors updated in realize + profile set).
- VTE 0.84: check_hyperlink_at/check_match_at(x,y), match_set_cursor_name.
- Removed: GtkBindingSet F10 hack, GtkTargetList, gtk_widget_get_toplevel,
  app-paintable transparency (VTE bg alpha only now), GDK_WINDOW_XID→
  gdk_x11_surface_get_xid, gtk_box_pack_start→append, InfoBar GTK3 calls.
- NOTE: TARGET_TAB (GTK_NOTEBOOK_TAB inter-window tab drag) and the
  custom MIME targets (bgimage/reset-bg/moz/netscape-url) are NOT yet
  re-implemented in the GTK4 drop path — need GtkDropTargetAsync or
  extra targets + GdkContentFormats if those drops must be preserved.

## Caja — mechanical GTK4 sweep + autotools build verification

`caja` is now declared against GTK4 (`gtk4 >= 4.10.0` in configure.ac,
`gail-3.0` dropped, `gtk-layer-shell-0`→`gtk4-layer-shell-0`, libnotify
made optional, unconditional `-lnotify`/`$(POPT_LIBS)` linkage removed,
`mate-submodules/libegg` submodule populated and ported).

**Autotools build now works end-to-end** (local toolchain bootstrapped
from SRPMs into `~/MATE/local-tools`, `gtk-doc.m4`/`gobject-introspection.m4`
stubs added, `gla11y.mk` made tolerant of missing gla11y). `autoreconf`,
`configure`, and `make` all succeed; `src/caja` links into a working
8.7 MB binary.

**Runtime smoke test**: `src/caja --version`, `--help`, `--check`, and a
real `caja /tmp` launch on X11 all run. The app creates a navigation
window, loads a directory, and stays alive for 30+ s without crashing.

**Wayland runtime (this pass)**: `caja` launches under wayfire and gets
much further — past UI-manager parsing, action setup, bookmarks-menu
refresh, and into icon-container/sidebar construction — but still
dies during window/view setup. Three real bugs fixed in
`libcaja-private/caja-ui-manager-gtk4.c`:

- `ui_merge_children()`: iterated `src->children` while calling
  `g_list_remove()` on the same list — `g_list_remove` frees the GList
  cell the iterator's `next` pointed into (heap corruption → SIGSEGV in
  `ui_node_free`). Rewritten as unlink-then-process.
- `ui_node_remove_merge_id()`: the merge-id-match branch never
  advanced the iterator, re-reading a freed list cell. Now always
  advances via a saved `next`.
- Compat `GtkAction` registered no GObject properties, so
  `g_object_new(..., "name", ...)` left `action->name` NULL →
  `strcmp(NULL)` crash in `gtk_action_group_get_action`. Added full
  GTK3-style `set_property`/`get_property` + installed properties
  (name/label/short-label/tooltip/stock-id/shortcut/accel/icon-name/
  sensitive/visible/is-active/gicon/use-action-appearance/hide-if-empty).

Wayland window-construction crashes — **fixed** (ASan-verified). Three
more real bugs in `libcaja-private/caja-ui-manager-gtk4.c` and
`src/caja-navigation-window-menus.c`:

- `gtk_action_group_add_action` heap-buffer-overflow: compat
  `GTK_IS_ACTION` returns TRUE for any object, and `CajaViewAsAction`
  is a plain `GObject` — `action->group = group` wrote past the
  instance. The bogus "ViewAs" registration was removed (only the
  unimplemented toolbar toolitem referenced it).
- `gtk_ui_manager_remove_action_group` use-after-free: wrote
  `action_group->manager = NULL` after `g_object_unref()`; reordered.
- `action_sync_gaction` → `GSimpleAction` notify::enabled while
  `GtkPopoverMenu` widgets were unrealized crashed inside GTK's
  menu-tracker sensitivity propagation (`gtk_widget_set_sensitive` →
  `gtk_widget_get_scale_factor` → `gdk_display_get_monitors` →
  `g_list_model_get_item` on a stale widget root). Action→GAction
  enabled/state sync is now deferred to idle time.

`caja /tmp` now constructs a window and stays alive 25s+ under ASan
with zero reports in both headless and nested wayfire sessions.
Remaining GTK-CRITICAL noise (`gtk_image_set_from_paintable`,
`gtk_snapshot_append_cairo bounds`, `GtkSpinner:active`) is from still-
stubbed drawing paths, not memory errors.

Beyond that, the known stubbed areas (event signals, DnD, GtkMenu
widgets) still need the real port.

GTK4 button-hierarchy fix (this pass): `GtkCheckButton` is NOT a
`GtkToggleButton`/`GtkButton` in GTK4 (siblings under `GtkWidget`), so
all `gtk_button_*`/`gtk_toggle_button_*` calls on check buttons failed
silently — every `EelLabeledImageCheckButton` (emblems, permissions)
and the open-with "remember" checkbox rendered as identical empty
widgets. Compat shims now dispatch child/label/active setters across
all three button families; verified via widget-tree dump (each check
button now contains its `EelLabeledImage` child, zero invalid-cast
criticals).

Runtime fixes made during verification:
- `eel-accessibility.c`: label/widget relation setup was a no-op-able
  GTK3-ism; made it a no-op (GTK4 manages those relations itself) —
  was flooding ~6 M warnings/sec.
- `caja-notebook.h`: instance/class structs padded to GTK4's opaque
  `GtkNotebook` sizes (instance 248 B, class 496 B).
- `caja-view-as-action.c`: `parent_class` was never set (NULL-deref in
  finalize).
- `fm-icon-view.c`/`fm-list-view.c`/`fm-desktop-icon-view.c`/
  `fm-directory-view.c`: view content widgets now go inside the
  internal `GtkScrolledWindow` (`view->scrolled_window`) instead of
  `gtk_container_add` on the view itself.
- `caja-side-pane.c`: GtkPopover no longer eagerly shown in init
  (crashes before window realization).
- `caja-icon-container.c`: `snapshot` chained to parent class instead
  of NULL (GTK crashes calling NULL vfunc).
- `caja-location-bar.c`: `gtk_style_context_get` color query can
  return NULL in GTK4 — guarded.
- `fm-desktop-wayland-bg-dialog.c`: `GtkFileChooserButton` (removed in
  GTK4) replaced with entry + `GtkFileChooserDialog` browse button.
- `caja-desktop-window.c`: `gdk/gdkwayland.h` → `gdk/wayland/gdkwayland.h`.

**Every `.c` file passes `gcc -fsyntax-only` against GTK4 headers**
(verified via a per-file harness; the autotools build above is the
real check and it now passes too).

Key infrastructure:
- `caja-gtk4-compat.h` (repo root, ~3.4k lines): mechanical shims —
  `gtk_container_add` dispatcher, box packing, `gtk_dialog_run` nested
  loop, `gtk_widget_destroy`, `gtk_widget_get_toplevel`, visibility
  macros, missing GDK types (`GdkPoint`, `GdkScreen`, `GdkAtom`,
  `GtkShadowType`), plus placeholder typedefs/no-op stubs for removed
  subsystems (`GtkAction`/`GtkUIManager`/`GtkSelectionData`/`GtkMenu`)
  so legacy call sites still compile.
- `eel/` custom widgets rewritten as real GTK4 widgets: `eel-wrap-table`,
  `eel-image-table`, `eel-labeled-image`, `eel-canvas` (+rect-ellipse),
  `eel-editable-label`, `eel-background(-box)`, `eel-gtk-container` —
  `GtkWidget` subclasses with `measure`/`size_allocate`/`snapshot`
  vfuncs, `GtkEventController*` input, sibling-based child tracking.
- `libegg`: `eggtreemultidnd` rewritten on `GtkDragSource`/
  `GdkContentProvider`; SM-client X11 paths guarded.
- DnD/clipboard partially ported to `GtkDropTargetAsync`/`GdkClipboard`
  in `caja-dnd`, `caja-clipboard*`, `caja-icon-dnd`,
  `caja-tree-view-drag-dest`, `caja-information-panel`, `fm-list-view`.

**Major remaining gaps (compile-clean but functionally stubbed):**
- `GtkUIManager`/`GtkAction`/`GtkMenu` layer is compat stubs — menus,
  toolbars, context menus and action sensitivity have NO runtime
  behavior. Real port to `GMenu`/`GAction`/`GtkPopoverMenu` required.
- `caja-icon-container.c` event handling and `snapshot` are stubbed —
  the desktop/icon view will not draw or respond until ported to
  `GtkEventController*` + canvas snapshot path.
- Many `*_event`/`button_press_event`/`key_press_event`/`configure_event`
  vfunc assignments were removed rather than re-implemented (window
  shortcuts, mouse nav buttons, geometry autosave, icon-container
  input). Needs `GtkEventController*`/`GtkShortcut` pass.
- XDS direct-save, `_NET_WORKAREA` desktop workarea, X11 atom
  conversion, `gtk_widget_style_get` metrics — stubbed/TODO'd.
- ATK accessibility removed everywhere (GTK4 `GtkAccessible` port
  pending).
- `gtk_icon_theme_load_icon`, icon-size args, `eel_pop_up_context_menu`
  signature, `fm_directory_view_get_copied_files_mime_type` rename,
  `caja_icon_dnd_begin_drag` signature, `EelCanvasEvent` replacing
  `GdkEvent*` in canvas item events — API changes downstream consumers
  must respect.
- `caja-freedesktop-generated.{c,h}` needs `gdbus-codegen` at build
  time (already in Makefile.am rules).

## Not started

(mate-settings-daemon has since been built and runtime-verified —
see its section above.)

## Recommendations (updated)

1. **Finish the frames.c raw-X11 rewrite** — it is the only blocker for a
   linkable marco GTK4 build. Scope: frames.h/ui.c/display.c plumbing +
   cairo-xlib expose path + X-event routing to frame handlers.
2. **Wait for GTK4 xfw** before enabling wncklet Wayland; the code is
   ready and the gating is honest.
3. ~~Decide libmateweather~~ — **done**: real upstream port builds,
   links, and fetches weather data (see the libmateweather section).
   Remaining polish: per-locale `Locations.<lang>.xml` generation and
   moving the widgets off GTK4's deprecated widget API.
4. **Runtime-verify** the GTK4 panel under X11 with staged libs before
   claiming shell readiness — many GTK4 objects still call
   deprecated-but-present APIs that are libAdapta-theming risks.

## Session update — menu/action layer ported

`terminal-window.c` (~4900 lines) now compiles clean against GTK4. The
GtkUIManager/GtkAction/GtkActionGroup/GtkAccelGroup stack was replaced with:

- `GSimpleAction`s on a `GSimpleActionGroup` inserted as the `"win"` namespace
- `GMenu`/`GMenuItem` models mirroring `src/terminal.xml` (File/Edit/View/
  Search/Terminal/Tabs/Help + dynamic profiles/encodings/sizes)
- `GtkPopoverMenuBar`-style menubar rebuilt via `terminal_window_rebuild_menubar()`
- `GtkPopoverMenu` (`gtk_popover_menu_new_from_model`) for screen popup and
  notebook tab popup menus, positioned via `gtk_popover_set_pointing_to()`
- `GtkShortcutController` + `gtk_shortcut_trigger_parse_string()` for all
  accelerators, including parameterized `win.goto-tab` (Ctrl+1..9) and
  dynamic profile/encoding/size actions (`win.set-profile`, `win.set-encoding`,
  `win.new-window-profile`, `win.new-tab-profile`, `win.size-to`)
- Event controllers: `GtkGestureClick` (notebook tabs), `GtkEventControllerKey`,
  `GtkEventControllerScroll`, `GtkEventControllerFocus`, `close-request`
- `snapshot` vfunc replacing `draw` (tiled background + transparency fill)
- `GdkClipboard` (`gdk_clipboard_get_formats`, `read_value_async` G_TYPE_STRV
  for URI paste) replacing `GtkClipboard` target/URI requests
- `GdkToplevel` state (`gdk_toplevel_get_state`) replacing `GdkWindow` state
- `gtk_widget_compute_bounds`/`graphene_rect_t` replacing allocations
- Session `save_state` rewritten for GTK4 (no `gtk_window_get_position`,
  geometry saved as cells-only `"WxH"`)

Known regressions to revisit:
- `gtk_window_set_geometry_hints`/`GdkGeometry` dropped — no GTK4 equivalent;
  window resize increments not enforced (VTE still sizes to cells internally)
- `gtk_window_move`/position restore dropped (no GTK4 API)
- Icon-from-file path falls back to icon name only
- `terminal_window_get_ui_manager()` removed (header decl also removed)

`terminal-accels.c` — **done**. The keybinding editor was rewritten off
`GtkAccelGroup`/`GtkAccelMap`/`GtkAccelKey` onto `GMenu` +
accelerator strings; `meson test` passes (2/2) and the binary links
cleanly.

## mate-panel Wayland — runtime-verified rendering (this pass)

The panel now renders correctly at its configured 24px on both toplevels
under the nested Wayfire session. Verified via `grim` screencopy +
widget-tree inspection (gdb):

- **Both bars render applets.** Top: menu bar (Applications/Places/
  Desktop), clock, notification area. Bottom: show-desktop, window-list,
  workspace-switcher.
- **All six objects load in-process.** `MatePanelAppletFrameDBus` frames
  are used for every applet because MATE's in-process applets still speak
  the `org.mate.panel.applet.*` D-Bus protocol — the panel process itself
  owns the factory names (`WnckletFactory`, `ClockAppletFactory`,
  `NotificationAreaAppletFactory`). The separate `*-applet` libexec
  binaries correctly refuse OOP on Wayland; they are not needed.
- **GTK4 fixes that made this work:**
  - `panel-frame.c` / `panel-toplevel.c`: custom `snapshot` vfuncs now
    chain to the parent class so children actually draw (was the cause of
    the "big blank bars" — frames drew background but never children).
  - `panel-toplevel.c` `measure`: fixed requisition so the layer-shell
    surface requests the real 24px, not a huge height.
  - `panel-widget.c`: `PanelWidget` (a `GtkFixed` subclass) got an explicit
    `GTK_TYPE_FIXED_LAYOUT` layout manager; applet insertion switched from
    `gtk_fixed_put()` to `gtk_widget_set_parent()` because positions are
    computed in `panel_widget_size_allocate()`.
- **"Blank" bottom bar was a theme-contrast artifact, not a bug.** The
  wncklet applets currently build placeholder `GtkLabel`s
  ("[Tasklist not supported on this platform]", "[Pager not supported
  on this platform]") because `WNCKLET_HAVE_WAYLAND` is off. Their text is
  light-on-light against the default light panel background, so it was
  invisible; setting a dark panel background confirmed the labels render
  fine. Clock/menu text renders correctly (dark button faces + light
  text, matching the dark theme).
- **Notification area** collapses to ~0px — expected, no StatusNotifier
  items are running in the test session.

### Remaining wncklet Wayland gap (the real blocker)

`WNCKLET_HAVE_WAYLAND` is **disabled**: `libxfce4windowing-0` is not
installed at all (not merely GTK4-incompatible). Until a GTK4-capable xfw
(or a custom backend over `zwlr_foreign_toplevel_manager_v1` +
`ext_workspace_v1`) exists, window-list and workspace-switcher stay as
placeholders. wayfire already has `foreign-toplevel` enabled; it lacks an
`ext-workspace-v1` plugin, so workspace switching would still need a
protocol source or a single-workspace fallback.

### Non-fatal warnings still present

- ~~Invalid GTK3 signal connects~~ — **fixed**: `style-set`/
  `screen-changed` dropped in clock, `size-allocate` replaced by a
  tick callback in window-list, `configure-event` likewise in
  panel-toplevel, `deactivate` replaced by `popdown` wiring for the
  GtkPopover menu bar.
- Repeated `gtk_grid_attach` parent assertions in `wayland-workspace.c`.
- ~~Workspace pager `GtkLabel` min-width + `PagerContainer` baseline
  warnings~~ — **fixed**: `PagerContainer` now forwards baseline.
- ~~Crash-loop when toggling panel background~~ — **guarded**:
  `get_scaled_and_rotated_pixbuf`/`load_background_file` now reject
  NULL images and non-positive region dims (the crash path was
  `gdk_pixbuf_new()` → NULL → pixel loop on NULL `dest`).
