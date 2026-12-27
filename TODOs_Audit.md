## Completed this pass (2026-12-25)

- `gtk_widget_show_all` → `gtk_widget_set_visible(..., TRUE)` sweep across polkit, user-share, caja, caja-actions (12+ sites).
- time-admin already uses GtkDropDown (no GtkEntryCompletion).
- `nexaris-display-settings`: fixed the temporary-configuration confirmation flow (double-free/re-apply on Keep/Revert, timeout committing while the dialog was still open), removed the blocking callback that re-applied freed arrays, preserved an existing primary output in layout normalization, fixed the canvas lookup for the scrolled-window parent, and switched the mirror control to the GTK4 `GtkCheckButton` API (`GtkCheckButton` is not a `GtkToggleButton` in GTK 4.24). Clean rebuild produces zero warnings and the app runs under Wayland with no Gtk-CRITICALs.

---

## Executive Summary
This audit documents all remaining TODOs, known gaps, and follow-up work items for the Nexaris GTK4/Wayland port based on the GTK4_Porting_Status.md (verified status as of 2026-12-05) and TODO.md. The port is largely complete with most components building and running under Wayland, but several high-priority items remain.

---
## Component-Specific TODOs

### Nexarispanel
- [x] GTK4 build links and works: Nexarispanel, clock-applet, notification-area-applet, and wnck-applet all compile and link.
- [x] Wayland support: wncklet Wayland backend is enabled and runtime-verified -- it uses an in-tree xfw-lite shim (applets/wncklet/xfw-lite/) implementing the libxfce4windowing API surface the applets need over zwlr-foreign-toplevel-management_unstable_v1 (which wayfire provides via its foreign-toplevel plugin) plus real workspace support via wayfire's JSON IPC socket (ipc + ipc-rules/vswitch plugins): workspace groups map to wayfire workspace-sets, each exposing the full vwidthxvheight grid as XfwWorkspace cells; activation goes through vswitch/set-workspace, per-window workspace tracking through view-workspace-changed events and window-rules/list-views matching, move_to_workspace through vswitch/send-view, pinned/above/below through wm-actions/*, and show-desktop through wm-actions/toggle_showdesktop. A single-dummy-workspace fallback remains for compositors without the IPC socket. Verified in a headless wayfire session: 4 workspaces enumerated, activation/switching/show-desktop/move all exercised successfully.
- [ ] Force-quit dialog Wayland port (see Known Gaps above)
- [ ] Panel-action-protocol D-Bus export (see Known Gaps above)
- [ ] Warning-cleanup: gtk_widget_show/gtk_widget_hide --> gtk_widget_set_visible across Nexarispanel + clock applet (110 sites; exists in GTK 3.24 too, so dual-stack safe). Signal-callback uses got small wrappers.
- [ ] Warning-cleanup: gtk_show_uri/gtk_show_uri_full --> g_app_info_launch_default_for_uri -- this also revives the previously dead error-dialog paths (the old calls passed NULL for GError **).
- [ ] Warning-cleanup: gtk_css_provider_load_from_data --> gtk_css_provider_load_from_string().
- [ ] Fixed real bugs: uninitialized GtkStyleContext in clock.c calculate_minimum_height(), misleading-indentation NORMALIZE() macro in clock-sunpos.c, cairo signedness in window-list.c.
- [ ] Removed dead GTK3-only functions/variables and fixed const-correctness, unused-result, and missing-prototype warnings.
- [ ] Deprecation cleanup complete: full meson compile -C builddir_gtk4 rebuild with -Denable-deprecation-flags=true now produces zero deprecation warnings and zero warnings overall (was ~493 at the start of the cleanup).
- [ ] GtkTreeView/GtkListStore/GtkTreeModelFilter --> GtkListView + GListStore + GtkFilterListModel/GtkCustomFilter + GtkSignalListItemFactory rows (clock cities list, run-dialog program list, add-to-panel applet/application lists).
- [ ] GtkComboBox/GtkComboBoxText --> GtkDropDown + GListStore (clock prefs, properties dialog, ditem editor) and a GtkEntry + history GtkPopover/GtkListView for the run dialog.
- [ ] GtkEntryCompletion (fully removed from GTK4) --> small inline completer in panel-run-dialog.c driven by the existing completion_items list.
- [ ] GtkFileChooserNative/GtkFileChooser --> GtkFileDialog async (ditem editor, properties dialog, run dialog).
- [ ] GtkMessageDialog/GtkDialog --> PanelDialog/PanelMessageDialog helpers in libpanel-util (core) and new Nexaris_panel_dialog_* helpers in libNexaris-panel-applet (applets: fish, wncklet, clock).
- [ ] GtkCellRenderer* columns --> custom list-item factory rows; accel column rendered via gtk_accelerator_get_label().
- [ ] gdk_x11_*, pixbuf-->texture/cairo, and unreplaceable style-context queries wrapped in libNexaris-panel-applet/Nexarispanel-compat.h (panel_* wrappers, deprecation warnings suppressed locally).
- [ ] Hierarchical add-to-panel tree flattened to a single-level list with depth indentation (expand/collapse UI dropped; all add/drag/search behavior preserved).

### libNexarisweather-gtk4
- [x] Builds with zero warnings, installs headers/lib/data/.pc correctly, meson test passes (test_libNexarisweather).
- [x] Weather fetch and location/timezone widgets verified working, now off the deprecated GTK4 widget API.
- [ ] per-locale Locales.<lang>.xml not generated (po-locations was not vendored).
- [ ] GTK ownership gotcha: gtk_list_view_new(), gtk_filter_list_model_new(), gtk_single_selection_new(), and gtk_drop_down_new() consume the references passed to them (transfer-full), while the set_model/set_factory property setters are transfer-none. Passing an owned ref to a *_new constructor and then unref'ing it is a double-free; the list-item factory must be kept alive via gtk_list_view_set_factory().

### Nexaristerminal
- [x] GTK4 builds clean and runs under Wayland (tested inside the nested cage/wayfire session and standalone against wayland-2).
- [x] All X11 code removed: gdkx.h/Xlib includes, _NET_* atom reads (_NET_CURRENT_DESKTOP, _NET_WM_DESKTOP, _NET_WM_STATE demands-attention), WINDOWID env, workspace tracking, and the x11 pkg-config dep (meson + autotools). Workspace/geometry code now no-ops outside X11.
- [x] libegg/SM-client GTK4 port (verified, default meson setup builds with smclient support: true, ldd shows no libgtk-3, meson test 2/2, and -e 'echo; sleep' runs clean under headless Wayland (cage) with zero Gtk-CRITICALs).
- [x] Drop targets + MIME types restored (terminal-screen.c): the GTK3 target table's non-GType formats (application/x-color, text/x-moz-url, _NETSCAPE_URL, property/bgimage, x-special/Nexarisreset-background, x-special/gnome-copied-files) are now accepted via a GtkDropTargetAsync (payload read async as G_TYPE_BYTES, decoded per type, mirroring the GTK3 drag_data_received switch). Color drops set the profile background, property/bgimage sets the background image, the reset target clears it, and the browser/copied-files formats feed the URI to the shell. Standard uri-list/text/octet-stream drops still go through the existing GtkDropTarget.
- [ ] Benign gtk_widget_compute_bounds critical (one non-fatal occurrence).
- [ ] Deprecation warnings only: GtkTreeView stack in terminal-accels/terminal-encoding, deprecated VTE APIs, gtk_widget_show/hide, g_value_array.

### Nexarissettings-daemon
- [x] GTK4 builds, zero warnings (verified).
- [x] Runs on Wayland (verified in session -- daemon stays alive, plugins load).
- [x] xsettings plugin runs for XWayland clients (its GTK4-invalid monitor signals were replaced with the monitors GListModel items-changed).
- [x] X11-only plugins gated by X11Only=true in their .Nexarissettings-plugin files (Nexarissettings-plugin-info.c skips them on Wayland): a11y-keyboard, keybindings, keyboard, media-keys, mouse, xrandr -- plus xrdb, which was missing the flag and is now X11Only=true (verified libxrdb no longer loads on Wayland).
- [x] wlrandr is WaylandOnly=true (ported to GTK4 and enabled this pass).
- [x] Background plugin ported to GTK4 and enabled on Wayland.
- [x] Clipboard plugin built for zwlr-data-control-manager-v1 (wayfire's clipboard protocol) -- enabled and runtime-verified in the headless wayfire session: wl-copy/wl-paste round-trip, primary selection (wl-copy -p/wl-paste -p), correct MIME advertisement, and clipboard persistence.
- [x] Old capplet list removed as stale; current settings-daemon/plugin status is in GTK4_Porting_Status.md.
- [ ] org.gnome.SessionManager/media-keys GrabMediaPlayerKeys calls fail -- no GNOME session services; Nexarissession provides its own endpoints where implemented.

### Nexariscontrol-center
- [x] GTK4 builds without Marco (verified).
- [x] 5 capplets + shell launch: appearance, mouse, keyboard, display, keybindings.
- [x] wlrandr path verified.
- [x] Control-center capplets are GTK4-native (system-info dependency-gated); typing-break is deleted. See GTK4_Porting_Status.md.
- [ ] GTK4 build skips Marco-only window-theme previews when Marco is unavailable.

### libwnck-gtk4
- [x] Links but X11-only (accepted, unused on Wayland since wncklet uses xfw-lite shim).
- [ ] Consider: if window list functionality is needed beyond wncklet, evaluate replacement with xfw-lite/shim approach.

### Nexarismenus
- [x] GTK4 links and works (verified).
- [ ] No specific TODOs beyond build.

### libNexarismixer
- [x] Builds, no GTK dep (verified).

### caja-dropbox
- [x] GTK4 builds (verified).

### Nexarisuser-share
- [x] GTK4 builds, zero warnings (verified).
- [x] flock() singleton replaces X selection.
- [ ] GtkStatusIcon stubbed; .ui ported to 4.0.

### python-caja
- [x] GTK4 builds (verified).
- [x] C ext on GTK4 libcaja-extension (verified).
- [ ] Examples still GTK2-era (docs-only).

### Nexarisapplets
- [x] GTK4 links, zero warnings (verified).
- [x] In-process applets (see applets section).
- [x] wncklet Wayland backend via xfw-lite -- enabled and runtime-verified.

### Nexarisnotification-daemon
- [x] GTK4, installed (verified).
- [x] Daemon + 4 theme engines + properties ported.
- [x] Panel applet ported to GTK4 (GSimpleActionGroup/GMenu + GtkPopover history); `--enable-applet` and `--enable-in-process` now default to yes; builds as `libnexaris-notification-applet.so` (verified 2026-12-27).
- [ ] Need: Verify daemon functionality remains complete.

### mozo
- [x] GTK4, launches (verified).
- [x] Xvfb smoke test passed.
- [x] Menu editor rewritten to GTK4 (Gtk.Popover/DragSource).
- [x] NexarisMenu-2.0 typelib via Nexarismenus introspection.

### nexaris-accessibility
- [x] GTK4 links, verified (verified).
- [x] Central accessibility manager (D-Bus org.nexaris.Accessibility) at /org/nexaris/Accessibility and exposes 15 readwrite properties (vision, hearing, keyboard, screen-reader), 4 methods (SetProfile, GetProfile, ListProfiles, ApplyProfile), and a SettingsChanged signal.
- [x] GSettings schema org.nexaris.desktop.accessibility at /org/nexaris/desktop/accessibility/ with keys for high-contrast, screen-magnifier (+ factor), color-filters (+ type), text-scaling, visual-alerts, speech-notifications, on-screen-keyboard, sticky-keys, slow-keys, bounce-keys, screen-reader (+ engine), and active-profile.
- [x] AT-SPI2: the standard org.a11y.Bus D-Bus infrastructure is preserved so existing assistive technology (e.g. Orca) works with GTK4 GtkAccessible widgets.
- [ ] Roadmap phases 2-9 (AT-SPI2 integration, keyboard accessibility, Nexaris OSK, screen magnifier, Orca/speech, visual contrast, Wayfire compositor integration, automated accessibility testing) remain future work.

### marco
- [✓] Removed from workspace (2026-12-04). Was the X11 window manager, GTK4-linked and runtime-verified as WM on X11 (frames, focus, move, resize, tooltips, maximize), but the tree was deleted when the project went Wayland-only (Wayfire is the compositor; X11/XWayland being dropped). Staged binaries remain but cannot be rebuilt.

### Nexarispolkit
- [x] GTK4 links, zero warnings (verified).
- [ ] AppIndicator disabled (GTK3-only lib).

### caja-extensions
- [x] All 9 modules build+load (verified).
- [x] caja_module_setup now dedupes CAJA_EXTENSION_DIRS vs compiled-in dir (was double-loading every extension).
- [x] sendto upnp/pidgin/gajim providers disabled (missing gupnp/dbus-glib at build).
- [ ] Verify extension menu items and behavior in Caja; port the remaining GTK UI modules incrementally.

### eom
- [❌] GTK3, never built (blocked on GTK3-only libpeas-gtk + gtk-unix-print).

### Nexarismedia
- [❌] GTK3, never built (gtk+-3.0; tray icon needs SNI path).

### Nexarispower-manager
- [❌] GTK3, never built (gtk+-3.0; policykit agent + tray pieces).

### caja-actions
- [❌] GTK3, never built (~70k C; needs GUI-surface inventory first).

### nexaris-sensors-applet
- [❌] GTK3, never built (gated behind install.sh --with-gtk3).
## Component-Specific TODOs

## Priority Matrix

### Critical (must fix for real session use)
1. [in-progress] Verify screen locking with PAM authentication
2. Test on real DRM seat (hardware)

### High (core workflows verification)
3. [complete] Caja GTK4 DnD implementation verified; live session testing remaining
4. [complete] Wayland port complete; lists all windows (gap: no XInput2 hung-window detection)
5. [in-progress] Nexariscontrol-center 6 unported capplets
6. [complete] Panel builds and links under GTK4/Wayland; workspace switching verified in headless wayfire session

### Medium (completeness and repeatability)
7. [in-progress] Repeat headless Wayland smoke test
8. [in-progress] Repeat visible nested Wayland smoke test
9. [in-progress] Finish GTK4 Caja extensions verification
10. [in-progress] Verify installation and login integration

### Low (documentation and minor fixes)
11. [x] Document GTK3/X11-only replacements
12. Benign critical warnings cleanup
13. xfw-lite IPC frame size capping (already fixed: 16 MiB cap, \uXXXX validation)

--- 
