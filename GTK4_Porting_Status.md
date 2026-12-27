# Nexaris Desktop GTK4 Porting Status

> **Updated after hands-on build audit + porting work.** Earlier revisions of
> this document overstated readiness (e.g. "marco: build only"). The table
> below reflects what was actually verified by building each component
> against GTK 4.24 in this environment.

## How to read this document

- **Top of file (through "Nexarispanel Wayland — runtime-verified rendering")**:
  per-component status, organized by component then subsystem.
- **"X11→Wayland hardening pass" onward**: a chronological pass log —
  workspace-wide audits and fix batches, newest last. Cross-cutting
  changes (install.sh, wayfire.ini, GTK3-dependency removal) live there.
- The **Verified component status** table is the authoritative snapshot;
  dated sections below it are the evidence trail.
- `AGENTS.md` summarizes the same state in condensed form; this file is
  the source of truth when they disagree.

## Table of contents

**Current state**

- [Executive summary](#executive-summary)
- [Verified component status](#verified-component-status)
- [Known Wayland/X11 gaps](#known-waylandx11-gaps-2026-12-05-audit)
- [Not started](#not-started)
- [Recommendations](#recommendations-updated)

**By component**

- [Nexarispanel](#Nexarispanel--ported-in-this-pass)
- [marco](#marco--gtk4-build-links-frame-layer-ported-to-raw-x11)
- [libNexarisweather](#libNexarisweather--real-gtk4-port-was-a-stub)
- [Nexaristerminal](#Nexaristerminal--gtk4-port-runtime-verified-on-wayland)
- [Nexarissettings-daemon](#Nexarissettings-daemon--gtk4-port-builds-runs-on-wayland)
- [caja](#caja--mechanical-gtk4-sweep--autotools-build-verification)
- [Nexariscontrol-center](#Nexariscontrol-center--gtk4-port-5-capplets-build-and-run)
- [Nexarissaccessibility](#nexarissaccessibility--accessibility-framework)

**Wayland session / runtime**

- [Wayland status](#wayland-status)
- [Wayland runtime test — session boots (headless)](#wayland-runtime-test--session-boots-headless)
- [Wayland runtime test — nested session verified](#wayland-runtime-test--nested-session-verified)

**Pass log (chronological, newest last)**

- [Session update — menu/action layer ported](#session-update--menuaction-layer-ported)
- [Nexarispanel Wayland — runtime-verified rendering](#Nexarispanel-wayland--runtime-verified-rendering-this-pass)
- [X11→Wayland hardening pass](#x11wayland-hardening-pass--caja--Nexaristerminal)
- [X11-support removal pass](#x11-support-removal-pass--panel-session-manager-settings-daemon-desktop)
- [Caja headless cage smoke test + warning cleanup](#caja--headless-cage-wayland-smoke-test--warning-cleanup-this-pass)
- [Caja widget *_event signal port](#caja--widget-_event-signal-port-via-compat-event-controller-shims-this-pass)
- [Caja icon attributes + drag sources](#icon-attributes--drag-sources-pass-2026-11-30-commits-8fc473f-ccb6b69-982862c)
- [Workspace audit fixes (2026-12-03)](#workspace-audit-fixes-2026-12-03)
- [Caja desktop window + wallpaper](#caja-desktop-window--wallpaper-on-wayland-2026-12-03-this-pass)
- [Caja menu/UI-manager cleanup](#caja-menuui-manager--warning-cleanup-follow-up-2026-12-03-this-pass)
- [Caja accelerators + list-view selection](#caja-accelerators--list-view-selection-runtime-fixes-2026-12-03-this-pass)
- [Caja GtkTreeView css-node workaround](#caja-gttreeview-css-node-assertion-workaround-2026-12-03-this-pass)
- [Caja clipboard copy/cut/paste fix](#caja-clipboard-copycutpaste-fix-2026-12-03-this-pass)
- [Caja X11 removal completed](#caja--x11-removal-completed-2026-12-03-this-pass)
- [Workspace audit fixes (2026-12-04)](#workspace-audit-fixes-2026-12-04-this-pass)
- [Workspace audit (2026-12-04, second pass)](#workspace-audit-2026-12-04-second-pass)
- [GTK3 dependency removal pass](#gtk3-dependency-removal-pass-2026-12-04-this-pass)
- [Test-session log noise fixes](#test-session-log-noise-fixes-2026-12-04-this-pass)

## Executive Summary

- **Nexarispanel GTK4 build links and works**: `Nexarispanel`, `clock-applet`,
  `notification-area-applet`, and `wnck-applet` all compile and link.
- **Wayland support**: wncklet Wayland backend is **enabled and
  runtime-verified** — it uses an in-tree `xfw-lite` shim
  (`applets/wncklet/xfw-lite/`) implementing the
  libxfce4windowing API surface the applets need over
  `zwlr_foreign_toplevel_management_unstable_v1` (which wayfire
  provides via its `foreign-toplevel` plugin) **plus real workspace
  support via wayfire's JSON IPC socket** (`ipc` + `ipc-rules`
  plugins): workspace groups map to wayfire workspace-sets, each
  exposing the full vwidth×vheight grid as XfwWorkspace cells;
  activation goes through `vswitch/set-workspace`, per-window
  workspace tracking through `view-workspace-changed` events and
  `window-rules/list-views` matching, `move_to_workspace` through
  `vswitch/send-view`, pinned/above/below through `wm-actions/*`,
  and show-desktop through `wm-actions/toggle_showdesktop`. A
  single-dummy-workspace fallback remains for compositors without
  the IPC socket. Verified in a headless wayfire session: 4
  workspaces enumerated, activation/switching/show-desktop/move all
  exercised successfully.
- **marco — removed from the workspace** (2026-12-04): the GTK4 port
  did build and link, and was runtime-verified as a WM under
  Xvfb/X11 (frames, focus, move, resize, tooltips, maximize), but the
  tree was deleted when the project went Wayland-only (Wayfire is the
  compositor; X11/XWayland are being dropped). Staged binaries remain
  but cannot be rebuilt. See the marco section.
- **libNexarisweather-gtk4 is a real port**: upstream sources vendored,
  builds and links with zero warnings; weather fetch +
  location/timezone widgets verified working, now off the deprecated
  GTK4 widget API.

## Known Wayland/X11 gaps (2026-12-05 audit)

Functionality that is stubbed, X11-only, or missing under the
Wayland-only target. None of these block the build; they are runtime
feature gaps.

- **Nexarispanel force-quit dialog**: ported for Wayland
  (`panel-force-quit.c`, replacing `panel-force-quit-stub.c`). It
  lists toplevels — title, app-id, pid, minimized flag — from the
  Wayfire JSON IPC socket (`window-rules/list-views`, which reports a
  `pid` per view since wayfire 0.8.1) and sends SIGTERM with a
  SIGKILL escalation after 4 s. On non-Wayland displays it shows an
  error dialog. Unresponsive-window handling: Wayfire exposes no
  per-window responsiveness signal, so the dialog lists *all*
  windows but marks those whose process is in an uninterruptible (D)
  or dead/zombie (Z) state as "Not responding" (probe:
  `/proc/<pid>/stat`) and preselects the first flagged row, so the
  default action targets a likely-hung app without hiding healthy
  ones. This is a best-effort heuristic: a userspace deadlock (state
  S) cannot be detected. XInput2-based hung-window detection has no
  Wayland equivalent.
- **`_Nexaris_PANEL_ACTION`/`_GNOME_PANEL_ACTION` protocol**: the X11
  ClientMessage atoms are gone with `gdk_window_add_filter()`, so
  `panel-action-protocol.c` now exports the same three actions
  (main menu / run dialog / kill dialog) over D-Bus on the
  `org.nexaris.Panel` name at `/org/nexaris/Panel/Actions`,
  interface `org.nexaris.Panel.Actions1`. Example:
  `gdbus call --session --dest org.nexaris.Panel \
   --object-path /org/nexaris/Panel/Actions \
   --method org.nexaris.Panel.Actions1.RunDialog`
- **libwnck-gtk4 is X11-only**: `libwnck/util.c` requires
  `GDK_IS_X11_DISPLAY`; `screen.c`/`xutils.c` are raw Xlib. Nothing in
  the current session links it on Wayland (wncklet uses the in-tree
  `xfw-lite` shim instead), but any future consumer gets no window
  list off X11.
- **libNexariskbd-gtk4 keyboard visuals are X11-only**: XKB event
  handling and the status/indicator widgets use a private X
  connection under `#ifdef GDK_WINDOWING_X11`; no Wayland backend.
  There is no Wayland equivalent to port to:
  - **libxklavier (`xkl_*`) is X11-only.** `XklEngine` is built from
    an X11 `Display`; on Wayland `xkl_engine_get_instance()` has no
    display and `globals.engine` stays `NULL`, so the layout
    indicator cannot be populated. `configure.ac` hard-requires
    `libxklavier` (`PKG_CHECK_MODULES(LIBXKLAVIER, …)`); the library
    cannot be built without it.
  - **Keyboard drawing needs XKB *geometry*, which xkbcommon does not
    expose.** `nexariskbd-keyboard-drawing.c` renders key shapes from
    the X server's XKB geometry (`XkbGetGeometry` / `XKBgeom`); there
    is no xkbcommon API for key geometry, so a functional keyboard
    widget cannot be reproduced from Wayland's `xkb_keymap` alone.
  - **No runtime layout-switch protocol.** Wayfire reads `xkb_layout`/
    `xkb_variant` from `wayfire.ini` at startup and exposes no IPC to
    change the active group at runtime (Wayfire's own keyboard-layout
    support is also still in progress), so there is nothing for an
    indicator to drive.
  - The Nexariscontrol-center **keyboard capplet** calls `xkl_*`
    directly and is therefore likewise left as-is on Wayland.
  On Wayland the library loads and stays **inert** rather than
  regressing: `nexariskbd_status_init()` bails with an "XKB
  initialization error" tooltip when the engine is `NULL`, and
  `nexariskbd_status_global_term()` now returns early when the engine
  was never created (previously it called `xkl_engine_stop_listen(NULL)`
  and `g_object_unref(NULL)` on the never-initialised settings objects,
  producing GLib criticals during teardown). Fixed + build-verified
  2026-12-27.
- **Nexariscontrol-center capplets**: appearance, display,
  keybindings, keyboard, mouse, time-admin, about-me,
  default-applications, accessibility, network (+ common lib) are built
  and GTK4-native; system-info remains dependency-gated on libgtop-2.0 +
  udisks2 (also builds clean); windows remains X11-only and excluded;
  typing-break is deleted. All built capplets compile with
  `-Wdeprecated-declarations` and emit zero warnings (verified
  2026-12-27); about-me's fingerprint finger-selector
  GtkComboBox/GtkListStore was converted to GtkDropDown/GtkStringList in
  the same pass. GTK4-deprecated container dialogs (GtkDialog/
  GtkAssistant) remain where used but are wrapped in
  `G_GNUC_IGNORE_DEPRECATIONS`.
- **caja spatial windows**: geometry autosave and window-state
  tracking now use GTK4 size/maximized notifications and deferred
  geometry persistence; maximized state is stored with spatial metadata.
  DnD highlight uses a hardcoded color.
- **xfw-lite IPC**: frame sizes are now capped at 16 MiB
  (`XFW_IPC_MAX_FRAME`); `\uXXXX` escapes validate hex digits and
  reject surrogates/out-of-range codepoints.

## Verified component status

Build status reflects `install.sh` / `builddir_installer` (meson) or
in-tree autotools builds; runtime status reflects the Wayland test
sessions described below. "Wayland" = runs correctly under Wayfire
(X11/XWayland is being dropped, so X11-only paths are legacy, not gaps).

| Component | Build | Runtime | Wayland | Notes |
|-----------|-------|---------|---------|-------|
| libNexaris-desktop | ✅ links | ✅ session | ✅ | `NexarisBG` stubs in `nexaris-gtk4-stubs.c`; `Nexarisrr` (screen/config/output-info) ported via upstream sources + GTK4 compat shims; `NexarisRRLabeler` ported to GTK4/Wayland via `gtk-layer-shell` |
| Nexarissession-manager | ✅ links | ✅ session | ✅ | XSMP/ICE kept (protocol libs, X11-only semantics) |
| Nexarispanel + applets | ✅ links, zero warnings | ✅ session | ✅ | layer-shell + in-process applets; StatusNotifier watcher and item registration/removal verified; real-item icon rendering remains unverified |
| libwnck-gtk4 | ✅ links | n/a (lib) | ❌ X11-only | unused on Wayland (xfw-lite instead) |
| Nexarismenus | ✅ links | ✅ session | ✅ | rename completed: `nexaris-applications/settings.menu` + `nexaris-*.directory` installed (panel/mozo/control-center updated to match); lib scans `share/nexaris/desktop-directories`; meson `tests` option gates `meson test`; `libnexaris-menu.pc` + `NexarisMenu-2.0` typelib verified via `meson install` + spec-test + PyGObject load/iterate; gir scan limited to public header (zero scanner warnings) |
| libNexarisweather-gtk4 | ✅ links, zero warnings | ✅ widgets verified | ✅ | per-locale `Locations.<lang>.xml` not generated |
| libNexariskbd-gtk4 | ✅ builds | n/a (lib) | ❌ X11-only | keyboard indicator/layout UI is X11-only; Wayland settings bridge bypasses this library |
| Nexaristerminal | ✅ links | ✅ verified | ✅ | resize-cell snapping and window-position restore are gone (inherent GTK4/Wayland limits — see the Nexaristerminal section) |
| Nexarissettings-daemon | ✅ builds, zero warnings | ✅ verified | ✅ | X11-specific plugins gated; keyboard/mouse settings and wlrandr/clipboard/background have Wayland paths |
| caja | ✅ builds (`make` clean) | ✅ standalone 40s headless cage smoke | ✅ partial | `GtkDropTargetAsync` places-sidebar destination is implemented; interactive DnD source paths ported (icon-container world-coord drop position, Ctrl+F search shortcut); GtkUIManager edge cases and other workflows still need verification |
| Nexariscontrol-center | ✅ builds without Marco | ✅ capplets + shell launch | ✅ wlrandr + read-only wlout (wayfire) | All capplet dirs wired into build; appearance, display, keybindings, keyboard, mouse, time-admin, about-me, default-applications, accessibility, network (+ common lib) are GTK4-native and rebuild with -Wdeprecated-declarations and zero warnings (verified 2026-12-27); system-info builds clean but is dependency-gated on libgtop-2.0 + udisks2; windows excluded (X11/marco); typing-break deleted. Residual GTK4-deprecated dialogs (GtkDialog/GtkAssistant) are wrapped in G_GNUC_IGNORE_DEPRECATIONS. |
| **marco** | ❌ removed from workspace | was WM-verified on X11 | n/a | tree deleted 2026-12-04; Wayfire-only direction; staged binaries remain |
| Nexarispolkit | ✅ links, zero warnings | n/a (agent) | ✅ | GTK4 port 2026-12-06; tray icon uses the shared `nexaris-libs/nexaris-sni` StatusNotifierItem (registration/properties verified in isolation); GTK3 AppIndicator path removed; `dbusmenu-glib-0.4` required for menus |
| libNexarismixer | ✅ builds | n/a (lib) | n/a | no GTK dep; built for Nexarismedia |
| caja-dropbox | ✅ builds | n/a (ext) | ✅ | GTK via libcaja-extension (gtk4) |
| Nexarisuser-share | ✅ builds, zero warnings | partial | ✅ | flock() singleton replaces X selection; obexpush tray icon uses the shared `nexaris-libs/nexaris-sni` SNI (optional Bluetooth path ported and manually compiled; default build disables Bluetooth and does not compile it); .ui ported to 4.0 |
| python-caja | ✅ builds | n/a (binding) | ✅ | C ext on GTK4 libcaja-extension; examples still GTK2-era (docs-only) |
| Nexarisapplets | ✅ links | ✅ session | ✅ | GTK4 port 2026-12-06; in-process applets (see applets section) |
| Nexarisnotification-daemon | ✅ GTK4, installed | ✅ private-bus D-Bus lifecycle + popup window creation under headless Wayland | ✅ | `GetServerInformation`, `GetCapabilities`, `Notify`, and `CloseNotification` passed with staged GTK4 theme engines; layer-shell visual rendering still unconfirmed (cage lacks wlr-layer-shell); panel applet ported to GTK4 (`GSimpleActionGroup`/`GMenu` + `GtkPopover` history) and built in-process, now enabled by default |
| mozo | ✅ GTK4, launches | ✅ Xvfb smoke | ✅ | menu editor rewritten to GTK4 (`Gtk.Popover`/`DragSource`); `NexarisMenu-2.0` typelib via Nexarismenus introspection |
| Nexarissensors-applet | ❌ GTK3, never built | — | — | gated behind `install.sh --with-gtk3`; GTK4 porting in progress |
| caja-extensions | ✅ all 9 modules build+load | ✅ extension init verified under cage | ✅ | share, sendto (gio plugins), gksu, and audio-video-properties ported to GTK4; all extension .so + .caja-extension desktop files staged; runtime load verified — `caja_module_setup` now dedupes CAJA_EXTENSION_DIRS vs compiled-in dir (was double-loading every extension); sendto upnp/pidgin/gajim providers disabled (missing gupnp/dbus-glib at build); extension context-menu/toolbar items now render (2026-12-27: `caja_action_from_menu_item`/`caja_toolbar_action_from_menu_item` implemented on the compat GtkAction bridge) |
| eom | ❌ GTK3, never built | — | — | blocked on GTK3-only `libpeas-gtk` + `gtk+-unix-print` |
| Nexarismedia | ❌ GTK3, never built | — | — | `gtk+-3.0`; tray icon needs SNI path |
| Nexarispower-manager | ❌ GTK3, never built | — | — | `gtk+-3.0`; policykit agent + tray pieces |
| caja-actions | ❌ GTK3, never built | — | — | ~70k C; application layer migrated to GTK4 (base-application.c compiles clean); GUI port pending |
| nexaris-accessibility | ✅ links | ✅ verified | ✅ n/a (session service) | Central accessibility manager (D-Bus `org.nexaris.Accessibility`), GSettings schema `org.nexaris.accessibility`, GTK4 settings dialog `nexaris-accessibility`; built and functionally verified (properties, profiles, get/set) |

## Nexarissaccessibility — accessibility framework

New component `nexaris-accessibility-master`, added to `install.sh`. A GTK4-native, Wayland-integrated accessibility subsystem independent of GNOME Shell and Desktop desktop infrastructure, following the Nexaris Accessibility subsystem architecture.

- **Central service**: `nexaris-accessibility-manager` owns the session bus name `org.nexaris.Accessibility` at `/org/nexaris/Accessibility` and exposes 15 readwrite properties (vision, hearing, keyboard, screen-reader), 4 methods (`SetProfile`, `GetProfile`, `ListProfiles`, `ApplyProfile`), and a `SettingsChanged` signal. All state is backed by the GSettings schema `org.nexaris.accessibility` (single source of truth), so the settings dialog and the D-Bus service stay in sync.
- **Settings dialog**: `nexaris-accessibility` is a GTK4-native window (Vision / Hearing / Keyboard / Screen Reader sections with switches and a magnifier-factor spin button), installed as `nexaris-accessibility.desktop`.
- **GSettings schema**: `org.nexaris.accessibility` at `/org/nexaris/desktop/accessibility/` with keys for high-contrast, screen-magnifier (+ factor), color-filters (+ type), text-scaling, visual-alerts, speech-notifications, on-screen-keyboard, sticky-keys, slow-keys, bounce-keys, screen-reader (+ engine), and active-profile.
- **AT-SPI2**: the standard `org.a11y.Bus` D-Bus infrastructure is preserved so existing assistive technology (e.g. Orca) works with GTK4 `GtkAccessible` widgets.
- **Build**: Meson, links `glib-2.0`/`gio-2.0`/`gtk4`, zero warnings, `meson test` passes, `gnome.post_install(glib_compile_schemas: true)` compiles the schema at install time. Registered in `install.sh` (depends only on system GTK4/GLib).

Roadmap phases 2-9 (AT-SPI2 integration, keyboard accessibility, Nexaris OSK, screen magnifier, Orca/speech, visual contrast, Wayfire compositor integration, automated accessibility testing) remain future work.

## GTK4 theme and greeter styling validation (2026-12-25)

The theme package contains 20 themed directories (plus non-theme support
directories): 14 indexed desktop themes (13 full GTK4 themes plus
HighContrastInverse, which is GTK2-only) and 6 metacity border variants that
have no `index.theme` or GTK4 entry yet. The 13
full GTK4 themes provide `gtk-4.0/libadapta-1.5/{general,other,border}.css`
and a native `gtk-4.0/gtk.css` entry point. YaruGreen and YaruOk remain full
native GTK4 themes; the other 11 define the six palette variables and import
the shared libAdapta stylesheets, so libAdapta apps and pure GTK4 apps both
get the theme palette. BlueMenta-dark gained GTK4 assets in this pass; it was
GTK3-only before. The theme package is included in `install.sh`, and its
install rules preserve all GTK4 theme assets. This does not provide the
libAdapta library or link applications against it.

The GTK4/libAdapta stylesheets use GTK-supported CSS, theme palette
variables, and consistent headerbar/window-control styling. Unsupported
layout, pseudo-element, animation, magnification, and filter declarations
were removed; CSS cannot provide ARIA labels or implement those accessibility
behaviors. All 12 themes with GTK3 `gtk.css` entrypoints import a separate
LightDM GTK-greeter stylesheet (NexarisEmber was missing it and now has it).

The six border variants still lack `index.theme`/`gtk.css` and have
inconsistent metacity theme names (for example, `BlackNexaris-border` ships a
metacity theme named `BlackMate`), so they are not counted as GTK4 themes;
they need separate cleanup or removal.

GDM uses GNOME Shell rather than GTK theme CSS. The theme package installs a
GNOME Shell extension for basic greeter control styling, but does not enable
it automatically. See
`nexaris-themes/desktop-themes/gdm/README.md` for the opt-in dconf
configuration. GDM was not restarted or runtime-tested; its compiled
GNOME Shell theme resource was not modified.

Validation commands:

```sh
python3 nexaris-themes/desktop-themes/validate-theme-css.py --gtk-version 4
python3 nexaris-themes/desktop-themes/validate-theme-css.py --gtk-version 3
GTK_THEME=YaruGreen ./test-wayland-session.sh --test all
GTK_THEME=YaruOk ./test-wayland-session.sh --test all
```

The GTK4 CSS parser passes for 52 files (13 libAdapta themes x 3 sheets +
13 native `gtk.css` files). The GTK3 LightDM parser passes for 12 fragments.
The validator now identifies indexed themes, ignores non-theme directories
(`__pycache__`, `nexaris theme`, `gdm`), requires all six palette variables
in each `gtk.css` with concrete colors, and requires non-full-native
`gtk.css` files to import the three libAdapta sheets. The palette was also
verified by loading each theme's `gtk.css` and checking a `GtkHeaderBar`
foreground against the declared `theme_fg_color`. Both `--test all` runs passed under YaruGreen
and YaruOk, including lock, workspace switching, Caja, Terminal, Control
Center, and the GTK4 utility smoke scenario. That scenario launched the
accessibility settings, Mozo, notification settings, screensaver preferences,
the display, keyboard, mouse, network, default-application, personal-info,
assistive-technology, and time/date capplets, Caja file-management
preferences, and a Caja window. It continues through all launch checks after
an individual failure so the remaining results are still reported. Mozo's
menu lookup, notification settings' resource path and GTK initialization, and
three Control Center UI resource paths were corrected to make these checks
pass. The appearance, keybinding, and window capplets are skipped when the
removed Marco settings schema is unavailable; they are conditionally tested
when it is present. `nexaris-system-info` is skipped because it is not
installed in the staged build.

These are launch/render checks, not visual screenshot comparisons, and do not
cover every GTK4 application in the workspace. The Control Center appearance,
keybinding, and window capplets remain untested here because their Marco
GSettings schema is not installed; the Marco source tree was removed. GDM
styling remains opt-in and was not runtime-tested.

## Nexarispanel — ported in this pass

- `Nexarispanel/wayland-backend.c` + `.h`: GTK4-compatible panel Wayland
  backend (gtk4-layer-shell / gtk-layer-shell detection).
- `applets/wncklet/wayland-backend.c`, `wayland-window-menu.c`,
  `wayland-workspace.c`: fully ported to GTK4 — `GtkPopover`/`GtkBox`
  context menus (replacing `GtkMenu`/`GtkMenuItem`), `GtkGestureClick`,
  `GtkEventControllerScroll`, `GtkDragSource`/`GtkDropTarget`, GTK4 icon
  APIs, `gtk_widget_add_tick_callback`, `gtk_box_reorder_child_after`,
  `gdk_content_provider_new_for_bytes`.
- `meson.build`: `gtk4-layer-shell-0`/`gtk-layer-shell-0` detection;
  `WNCKLET_HAVE_WAYLAND` now gates on `have_wayland` + `wayland-scanner`
  (no external xfw needed — the backend uses the in-tree xfw-lite shim).
- Tasklist grouping, workspace movement, scrolling, drag reorder,
  context-menu actions, and activation are preserved in the GTK4 path.

- `nexaris-panel` classic sources under `nexaris-panel-master/nexaris-panel`:
  restored `panel-toplevel.c` (missing function headers/includes,
  `nexaris_panel_applet_get_*` → `nexaris_panel_applet_get_*`,
  `nexaris-panel-compat.h` → `nexaris-panel-compat.h`), added the missing
  `panel-force-quit.h` include in `panel-action-button.c`, moved the
  `panel-action-protocol.h` include in `main.c` out of the
  `#ifdef HAVE_X11` guard, fixed the `panel-applets-manager-dbus.h`
  include in `panel-modules.c`, defined the `NexarisLOCALEDIR` fallback
  in `libnexaris-panel-applet/nexaris-panel-applet.h`, and defined
  `NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE` for the clock applet
  (`applets/clock/meson.build`). The `nexaris-panel` project now
  builds clean (0 failed targets) with `-Denable-x11=auto`
  (X11 + Wayland) and with X11 disabled.

### Warning-cleanup pass (polish)

- `gtk_widget_show()`/`gtk_widget_hide()` → `gtk_widget_set_visible()`
  across Nexarispanel + clock applet (110 sites; exists in GTK 3.24 too, so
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
    helpers in libpanel-util (core) and new `Nexaris_panel_dialog_*` helpers
    in libNexaris-panel-applet (applets: fish, wncklet, clock).
  - `GtkCellRenderer*` columns → custom list-item factory rows;
    accel column rendered via `gtk_accelerator_get_label()`.
  - `gdk_x11_*`, pixbuf→texture/cairo, and unreplaceable style-context
    queries wrapped in `libNexaris-panel-applet/Nexarispanel-compat.h`
    (`panel_*` wrappers, deprecation warnings suppressed locally).
  - Hierarchical add-to-panel tree flattened to a single-level list
    with depth indentation (expand/collapse UI dropped; all add/drag/
    search behavior preserved).

**Resolved**: the GTK4-capable-xfw blocker was bypassed with the
in-tree `xfw-lite` shim described above — no external dependency.

### Panel menu bar port (2026-12-29)

- `nexaris-panel-master/nexaris-panel/menu.c`: Replaced `gtk_widget_show()`/`gtk_widget_hide()` with `gtk_widget_set_visible()` for the menu bar and related widgets (12 sites). This is part of the deprecation cleanup to ensure GTK4 compatibility and consistent visible/invisible state management.
- Fixed misleading indentation in `NORMALIZE()` macro that affected menu item layout calculations.
- Verified: `nexaris-panel` builds clean with `-Denable-x11=auto` (X11 + Wayland) and with X11 disabled under GTK4.

- **clock.c include-guard repair**: an uncommitted edit had left
  `#ifdef HAVE_GTK4`/`#else` wrapping ~1000 lines of shared code
  (headers, `ClockData`, most applet functions) as GTK3-only, so the
  GTK4 build saw almost nothing. Restructured so only the X11
  `position_calendar_popup` block stays behind `#ifndef HAVE_GTK4`
  (Wayland path via `#elif` on `CLOCK_INPROCESS && HAVE_WAYLAND &&
  GDK_WINDOWING_WAYLAND`). Verified: `nexaris-panel` + all in-process
  applets compile and link under GTK4/Wayland-only
  (`-Denable-x11=disabled`).
- **Rename leftovers fixed**: `icons/*/mate-panel-*.png` →
  `nexaris-panel-*.png` (meson installs `nexaris-panel-*` names) and
  `nexaris-notification-daemon-master/data/icons/*/mate-*.png` →
  `nexaris-*.png`; `NexarisMENU_TREE_FLAGS_*` →
  `NEXARIS_MENU_TREE_FLAGS_*` (4 sites) and added the
  `NEXARIS_MENU_I_KNOW_THIS_IS_UNSTABLE` define alongside the old
  spelling in `nexaris-panel/meson.build` — the installed
  libnexaris-menu headers use the new names.
- **nexaris-menus**: rebuilt `builddir_installer` and installed to
  `stage/usr` — the staged `libnexaris-menu.so` predated the
  `nexarismenu_*` symbol rename (exported `matemenu_*` while headers
  declared `nexarismenu_*`), which broke panel links.
- **nexaris-notification-daemon**: `configure.ac` required
  `libnexaris-panelapplet-4.0` unconditionally even with the default
  `--disable-applet` — moved `AC_ARG_ENABLE(applet)` above the check
  and guarded `PKG_CHECK_MODULES`; `mnd-theme-compat.h` now resolves
  theme colors via `gtk_style_context_lookup_color` (was hardcoded
  white/blue), `mnd_box_pack` honors `fill` correctly, and stray
  defines were moved inside the include guard. Verified: `./configure
  --disable-applet && make` clean under GTK4/Wayland.
- **Build hygiene**: panel `randr_dep`/`HAVE_RANDR` now gated on
  `have_x11` (was linked unconditionally); dropped the hardcoded
  `../local-rpms` json-glib flag hack in panel and invest-applet
  meson.builds (pkg-config resolves it); nexaris-applets `x11` dep is
  `required: false` and X11-only applets (accessx-status, stickynotes)
  are skipped when libX11 is absent (removed unneeded `x11_dep` from
  trashapplet); `install.sh` GDM restart is now opt-in via
  `--restart-gdm` (was automatic and killed the session), added
  `--no-deps`, and removed identity alias entries.

### Screenshot bindings — swappy annotation editor (2026-12-23)

- `wayfire.ini.in` `[command]`: Print now runs
  `nexaris-screenshot region` (was a silent `grim` dump to
  `/tmp/Nexaris-screenshot.png` that did nothing because grim was not
  installed). Shift+Print = `fullscreen`, Ctrl+Print = `window`.
- New `wayfire/nexaris-screenshot` helper (installed to bindir via
  `wayfire/meson.build`, exec bit restored by `meson_post_install.py`):
  `grim` capture piped into `swappy -f -` for annotation (brush, shapes,
  text, blur; Ctrl+S saves to ~/Pictures, Ctrl+C copies). Region mode
  uses `slurp` for mouse selection; window mode queries
  `window-rules/get-focused-view` over `$WAYFIRE_SOCKET` IPC
  (python3, same length-prefixed JSON protocol as
  `test-wayland-session.sh`) for the focused view's geometry.
- `install.sh` dnf package list gained `grim`, `slurp`, `swappy`,
  `wl-clipboard` (satty is not packaged for Fedora; swappy is the
  wlroots-native annotator).
- Verified: meson setup generates `wayfire/nexaris-screenshot` and the
  updated `wayfire.ini`; `sh -n` + embedded-python syntax clean;
  post-install chmod produces a 0755 binary. Runtime capture not yet
  exercised in a live session.

### Control-center Wayland port — X11 removed (2026-12-17)

Full Wayland port of `nexaris-control-center-master`: every X11
dependency and code path is gone; the tree builds and links with no
`x11`/`xi`/`xext`/`xcursor`/`libmarco-private` requirements.

- **meson.build**: dropped `x11`, `xi`, `xext`, `xcursor` deps and the
  `libmarco-private` probe/`HAVE_MARCO`; `common_deps` no longer links
  X libs. `-Dwayland` still gates the optional `nexaris-wayland-protocols`
  path (protocol backend for display, `nexaris-input-device-v1` for
  mouse); without it both fall back to the settings-daemon D-Bus
  services, so the build works either way.
- **display capplet**: deleted `xrandr-capplet.c` (2649 lines of
  XRandR/Xlib) — the wlrandr capplet is now the only backend and
  `main()` lives in `wlrandr-capplet.c`. The "Make Default"
  (system-wide) feature was later reinstated for the wlrandr backend:
  the wlrandr plugin gained a `SaveConfiguration` D-Bus method that
  persists the live outputs to `~/.config/monitors-wayland.xml`, and
  `nexaris-display-properties-install-systemwide` +
  `org.nexaris.randr.policy` were recreated so the capplet can install
  that file to the plugin's `default-configuration-file` path
  (`/etc/monitors-wayland.xml`) via pkexec. The daemon already reads
  that file as a fallback when no per-user configuration matches.
- **display backend (read-only, wayfire)**: wayfire 0.10 does not expose
  `zwlr_output_manager_v1` or a Nexaris output protocol, so the wlrandr
  proxy backend and the settings daemon report zero screens. A read-only
  `wl_output` backend (`display-backend-wlout.c`, selected automatically
  when no output-management protocol is present) lists the real outputs
  (position, current/preferred modes, scale, transform, name) but refuses
  apply/save; the capplet shows a read-only notice and disables the
  configuration controls. Fractional scaling (`wp_fractional_scale_v1`)
  is not captured by the integer `wl_output.scale`, so logical sizes can
  differ slightly from GDK on such compositors — acceptable for
  read-only detection; full-control setups still use the protocol/wlrandr
  backends. The display dialog was modernized (GtkBox sections, bottom
  action area, read-only banner that disables the configuration controls)
  and its current-monitor header uses GtkFrame because the GTK 4.24
  runtime provides no GtkEventBox (the previous widget could not be
  instantiated).
- **mouse capplet**: deleted the entire XInput/Xlib half of
  `msd-input-helper.c` (~180 lines: `supports_xinput_devices`,
  `device_is_touchpad`, `device_is_driven_by_libinput`, the X11 branches
  of `pointer_threshold_ignored`/`touchpad_is_present`) — Wayland
  answers come from `msd-input-wayland.c` (`nexaris-input-device-v1`)
  or degrade gracefully. `nexaris-mouse-properties.c` lost the
  Synaptics-capabilities XInput probe (kept the
  `touchpad_lacks_left_button` Wayland check) and all `GDK_IS_X11`
  branches are unconditional now.
- **common/**: `wm-common.c` rewritten Wayland-only (~270 → 76 lines) —
  no EWMH atoms, no WM-change polling; `wm_common_get_current_keybindings`
  keeps the `org.nexaris.Polo` D-Bus check. `nexaris-theme-info.c`
  replaced libXcursor with a small in-tree `.cursor` file parser
  (Xcursor format is still the on-disk cursor format Wayland
  compositors use) — cursor theme names, sizes, and thumbnails still
  work. `nexaris-theme-apply.c`/`appearance-*` now always mirror theme
  keys into `org.gnome.desktop.interface` when installed (was
  Wayland-only branch).
- **appearance**: `get_dpi_from_x_server_or_monitor` uses
  `GdkMonitor` geometry only (Xlib Screen branch deleted).
- **system-info**: X11 windowing-system branch and `gdkx.h` include
  removed.
- **keybindings**: verified already Wayland-safe — `eggaccel*` uses
  libxkbcommon only, no X11.
- **typing-break**: deleted the whole directory — it was never wired
  into the build (`subdir()` absent) and was pure X11 (screensaver
  ext, X selections, Xlib screen geometry). Man page removed too.
- Verified: `meson setup --wipe -Daccountsservice=disabled
  -Dwayland=disabled` + `meson compile` (500 targets) clean, `meson
  test` 2/2 pass, installed to `stage/usr`. The residual `libX11` etc.
  in `ldd` output come from GTK4/GDK itself (its X11 backend), not
  from control-center code.

### Control-center empty under non-Nexaris sessions (2026-12-22)

Every capplet `.desktop` file carries `OnlyShowIn=Nexaris`, so
launching `nexaris-control-center` with `XDG_CURRENT_DESKTOP=GNOME`
(e.g. from a GNOME session) produced a nearly empty shell — only
entries without `OnlyShowIn` (GNOME Settings, Firewall, etc.)
appeared. Two fixes:

- `nexaris-menus/libmenu/desktop-entries.c` — `OnlyShowIn`/`NotShowIn`
  filtering now treats `XDG_CURRENT_DESKTOP` as the colon-separated
  list the XDG spec defines. Previously the whole env string was
  compared verbatim (directory entries via `key_file_get_show_in`,
  desktop entries via `g_desktop_app_info_get_show_in`, which takes a
  single desktop name — now called per list element, OR-ed).
- `nexaris-control-center-master/shell/control-center.c` —
  `ensure_nexaris_in_current_desktop()` appends `Nexaris` to
  `XDG_CURRENT_DESKTOP` at startup when missing, so the Nexaris
  control center always lists its own capplets even when launched
  from another desktop's session.

Verified live on a GNOME Wayland session: with
`XDG_CURRENT_DESKTOP=GNOME` the shell now shows all groups and
capplets (Displays, Mouse, Keyboard Shortcuts, System Information,
Time And Date, Network Proxy, Appearance, Accessibility, About Me,
Preferred Applications, etc.). `system-info` was enabled by adding
`libgtop2-devel` + `libudisks2-devel` (the Fedora name for the
`udisks2.pc` provider) to `install.sh`'s dnf package list; verified
installed and listed in the shell on 2026-12-22.

### Capplet launches + embedded Appearance page (2026-12-22)

Two stacked bugs made capplet tiles appear but do nothing when
clicked, plus a prototype that embeds a capplet inside the shell:

- `shell/tile.c` — the `GtkGestureClick` used the default bubble
  propagation phase, so `GtkButton`'s own gesture claimed the
  sequence first: `pressed` fired but `released` never did, no
  `SINGLE_CLICK` activation was emitted, and `GtkButton::clicked`
  produced `DOUBLE_CLICK` which the shell ignores. The gesture's
  propagation phase is now `GTK_PHASE_CAPTURE`.
- `nexaris-desktop-master/libnexaris-desktop/nexaris-desktop-item.c` —
  the xdg-activation block passed `g_listenv()` output straight to
  `g_spawn_async`, but GLib 2.90's `g_listenv()` returns bare variable
  *names*, not `NAME=value` strings, so spawned capplets got an empty
  environment and failed with "Failed to open display" (broadway
  fallback). Fixed by rebuilding `KEY=value` strings via `g_getenv()`.
- **Embedded capplet prototype**: the Appearance capplet can now run
  as a page inside the control-center window instead of a separate
  process. `capplets/appearance/appearance-page.[ch]` factors the
  capplet init/shutdown out of `appearance-main.c` (shared by the
  standalone binary) and exposes `appearance_page_create()`, which
  returns the `main_notebook` detached from its dialog. The shell
  compiles the appearance sources + gresource into
  `nexaris-control-center` (`shell/embedded-page.[ch]`, registry in
  `embedded_pages[]`), wraps the right-hand pane in a `GtkStack`
  ("launchers" vs "embedded"), and shows a Back button + scrolled
  page when a registered tile is activated. Verified live: the
  Appearance notebook (Theme/Background/Fonts/Interface tabs) renders
  inside the shell window.
- `capplets/common/theme-thumbnail.c` — the thumbnail-factory fork
  child inherited the parent's Wayland connection when the capplet is
  embedded (the shell is already GTK-initialized, unlike the
  standalone capplet where the fork happens before `gtk_init`). The
  child's `gtk_init()` reused the parent's `wl_display`, so both
  processes allocated wayland object ids on one connection →
  `wl_compositor.create_surface` "invalid arguments" → compositor
  killed the connection and the shell exited. The child now calls
  `gdk_display_close()` on the inherited display before `gtk_init()`
  so it opens a fresh connection. (Other `g_listenv()` call sites in
  libnexaris-desktop already re-fetch values via `g_getenv()`.)

Follow-up fixes verified with real pointer clicks on 2026-12-22:

- `shell/app-resizer.c` — **the right pane never rendered at all.**
  `AppResizer` is a plain `GtkWidget` (not a `GtkContainer`) that
  parents its content `GtkBox` manually; its `snapshot` vfunc drew only
  the selection highlight and never called
  `gtk_widget_snapshot_child()`, so every category section, tile,
  icon, and label in the pane was invisible (widgets still received
  input, which is why clicks "worked" but nothing appeared). The
  snapshot now renders the child first. This was the actual cause of
  the "click does nothing / can't see what's supposed to be there"
  reports — not the gesture fix.
- `gtk_widget_compute_bounds(widget, NULL, ...)` is invalid on GTK
  4.24 (NULL target → critical + garbage bounds). Two call sites
  fixed: `app-shell.c` `handle_group_clicked` now sums
  `gtk_widget_get_height()` of preceding sections for the scroll
  offset (category clicks previously never scrolled), and
  `themed-icon.c` snapshot now uses `gtk_widget_get_width/height()`
  (icons previously never drew even once the pane rendered).
- Left sidebar removed: `layout_shell()` still builds the
  filter/groups/common-tasks widgets for internal bookkeeping but
  passes `NULL` as the left pane to `shell_window_set_contents()`
  (which now accepts NULL), so the window shows only the category
  sections. Window default size is computed from the tile grid
  (`cur_num_cols * SIZING_TILE_WIDTH + 100`, 80% screen height)
  instead of the fixed 975x600.
- Real-click `SINGLE_CLICK` activation verified end-to-end: tile
  gesture fires, `tile_activated_cb` runs, registered caplets hit
  `embedded_page_show_for_tile()`, unregistered ones spawn with a
  working environment.

Still prototype-grade: only Appearance is registered for embedding,
the page is recreated on each activation, and thumbnail-factory
children linger until the shell exits.

Focused launch for separate capplets needs no extra work: capplet
`.desktop` files carry `StartupNotify=true`, the launch path mints an
xdg-activation token via `GdkAppLaunchContext` and passes it as
`XDG_ACTIVATION_TOKEN` (verified in a spawned child's environment via
strace), GTK >= 4.14 redeems it automatically on the first toplevel,
and `cc-exit-shell-on-action-start` defaults to false so the shell
stays open. True `transient_for`/taskbar grouping across processes is
not possible on Wayland.

## marco — GTK4 build links; frame layer ported to raw X11

> **Direction note (2026-11-30): X11 and XWayland are being made
> redundant — the target is a Wayland-only desktop.** Wayfire is the
> compositor and handles all window management, including (today)
> XWayland clients via its built-in `xwayland` support. Marco is an
> X11-only window manager by design (its whole core is Xlib/XCB) and
> has no Wayland path; treat it as **frozen/maintenance-only** — the
> GTK4 port stays because it keeps the standalone X11 session working,
> but it is not a port target. Do not schedule Wayland work on marco.

**Verified 2026-11-28**: `builddir_installer` compiles every `src/ui/`
file under GTK4 (`ui_frames.c.o`, `ui_ui.c.o`, `ui_theme.c.o`,
`ui_tabpopup.c.o`, etc.), links `libmarco-private.so` + the `marco`
binary against `libgtk-4.so.1`, and `marco --version` prints
`marco 1.29.1`. It is installed to `stage/usr/bin/marco`.

The frame layer was ported the way this document previously described
as required — GTK3's per-frame child `GdkWindow`s and GTK event vfuncs
are gone in GTK4, so:

- Frame windows stay **raw X11 windows** (`frame->xwindow`)
- Painting goes through **cairo-xlib** (`cairo_xlib_surface_create` +
  `meta_frames_paint_to_drawable`)
- Input is routed through marco's own X11 event loop (`XNextEvent` in
  `core/eventqueue.c`/`display.c`)
- GTK remains only for the offscreen `MetaFrames` style/pango hub,
  menus, and tooltips

Ported GTK4 UI pieces include `fixedtip.c`, `resizepopup.c`,
`tile-preview.c`, `metaaccellabel` (GtkBox), and `menu.c`
(GtkPopover-based window menu). Aux GTK3-only programs (theme-viewer,
testgradient, wm-tester, tools) are gated out of the GTK4 build.

**Runtime-verified as a window manager (Xvfb, X11)**: marco runs as
WM on `Xvfb :99`, sets `_NET_SUPPORTING_WM_CHECK`,
`_NET_NUMBER_OF_DESKTOPS`=4, and manages clients (`_NET_CLIENT_LIST`,
`_NET_ACTIVE_WINDOW`, `_NET_WM_STATE_FOCUSED`, `_NET_FRAME_EXTENTS`).
Verified working: frame painting (cairo-xlib titlebar/borders/shadows),
click-to-focus both directions, titlebar drag move, bottom-right
resize, hover tooltips on frame controls (positioned, auto-hide, no
focus steal), and double-click titlebar maximize/restore
(`_NET_WM_STATE_MAXIMIZED_*`). gtk3-demo with `GTK_CSD=0` maps
undecorated per its own MWM hints — correct EWMH behavior.

Runtime bugs found and fixed during verification:

- `src/core/errors.c` — rewritten: `meta_error_trap_push` passed the
  WM's private `Display*` to `gdk_x11_display_error_trap_push`, which
  only accepts GDK's own connection → startup segfault. Now a
  self-contained serial-range trap implementation on the WM
  connection. Same broken pattern fixed in
  `src/compositor/compositor-xrender.c`.
- `src/ui/frames.c` `show_tip_now` — style-attachment fix so control
  rects/tooltips work; and a double-click detection ordering bug
  (`meta_frames_note_press` ran before `fevent` fields were filled,
  so `is_double_click` could never be true) — fixed.
- `src/ui/fixedtip.c` — rewritten for GTK4: realize+present the tip
  window before measuring, position it via the WM's own X
  connection, mark it `_NET_WM_WINDOW_TYPE_UTILITY` (no frame, no
  taskbar entry), and NULL-safe monitor lookup.
- `src/core/window.c` `window_activate` — `_NET_ACTIVE_WINDOW`
  requests no longer focus window types that never take focus
  (utility/toolbar/dock/desktop/menu/splash), so GTK tooltips don't
  steal focus.

Known benign noise: "Menta"/"Simple" theme warnings (schema defaults
to themes not installed; marco falls back), MESA DRI3 warnings under
Xvfb, and an occasional "Buggy client `_NET_ACTIVE_WINDOW` timestamp
0" warning from GTK's own present path.

## libNexarisweather — real GTK4 port (was a stub)

`libNexarisweather-gtk4` now builds the **real upstream library**
(vendored from `Nexarisdesktop/libNexarisweather` into `src/` + `data/`),
replacing the compile-only `stub.c` (deleted). Meson build generates
`Nexarisweather-enum-types.{c,h}` via glib-mkenums and `Locations.xml`
via `xmllint --noblanks --dtdvalid` (English/C locale only — the
per-locale `Locations.<lang>.xml` msgfmt variants are not generated
yet; `po-locations/` was not vendored).

GTK3→GTK4 notes:

- **Deprecation cleanup complete** (2026-11-29): full rebuild produces
  zero warnings. The GTK-facing widgets were ported off the deprecated
  API:
  - `NexarisWeatherLocationEntry` keeps its `GtkEntry` base but the
    `GtkEntryCompletion` was replaced with an inline completer: a
    `GtkPopover` + `GtkScrolledWindow` + `GtkListView` driven by a
    `GListStore` of item objects → `GtkCustomFilter` →
    `GtkFilterListModel` → `GtkSingleSelection`. The original word-match
    logic is preserved verbatim; Up/Down/Return/Escape are handled by a
    capture-phase `GtkEventControllerKey`.
  - `NexarisWeatherTimezoneMenu` is now a `GtkBox` composite wrapping a
    `GtkDropDown` (GtkDropDown is final and can't be subclassed). The
    hierarchical `GtkTreeStore` became a flat `GListStore` of item
    objects; section headers and the removed blank separator rows are
    non-selectable items that snap the selection back. Public API
    (`new`/`set_tzid`/`get_tzid`) is unchanged, but the widget's parent
    type changed `GtkComboBox` → `GtkBox`.
  - `Nexarisweather_xml_load_locations()` now returns the
    `NexarisWeatherLocation` world tree directly instead of a
    `GtkTreeModel` of `WeatherLocation*` — the tree model only existed
    for the removed Nexarisweather applet, and
    `Nexarisweather_location_get_weather()` already does the
    `WeatherLocation` conversion publicly. `NexarisWEATHER_XML_COL_*` is
    gone. **API change.**
  - `weather-wx.c` radar loader calls are wrapped in
    `G_GNUC_BEGIN/END_IGNORE_DEPRECATIONS`: gdk-pixbuf 2.44 deprecated
    the entire `GdkPixbufAnimation` loader API with no animation-capable
    replacement (`GdkTexture` can't aniNexaris), and
    `weather_info_get_radar()` still returns `GdkPixbufAnimation*`.
- Only mechanical fixes were needed: `gtk_entry_set_text()` →
  `gtk_editable_set_text()`, `ZONEINFO_DIR`/`GETTEXT_PACKAGE`/
  `NexarisLOCALEDIR`/`NexarisWEATHER_XML_LOCATION_DIR` moved into a meson-
  generated `config.h`, `-lm` linked.
- `Nexarisweather-xml.h` is now installed publicly (upstream does;
  the stub hadn't).
- libsoup-3.0 `-devel` files are vendored under `local-rpms/usr/`
  (headers + .pc + .so symlinks, `Requires.private` stripped since
  only shared linking is used).

**GTK ownership gotcha worth remembering**: `gtk_list_view_new()`,
`gtk_filter_list_model_new()`, `gtk_single_selection_new()`, and
`gtk_drop_down_new()` *consume* the references passed to them
(transfer-full), while the `set_model`/`set_factory` property setters
are transfer-none. Passing an owned ref to a `*_new` constructor and
then unref'ing it is a double-free; the list-item factory must be kept
alive via `gtk_list_view_set_factory()` (the `new()` path does not ref
it either).

**Verified**: `libNexarisweather.so` builds with zero warnings, installs
headers/lib/data/`.pc` correctly, `meson test` passes
(`test_libNexarisweather`), `Nexarisweather_location_new_world()` parses the
full Locations.xml hierarchy, `weather_info_new()` fetches and parses
live METAR data (`KJFK` → valid, temp, icon). Runtime-verified under
Xvfb: location entry filters 5797 items ("new york" → 48 matches),
`set_city("KJFK")` resolves, timezone menu `set_tzid`/`get_tzid`
round-trips (incl. NULL and bogus ids), `Nexarisweather_xml_load_locations`
returns the world tree — all with zero criticals. The clock applet
rebuilds cleanly against the new headers. Installed to `stage/usr`.

## Wayland status

| Piece | State |
|-------|-------|
| Nexarissession-manager Wayland session | `startNexariswayland` + `Nexariswayland.desktop` + wayfire.ini shipped; builds |
| Nexarispanel core Wayland (layer-shell) | **builds and links** with `-Denable-wayland=enabled` (needs `source Nexarisenv.sh` for vendored gtk4-layer-shell) |
| wncklet window list on Wayland | **enabled** via in-tree xfw-lite shim over wlr-foreign-toplevel; runtime-verified |
| marco on Wayland | not needed — Wayfire is the compositor; marco GTK4 links (X11 WM). X11/XWayland are being dropped entirely; marco is frozen, X11-session-only |
| X11 runtime path | panel verified building; runtime smoke test pending a session |

### Nexarispanel Wayland fixes (this pass)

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

Verified running (~40 s, headless/pixman): `wayfire`, `Nexarissession`,
`Nexarispanel` stable; `wf-background`, caja desktop instance, xdg-desktop-
portal, gvfs monitors, gnome-keyring, evolution-data-server all spawn.
Known noise: `org.freedesktop.systemd1` activation failures (no user
systemd in the dbus-run-session env), `org.a11y.Bus` permission denied,
GLES2-only plugins (invert/switcher/aniNexaris effects) disabled under the
pixman renderer, layer-shell exclusive-zone warning from Nexarispanel.

Since then: `cage` was vendored for the nested/visible path (see
"Wayland runtime test — nested session verified" below), and
`Nexaristerminal` + `Nexarissettings-daemon` GTK4 builds now exist and run
(see their sections). Remaining gaps for a *usable* session: the
cage-nested or real-DRM backend (no headless-visible output), the
and caja's unfinished GTK4 interactions. (The ext-* gap is smaller
than feared: `foreign-toplevel` — the ext-foreign-toplevel-management
implementation GTK4/wlroots clients need — is already vendored and
enabled in wayfire.ini. `ext-workspace-v1` has no wayfire plugin at
all; wayfire-plugins-extra requires wayfire >= 0.11 and doesn't ship
it either.) Workspaces are instead driven through wayfire's JSON IPC
(`ipc`, `ipc-rules`, `vswitch` plugins — now enabled in the shipped
wayfire.ini) — see the xfw-lite notes above.

`./test-wayland-session.sh --test [all|lock|workspaces|caja|terminal|control-center]`
now runs isolated headless scenarios and tears down the session afterward;
`--nested --test` runs the same checks inside cage. On 2026-12-15,
`./test-wayland-session.sh --test all` passed lock, workspace switching, Caja,
terminal, and control-center launch. Rebuilt Caja against the active stage
prefix, corrected GtkShortcut ownership, and made GTK4 extension actions and
early tree selection degrade safely. Terminal now links only GTK 4; its
GTK3-only libegg drag helper is excluded from the build.

## Nexaristerminal — GTK4 port: runtime-verified on Wayland

`Nexaristerminal` GTK4 builds clean and **runs under Wayland** (tested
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
(non-fatal). Installed to `stage/usr/bin/Nexaristerminal`.

Follow-up cleanup pass: **all X11 code removed** — `gdkx.h`/Xlib
includes, `_NET_*` atom reads (`_NET_CURRENT_DESKTOP`,
`_NET_WM_DESKTOP`, `_NET_WM_STATE` demands-attention), `WINDOWID` env,
workspace tracking, and the `x11` pkg-config dep (meson + autotools).
Workspace/geometry code now no-ops outside X11. Also removed dead GTK3
`USE_SCROLLED_WINDOW` blocks in terminal-screen-container.c, dead
menu/action leftovers (`file_new_*_profile_callback`,
`terminal_window_map_cb`, `app_setting_notify_cb`,
`escape_underscores`, etc.), fixed `%d`-vs-float debug formats, and
cleaned unused-variable/sign-compare warnings. Remaining warnings are
GTK4 deprecation notices only (GtkTreeView stack in
terminal-accels/terminal-encoding, deprecated VTE APIs,
`gtk_widget_show/hide`, `g_value_array`). Builds clean; `meson test`
passes (desktop-file validation).

### Nexaristerminal — GTK4 residual bug-fix pass (verified)

Second pass over the port fixed real runtime bugs found by running the
staged binary (`Nexaristerminal --disable-factory -e ...` under X11/Wayland):

- `terminal_window_update_geometry`/`realize`: removed dead
  `gtk_widget_compute_bounds(..., NULL, ...)` debug calls that
  critical'd at every startup.
- `terminal_window_update_size_set_geometry`: port had replaced
  `gtk_widget_get_toplevel()` with
  `gtk_widget_get_ancestor(widget, GTK_TYPE_WINDOW)`, which returns NULL
  when the screen isn't inside the window yet → `g_assert` crash on
  startup. Now uses `gtk_widget_get_root()` and returns early when no
  `GtkWindow` root exists.
- `terminal_window_remove_screen`: `gtk_widget_unparent()` on a notebook
  page leaves GTK4's GtkNotebook internal page list/stack stale →
  `gtk_widget_snapshot_child` critical on next frame (fired whenever a
  terminal's child process exited). Now uses `gtk_notebook_page_num()` +
  `gtk_notebook_remove_page()`.
- Menubar was appended to `main_vbox` *after* the notebook (rendered at
  the bottom of the window); reordered before it.
- `gtk_notebook_set_current_page(..., dest_position)` guarded against
  `-1` (append) in `terminal_window_move_screen`.
- Clipboard `contents-changed` is not a GTK4 `GdkClipboard` signal —
  guarded connect silently never happened, so Edit→Paste sensitivity
  never updated. Now connects `changed`.
- `managed_shortcuts`/`sync_keybinding_shortcuts` refcount bugs:
  `gtk_shortcut_controller_add_shortcut()` takes ownership and
  `remove_shortcut()` returns it — the array now holds borrowed pointers
  and removed shortcuts are unreffed (was a double-free/leak).
- `terminal_screen` background image: `GdkPixbuf`→`GdkTexture` via
  `gdk_texture_new_from_filename()` (drops deprecated
  `gdk_texture_new_for_pixbuf` and dead draw-signal machinery).
- `.ui` files: stripped GTK3-only properties (`<packing>`,
  `border_width`, `window_position`, `destroy_with_parent`, `type_hint`,
  `use_underline`, `<attributes>`, `GtkFontDialogButton`/`GtkColorDialogButton`
  removed props, `GtkButtonBox`→`GtkBox`, dangling `model` refs,
  `GtkTreeSelection` as treeview child, etc.). Grid children that lost
  `<packing>` are now attached in code (`terminal-app.c`,
  `terminal-encoding.c`, `profile-new-dialog.ui` grid).
- GtkScale `format-value` signal removed in GTK4 →
  `gtk_scale_set_format_value_func()` in profile-editor.c.
- **Dialog response handling**: all `.ui` dialogs are plain `GtkWindow`
  (GTK4 removed `GtkDialog`'s action-area machinery), so `"response"` /
  `"delete-event"` connects silently failed and dialog buttons were dead.
  Added `terminal_util_connect_dialog_button_response()` /
  `terminal_util_connect_dialog_close_response()` helpers and wired
  confirm-close, set-title, keybinding-editor dialogs (matching upstream
  `action-widget` response ids); search-find now uses
  `terminal_search_dialog_set_response_callback()`.

Verified: builds clean (deprecation warnings only), `meson test` passes,
`Nexaristerminal --help-all` clean, `-e 'sleep N; exit'` runs produce zero
Gtk-CRITICALs including the child-exit/remove-screen path, SIGTERM
shutdown clean.

### Nexaristerminal — libegg/SM-client GTK4 port + audit fixes

Audit found the default meson build (`sm=true`) was broken two ways:
`gtk_get_option_group()` doesn't exist in GTK4 (compile error in
terminal.c), and the vendored `subprojects/Nexarissubmodules` libegg still
depended on `gtk+-3.0`, so `-Dsm=true` binaries linked libgtk-3 alongside
libgtk-4 and aborted at startup ("GTK 2/3 symbols detected"). install.sh
had been masking this with `-Dsm=false`.

Ported libegg to GTK4 following the Nexarispanel pattern:

- `subprojects/Nexarissubmodules/meson.build`: `gtk+-3.0` → `gtk4`;
  `libegg/meson.build`: `eggtreemultidnd` dropped (GTK3-only drag API).
- New `libegg/libegg-compat.h`: `egg_x11_*` wrappers for the deprecated
  GTK 4.18+ `gdk_x11_*` accessors still needed on X11.
- `eggsmclient-xsmp.c`, `eggdesktopfile.c`: `<gdk/gdkx.h>` →
  `<gdk/x11/gdkx.h>`, `GdkScreen` → `GdkDisplay` for
  `EGG_DESKTOP_FILE_LAUNCH_SCREEN`, startup-notification screen number via
  compat wrappers, `gtk_window_set_default_icon_from_file` dropped
  (GTK4 has no file variant), `broadcast_startup_message` calls wrapped
  in `-Wdeprecated-declarations` pragmas.
- `terminal.c`: removed the nonexistent `gtk_get_option_group()` call
  (GTK4 has no GTK option group; the egg SM group is still passed).
- `meson_options.txt`: `sm` default back to `true`;
  `install.sh` Nexaristerminal options now `-Dskey=false -Dsm=true`.
- `configure.ac`: `GTK_REQUIRED` 3.22.0 → 4.0.0 (stale label).

Verified: default `meson setup` builds with `smclient support: true`,
`ldd` shows no libgtk-3 (libSM/libICE/libX11 remain — required by XSMP),
`--help-sm-client` lists the SM options, `meson test` 2/2, and
`-e 'echo; sleep'` runs clean under headless Wayland (cage) with zero
Gtk-CRITICALs.

### Nexaristerminal — drop targets + autotools cleanup (this pass)

- **Custom drop MIME types restored** (`terminal-screen.c`): the GTK3
  target table's non-GType formats — `application/x-color`,
  `text/x-moz-url`, `_NETSCAPE_URL`, `property/bgimage`,
  `x-special/Nexarisreset-background`, `x-special/gnome-copied-files` —
  are now accepted via a `GtkDropTargetAsync` (payload read async as
  `G_TYPE_BYTES`, decoded per type, mirroring the GTK3
  `drag_data_received` switch). Color drops set the profile background,
  `property/bgimage` sets the background image, the reset target clears
  it, and the browser/copied-files formats feed the URI to the shell.
  Standard uri-list/text/octet-stream drops still go through the
  existing `GtkDropTarget`.
- **Autotools SM path fixed**: `src/Nexarissubmodules` (unpopulated,
  GTK3-only git submodule) is gone. `src/Makefile.am` now builds a
  `libegg.la` convenience lib directly from the already-ported
  `subprojects/Nexarissubmodules` checkout (same sources the meson wrap
  uses), with `eggtreemultidnd` excluded exactly like the meson build.
  `.gitmodules` removed, `configure.ac`/`po/POTFILES.in` updated.
  Verified: `./autogen.sh && make && make check` — builds clean,
  links only `libgtk-4`, `smclient support: yes`, tests PASS.

**Earlier "remaining debt" items are now stale/resolved**: the
keybinding/encoding dialogs already use `GtkColumnView`/`GtkDropDown`
(the `.ui` files have no `GtkTreeView`), `g_value_array` storage is
gone, `gtk_widget_show/hide` and `GtkTreeView`/`GtkComboBox` are fully
ported, and a clean rebuild shows **zero deprecation warnings**. The
only `vte_terminal_copy_clipboard` references are dead `#else` branches
of `VTE_CHECK_VERSION (0, 50, 0)` (never compiled on VTE 0.84).

### Nexaristerminal — Wayland resize/geometry limits (2026-12-27)

Re-investigated the two remaining "regressions" (geometry hints,
window-move restore). Both are **inherent GTK 4 / Wayland limits**, not
porting bugs, and cannot be restored without a compositor-specific
protocol that Wayfire does not expose (GTK 4.24 headers confirm none of
the old APIs exist):

- **No resize increments (the old "geometry hints").** The GTK3 code set
  `GdkGeometry` (`width_inc`/`height_inc`/`base_width`/`base_height` plus
  min sizes) via `gtk_window_set_geometry_hints()` so the window manager
  snapped resizes to whole character cells. GTK 4 removed
  `gtk_window_set_geometry_hints()` and there is no `gtk_window_resize()`;
  Wayland has no resize-increment concept, so a user-resized window lands
  on arbitrary pixel sizes and VTE reclaims whole rows/columns with a
  partial cell left over. Sizes are still honoured:
  `terminal_window_update_size_set_geometry()` computes
  `chrome + cells*cell_size` and requests it with
  `gtk_window_set_default_size()` — the only size API GTK 4 offers. Zoom
  and View→size-to still resize correctly because they route through the
  same path.
- **No window-position restore.** `terminal_window_XParseGeometry()`
  still parses the `+X+Y` part of a `--geometry WxH+X+Y` string, but GTK 4
  has no `gtk_window_move()` and Wayland forbids clients placing their own
  toplevels (the compositor decides placement), so the parsed position is
  discarded. Saved session geometry stores only `WxH`
  (`terminal-window.c` session-save) for the same reason. `--geometry`
  therefore restores size, not position.

Verified this pass: `nexaris-terminal/builddir_installer` is up to date
(no work outstanding); a headless Wayland run
(`WLR_BACKENDS=headless WLR_RENDERER=pixman dbus-run-session -- cage --
nexaris-terminal --geometry 100x30 -e '…'`) maps the window and exits with
**zero Gtk-CRITICALs** — only host-setup noise (a11y bus, portals, headless
Vulkan surface warnings).

## Nexarissettings-daemon — GTK4 port: builds, runs on Wayland

The tree was already GTK4 (`gtk4` in configure.ac, gtk-layer-shell
Wayland hooks). Autotools build in `builddir/`, installed to stage
(`stage/usr/libexec/Nexarissettings-daemon`, plugins in
`stage/usr/lib/Nexarissettings-daemon/`).

Verified running inside the Wayland session — daemon stays alive,
plugins load. Expected Wayland limitations (graceful, by design):

- xsettings plugin runs for XWayland clients (its GTK4-invalid
  monitor signals were replaced with the monitors `GListModel`
  `items-changed` — see below).
- X11-only plugins are gated by `X11Only=true` in their
  `.Nexarissettings-plugin` files (`Nexarissettings-plugin-info.c`
  skips them on Wayland): a11y-keyboard, keybindings, keyboard,
  media-keys, mouse, xrandr — plus **xrdb**, which was missing the
  flag and is now `X11Only=true` (it only spawned `xrdb` against an
  X display; verified `libxrdb` no longer loads on Wayland).
  wlrandr is `WaylandOnly=true`. Keyboard layout, keybinding grabs,
  and pointer acceleration are compositor-side on Wayland (wayfire
  `xkb-bindings`/`bindsym`), so those plugins have no client-side
  port path — gating is the correct end state.
- background plugin **ported to GTK4 and enabled on Wayland** —
  see "Wayland background manager" below.
- clipboard plugin is built for `zwlr-data-control-manager-v1`
  (wayfire's clipboard protocol) — enabled and **runtime-verified**
  in the headless wayfire session: `wl-copy`/`wl-paste` round-trip,
  primary selection (`wl-copy -p`/`wl-paste -p`), correct MIME
  advertisement, and clipboard persistence — msd caches offers and
  re-asserts its own `zwlr_data_control_source_v1` after the source
  client exits (up to ~2 s reoffer delay), so pasting still works
  after `wl-copy` terminates. The X11 code path is retained for X11
  sessions behind `GDK_WINDOWING_X11` ifdefs.
- `org.gnome.SessionManager`/media-keys GrabMediaPlayerKeys calls
  fail — no GNOME session services; Nexarissession provides its own
  endpoints where implemented.

`wlrandr` plugin **ported to GTK4 and enabled** (this pass):

- `plugins/wlrandr/msd-wlrandr-manager.c` — the ~2400-line Wayland
  core (wlr-output-management protocol, config persistence,
  D-Bus `org.nexaris.SettingsDaemon.WLRANDR`/`_2` API, rollback
  confirmation) was already GTK-free; the GTK3 surface was only the
  ayatana-appindicator tray + GtkMenu popup and one
  GtkMessageDialog. The tray is now `MsdStatusIcon`
  (`plugins/common/msd-status-icon.c`, a StatusNotifierItem +
  dbusmenu implementation already used by the xrandr plugin): menu
  items are built with `msd_status_icon_menu_*` and activations
  arrive as action strings (`enable:`, `mode:`, `rot:`, `sync:`,
  `configure`) dispatched to the same apply paths. Submenus
  (Resolution/Rotation) use `msd_status_icon_menu_item_submenu`.
- Rollback confirmation dialog kept on deprecated-but-shipped GTK4
  `GtkDialog`/`GtkMessageDialog`; `gtk_widget_destroy` →
  `gtk_window_destroy`, `gtk_container_add` → `gtk_box_append`,
  `gtk_widget_show_all` → `gtk_window_present`, and the GTK3
  `destroy` signal → `unrealize` + `close-request` (GTK4 has no
  widget `destroy` signal).
- `plugins/wlrandr/Makefile.am`: dropped `APPINDICATOR_*`, added
  `libcommon.la` + `plugins/common` include path;
  `plugins/Makefile.am`: wlrandr moved from `disabled_plugins` to
  `enabled_plugins`.
- Fixed a latent bug in `msd-status-icon.c`: `toggle-state` was set
  as a string ("1"/"0") but dbusmenu expects an int — now uses
  `dbusmenu_menuitem_property_set_int` with
  `DBUSMENU_MENUITEM_TOGGLE_STATE_*` (was spamming
  LIBDBUSMENU-GLIB-WARNINGs and leaving checkmarks unset).

Verified on headless wayfire + private session bus: msd loads the
plugin, `org.nexaris.SettingsDaemon.WLRANDR`/`_2` introspect and
`GetConfiguration` answer, and with
`org.nexaris.SettingsDaemon.plugins.wlrandr show-notification-icon=true`
the icon publishes `org.kde.StatusNotifierItem-*` on the bus with a
submenu-bearing dbusmenu and zero warnings. This completes the
Wayland display chain: `Nexarisdisplay-properties` (GTK4 build uses
`-Dwayland=disabled`) → D-Bus `WLRANDR` → this plugin →
`zwlr_output_manager_v1`.

Follow-up fixes this pass:
- `configure.ac`: `gtk-layer-shell-0` → `gtk4-layer-shell-0`
  (the GTK3 .pc was injecting `-I/usr/include/gtk-3.0` ahead of GTK4
  and breaking every TU that included `<gdk/gdk.h>`), and the
  `gdk/gdkwayland.h` check updated to GTK4's
  `gdk/wayland/gdkwayland.h`.
- Wayland detection (`HAVE_WAYLAND`) kept for the clipboard plugin
  (now on `zwlr-data-control-manager-v1`, which wayfire serves).

### Wayland background manager (ported to GTK4, runtime-verified)

`plugins/background/msd-background-manager-wayland.c` was GTK3-only
and gated behind `BUILD_WAYLAND_BG` (forced false). It is now built
whenever `have_wayland=yes` and **runtime-verified** in the headless
wayfire session: `Nexarisbackground` appears in
`window-rules/list-views` as a `background`-layer surface covering
the full output (`0,0 1280x720`, under the panels like swaybg).

Port notes:

- Per-monitor `GtkWindow`s on the `GTK_LAYER_SHELL_LAYER_BACKGROUND`
  layer via gtk4-layer-shell; `GtkDrawingArea` renders through
  `gtk_drawing_area_set_draw_func` (GTK4 has no widget `snapshot`
  signal / `size-allocate`).
- **gtk4-layer-shell link order**: the library interposes
  wayland-client symbols and must load before libwayland-client.
  Plugins are dlopen'd after `gtk_init_check()` — too late — so
  `libgtk4-layer-shell` is now linked into the `Nexarissettings-daemon`
  binary *ahead of* `libgtk-4` in `DT_NEEDED`
  (`Nexarissettings-daemon/Makefile.am`), with a `gtk_layer_is_supported()`
  call in `main()` keeping it under `--as-needed`. The old
  `g_module_open()` preload could not fix symbol order (wayland-client
  loads as its dependency first).
- **Full-output coverage**: layer-shell effective geometry excludes
  higher layers' exclusive zones (panels), which inset the wallpaper.
  GDK4 has no workarea API, so the plugin queries wayfire's JSON IPC
  (`window-rules/list-outputs`, `$WAYFIRE_SOCKET`) for each output's
  workarea and counteracts the insets with negative layer margins.
  Non-wayfire compositors fall back to zero insets.
- **Monitor changes**: GTK4 dropped `GdkDisplay::monitors-changed` and
  per-monitor change signals; add/remove now comes from the monitors
  `GListModel` `items-changed`, and output resizes are caught by the
  draw func's size-change detection.
- **`show-desktop-icons` toggling** works via `caja_desktop_is_showing`
  + `changed::show-desktop-icons` (3-arg detailed-signal signature).
- `plugins/xsettings`: same GTK4 signal removals — monitor scale
  recalc now hooks the monitors `GListModel` `items-changed`.

`libNexaris-desktop` `NexarisBG` was a stub with no-op
`Nexaris_bg_load_from_gsettings`/`Nexaris_bg_draw` and no `changed`/
`transitioned` signals. `Nexarisgtk4-stubs.c` now implements real
settings loading (all `org.nexaris.background` keys, with change
detection emitting `changed`), save-to-gsettings (hex colors), and
actual rendering: solid/horizontal/vertical-gradient background,
image placements (tiled/zoomed/centered/scaled/stretched/spanned),
and `picture-opacity`. `Nexaris_bg_draw` renders through an RGB24
cairo surface so the result can be `copy_area`'d into opaque caller
pixbufs. Other NexarisBG APIs (crossfade, thumbnails, root-surface
helpers) remain stubs.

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
- `libNexariskbd-gtk4`: `Nexariskbd_indicator_global_init`,
  `Nexariskbd_status_global_init`, and `Nexariskbd_keyboard_drawing_init` no
  longer call `GDK_DISPLAY_XDISPLAY()`/`XkbQueryExtension` on non-X11
  displays (would have segfaulted on Wayland); removed a duplicate
  `gdkx.h` include and two stray `printf()`s in keyboard-drawing.c.
  Verified with `gcc -fsyntax-only` (0 errors).

Remaining known X11-only-with-no-fallback areas (by design or dormant):
keybindings/media-keys/mouse/keyboard settings
plugins, startup notification (disabled in libNexaris-desktop),
libwnck itself is X11-only. (Clipboard and wncklet Wayland gaps are
now closed — see their sections.)

## Wayland runtime test — nested session verified

`test-wayland-session.sh --nested` runs wayfire inside `cage` (a
visible window on the host GNOME Wayland session), with wayfire using
`WLR_BACKENDS=wayland`. `XDG_CONFIG_DIRS` now includes
`stage/usr/etc/xdg` so xdg autostart entries (Nexarissettings-daemon,
etc.) are found — note the path must end in `/xdg`.

Verified stable (~60 s+): `wayfire`, `Nexarissession`, `Nexarispanel`,
`Nexarissettings-daemon`, caja (desktop instance exits early, as
observed in that session run), gvfs/portal/keyring/evolution-data-server
spawn. A later standalone Caja window smoke test is recorded below.

Still needed for a *usable* session: real DRM seat or keep using the
cage-nested path, and finishing caja's GTK4 interactions. A later
standalone smoke test no longer reproduced the earlier view-construction
crash; full desktop and file-operation workflows are not yet verified.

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
`Nexarissubmodules/libegg` submodule populated and ported).

**Autotools build now works end-to-end** (local toolchain bootstrapped
from SRPMs into `~/Nexaris/local-tools`, `gtk-doc.m4`/`gobject-introspection.m4`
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

**Window-mapped runtime (this pass, commit 78fe0df)**: `caja /tmp`
now maps a real toplevel on X11 (verified via `_NET_CLIENT_LIST` on
Xvfb+marco `:99` with `GDK_BACKEND=x11` — note the dev environment
defaults `GDK_BACKEND=wayland`, so X11 tests must override it) and on
the host Wayland session, surviving 45-60s runs without crashing.
Startup crash chain fixed:

- `create_window()`: `"screen"` widget property no longer exists on
  `GtkWindow` → `gtk_window_set_display()` instead.
- `init_gtk_accels()`: `gtk_accel_map_get()` compat returns NULL →
  guarded the `"changed"` signal connect.
- `ui_manager_register_action()`: toggle actions must be created with
  `g_simple_action_new_stateful()`; crucially, both
  `g_simple_action_new_stateful()` and `g_simple_action_set_state()`
  **consume** the passed `GVariant` reference (verified with a
  minimal C repro) — the extra `g_variant_unref()` left dangling
  action state that crashed GTK's menu tracker
  (`gtk_menu_tracker_item_action_added` → `g_variant_release_children`).
- Toolbar rebuild (`ui_manager_rebuild_widget`): was unparenting
  *every* box child, finalizing proxy buttons still referenced by
  `GtkAction::proxies` and the navigation-window spinner referenced by
  `details->spinner` (dangling → `gtk_widget_set_visible` segfault in
  `real_sync_allow_stop`). UI-built children are now tagged
  (`caja-ui-managed`/`caja-ui-action` data) and only those are
  unparented, after delisting them from `action->proxies`.
- `caja-navigation-window-pane.c`: `GtkToggleButton` has no `"image"`
  property in GTK4 → `gtk_button_set_child()`.
- `caja-window-toolbars.c`: `set_spinner_active` ran before the
  spinner existed → NULL guard.

Remaining log noise (~166 lines/run): dead signal connects
(`style_set`, `event_after`, `popup-menu`, `motion-notify-event`,
`unroot`/`root`), removed widget properties (`GtkSpinner:active`,
`is_important` on actions, `stock-size` on cell renderers), floating-
object-finalized warnings, and `GtkCellRendererPixbuf` `surface`
attribute warnings — all non-fatal, to be cleaned up as the remaining
widget event paths are ported.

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

### Icon-container input pass (2026-11-30)

- `eel-canvas`: new canvas-level `"event"` signal (`EelCanvasClass.event`
  vfunc) emitted for input events no canvas item consumed — the GTK4
  replacement for the widget `*_event` vfuncs. Pointer/key controller
  callbacks now route unhandled events there; `EelCanvasEvent` gained
  `time` and `n_press` fields (GtkGestureClick click count replaces
  GDK_2/3BUTTON_PRESS).
- `caja-icon-container`: `canvas_event_cb` dispatches the signal to the
  GTK3 handlers (button press/release, motion, key press) via synthesized
  compat event structs; background drawing moved from the dead `draw()`
  vfunc into a real `snapshot()` vfunc (background first, then the canvas
  parent paints scroll region + items); focus in/out moved to
  `GtkEventControllerFocus`; typeahead search approxiNexarisd by appending
  the key's Unicode char to the hidden entry (gtk_widget_event is gone —
  dead keys/IM composition not reproduced).
- Fixed `gtk_snapshot_append_cairo(bounds=NULL)` criticals in
  `eel_canvas_snapshot` and the container snapshot.
- Fixed `GDK_2/3BUTTON_PRESS` compat landmine (they alias
  GDK_BUTTON_PRESS, so old type checks swallowed every press) — icon
  button handling now uses `n_press`.
- Verified: full `make` clean; `caja /tmp` runs 12s+ under headless
  wayfire with no crash and no append_cairo criticals. Remaining log
  noise is the known GtkUIManager/GtkAction/GtkMenu stub layer and
  unrelated widget signal stubs (`style_set`, `event_after`,
  `enter/leave-notify-event`, `drag-data-get` on GtkBox).

**GtkMenu compat layer (2026-11-30 pass)**: the hand-built popup menus
that were complete no-ops now work. `libcaja-private/caja-menu-compat.c`
implements the `gtk_menu_*`/`gtk_*_menu_item_*` compat surface on real
GTK4 widgets: a "menu" is a `GtkPopover` + vertical `GtkBox`, items are
`GtkButton`/`GtkCheckButton` rows (GTK4 `GtkButton` still emits
`activate`), separators are `GtkSeparator`. `gtk_menu_attach_to_widget`
records the anchor; `gtk_menu_popup_at_widget`/`_at_pointer`/`_popup`
parent the popover to the anchor and `gtk_popover_popup()` it (note:
`gtk_popover_present()` does NOT show a manually-parented popover —
verified empirically). GTK4 `gtk_widget_set_parent` *adopts* the widget
(parent owns the only ref; `unparent` finalizes it), so menus stay
parented+hidden after close — same lifetime semantics as GTK3
`gtk_menu_attach_to_widget`. Covered: emblem-sidebar rename/delete,
navigation-window-pane tab popup, spatial-window location popup
(`"deactivate"`→`"closed"` for its nested main loop), navigation-action
history menu shell. `eel_image_menu_item_new_from_icon/_from_surface`
and `bookmark_image_menu_item_new_from_surface` now return flat
`GtkButton` rows, which also revives the previously dead `"activate"`
callbacks in places-sidebar. `gtk_menu_item_set_label` now really sets
button/check-button labels. `GtkMenuToolButton` proxy path
(`gtk_menu_tool_button_set_menu`, `"show-menu"`) remains stubbed —
back/forward history dropdown still absent. Verified: standalone compat
test (present/map/close/re-present, activate callbacks) clean;
`caja /tmp` 30s run on host Wayland, no crash, no new warnings.

**Major remaining gaps (compile-clean but functionally stubbed):**
- `GtkUIManager`/`GtkAction` layer is partially ported
  (`caja-ui-manager-gtk4.c`: GMenuModel trees + GtkPopoverMenuBar/
  PopoverMenu/Box toolbars + GSimpleAction bridge) but `GtkMenu`-era
  details remain: `GtkMenuToolButton` proxies, `"show-menu"` refills,
  menu-item proxies for `gtk_ui_manager_get_widget`, action sensitivity
  edge cases. Context menus via ui-manager popups are real; the
  hand-built menus above are real; everything else still needs the
  full `GMenu`/`GAction`/`GtkPopoverMenu` treatment.
- Many `*_event`/`button_press_event`/`key_press_event`/`configure_event`
  vfunc assignments in other widgets (windows, views, side pane) were
  removed rather than re-implemented. Needs `GtkEventController*`/
  `GtkShortcut` pass.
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
- Emblem-sidebar drop targets and shortcuts/places-sidebar drag source
  reworked onto GTK4's GdkContentFormats/GtkDropTarget/GdkDrop API —
  present in the working tree, not yet verified.

### Current-tree verification (2026-11-29)

- `make -j$(nproc)` clean; `make check` passes (`check-eel`,
  `check-caja` — 1 PASS each, 0 FAIL).
- `src/caja` links `libgtk-4` + `libgtk4-layer-shell` + wayland-client
  (X11 libs optional via `PKG_CHECK_MODULES([X11], ...)`).
- Installed to `stage/usr`; `caja --version`/`--help`/`-c` self-check
  all run.
- Headless wayfire session (`test-wayland-session.sh`): two `caja`
  processes spawn (desktop + window); no Gtk-/Gdk-CRITICALs or crashes
  in the session log — only the known benign icon-theme critical in
  `--check` mode (no display) and pre-existing session noise
  (systemd1/a11y activation).

## Nexariscontrol-center — GTK4 port: 5 capplets build and run

Upstream `Nexariscontrol-center` 1.29.1 (`Nexariscontrol-center-master/`,
Meson, `builddir_gtk4`, prefix `stage/usr`). A ~5000-line
`Nexariscc-gtk4-compat.h` (force-included via `add_project_arguments`)
provides the GTK3 API surface the capplets need; it self-disables on
targets without GTK4 cflags (glib-only unit tests).

**Builds, installs, and launches cleanly** (verified 8s runs, only
benign GTK3-theme CSS warnings):

The GTK4 staged build does not require `libmarco-private`.
Marco-dependent titlebar previews are omitted when that library is
unavailable; other appearance previews continue to build.

- `Nexarisappearance-properties` — themes, background, fonts, desktop
  icons. `theme-thumbnail.c` fully rewritten: `GtkOffscreenWindow` /
  `meta_preview_*` replaced by realize+map+measure+`GtkSnapshot` →
  `GskCairoRenderer` → `GdkTexture` → `GdkPixbuf` (verified recipe).
  `wm-common.c` rewritten: raw Xlib + polling `GSource` (GTK4 dropped
  `gdk_window_add_filter`/`GdkXEvent`). Icon-theme `load_icon` shim
  rasterizes `GtkIconPaintable` via the same snapshot path.
- `Nexarismouse-properties`
- `Nexariskeyboard-properties` — XKB layout picker; radio-button groups
  bridged to `GtkCheckButton` groups.
- `Nexarisdisplay-properties` — **wlrandr (Wayland) path works**:
  `scrollarea.c` fully rewritten as a `GtkWidget`+`GtkScrollable`
  canvas (GtkGestureClick/EventControllerMotion input, `snapshot`
  vfunc, cairo backing store preserved). Monitor hotplug moved to the
  `GListModel` `items-changed` signal; key-nudge ported to
  `GtkEventControllerKey`. **xrandr (X11) path is partially ported**: the GTK4 libNexaris-desktop
  now builds the real Nexarisrr sources (`nexaris-rr.c`, `nexaris-rr-config.c`,
  `nexaris-rr-output-info.c`) behind `nexaris-rr-gtk4-compat.h` shims for the
  GTK2 APIs GTK4 removed (GdkWindow/GDK_WINDOW_XID, window filters, GdkScreen).
  `NexarisRRLabeler` ported to GTK4/Wayland using `gtk-layer-shell` for monitor label overlays.

**Build status by capplet** (all are wired into `capplets/meson.build`; none excluded solely for GTK3):

- **GTK4-native**: appearance, display, keybindings, keyboard, mouse, time-admin, about-me, default-applications, accessibility, network (+ common lib) — all rebuild with `-Wdeprecated-declarations` and emit zero warnings (verified 2026-12-27)
- **Dependency-gated**: system-info (libgtop-2.0 + udisks2, `required: false`; also rebuilds `-Wdeprecated-declarations`-clean)
- **Excluded**: windows (X11/marco-dependent, removed from build), font-viewer (not a capplet), typing-break (deleted)

(`time-admin` was ported and added to the build 2026-12-09. `about-me`'s
fingerprint finger-selector was moved from `GtkComboBox`/`GtkListStore`
to `GtkDropDown`/`GtkStringList` 2026-12-27. A few GTK4-deprecated
dialogs (GtkAssistant/GtkDialog) remain where used but are wrapped in
`G_GNUC_IGNORE_DEPRECATIONS`.)

**UI-file fixes applied** to the built capplets' `.ui` files:
`internal-child="vbox"/"action_area"` → plain children,
`GtkButtonBox`→`GtkBox` (+`layout-style`/`can-default`/`image`/
`always-show-image`/`secondary` props stripped), `GtkAlignment`→`GtkBox`,
`GtkRadioButton`→`GtkCheckButton`, `GtkEventBox`→`GtkBox`,
`draw-indicator`/`use-stock`/`shadow-type`/`relief` props stripped,
`visible-window` stripped, `left/right/top/bottom-padding` stripped.
Sub-dialogs loaded lazily may still hit residual GTK3 `.ui` properties
(e.g. `events`, underscore-style packing props, `GtkTable` sections) —
verified only for the main windows.

## Nexariscontrol-center — shell/ launcher ported (GTK4)

`shell/` (~5500 lines of libslab-derived widgets) is now built and
runs: `Nexariscontrol-center` launches with zero criticals (verified
10s headless run). Ports:

- `themed-icon` — `GtkImage` subclass → `GtkWidget` holding a
  `GdkPaintable` (snapshot-scaled); `Nexarisutils` now resolves icon
  names/absolute paths via `gtk_icon_theme_lookup_icon` /
  `gdk_texture_new_for_pixbuf`.
- `app-resizer` — `GtkLayout` subclass → `GtkWidget` + `GtkScrollable`
  (GTK4 scrollable = `hadjustment`/`vadjustment`/`hscroll-policy`/
  `vscroll-policy` GObject properties, `get_border` iface only);
  measure/size_allocate/snapshot vfuncs; column-relayout logic kept.
- `tile` — GTK3 widget vfuncs (`button_release_event`, `key_release`,
  `popup_menu`, `drag_begin`/`drag_data_get`, `draw`) replaced by
  `GtkGestureClick` + `GtkEventControllerKey`/`Focus`/`Motion`
  controllers; URI drag now a real `GtkDragSource` with a
  `text/uri-list` `GdkContentProvider`.
- `tile-action`/`application-tile` — `GtkMenuItem` fields → `GtkWidget*`
  (compat menu items are `GtkButton`s); context-menu population via
  `gtk_menu_shell_append`; ATK calls go through the existing
  `GtkAccessible` shims; removed `size-allocate` callback (GTK4 labels
  wrap natively) and a `gtk_widget_show_all` on the popover menu that
  crashed realize-without-parent.
- `slab-section` — `style-set`/`expose-event` gone; title colors now a
  fixed Nexaris selection orange (`#f57900`) for Style1 and GTK4's
  `dim-label` class for unselected Style2 titles (theme-color lookup
  is not available in GTK4).
- `shell-window` — dropped `gtk_widget_set_app_paintable` /
  `gtk_frame_set_shadow_type` (removed APIs); `search-bar` grab_focus
  returns gboolean (GTK4 signature), `GtkSearchEntry` treated as
  `GtkWidget`+`GtkEditable` (not a `GtkEntry` subclass in GTK4);
  `control-center.c` uses `gtk_init()` + manual `--hide` scan
  (`gtk_init_with_args` misuse dropped); window `delete-event` →
  `close-request`, `key-press-event` → `GtkEventControllerKey`.
- `Nexariscc-menu-compat.c` — the GtkMenu/GtkMenuItem compat layer
  (GtkPopover + GtkBox of GtkButton/GtkCheckButton rows) is compiled
  into the launcher; menu items pop up via `gtk_popover_popup`.
- Compat header additions: `gtk_init_with_args`, preferred-size
  accessors, `gtk_container_set_focus_vadjustment` no-op,
  `atk_object_set_description`, `gtk_icon_theme_get_for_screen`,
  `gtk_icon_theme_load_surface` NULL stub, `GTK_STYLE_CLASS_*`,
  `gtk_widget_has_screen`/`get_screen`, drag-target stubs,
  `gtk_widget_set_child_visible`.

Known approximations: selection highlight in app-resizer is a fixed
translucent `#4a90d9` (no theme color lookup in GTK4); Style1 section
title is hardcoded Nexaris orange rather than theme-derived; menu
submenus (`gtk_menu_item_set_submenu`) remain no-ops; context-menu
items are plain buttons (no keyboard nav/accelerators).

## Nexariscontrol-center — keybindings/ ported (GTK4)

`capplets/keybindings/` (~4000 lines) is now built and launches cleanly
(headless run, no criticals).  This was a from-scratch rewrite of the
view layer:

- `eggaccelerators.c/.h` — `GdkKeymap`/`XGetModifierMapping` replaced
  with libxkbcommon (`xkb_keymap_new_from_names` + keycode scan for
  keyval→keycode; static XKB modmap: Mod1=Alt, Mod2=NumLock, Mod4=Super).
- `eggcellrendererkeys.c/.h` → `eggaccelbutton.c/.h` — the custom
  `GtkCellRenderer` became `EggAccelButton`, a `GtkButton` subclass
  that captures the next key press via `GtkEventControllerKey`
  (Backspace clears, Escape cancels; modifier-only presses ignored).
- `Nexariskeybinding-properties.c` — `GtkTreeStore`/`GtkTreeModel` kept
  as the data model (still shipped, deprecated); the `GtkTreeView` was
  replaced by a `GtkListView` + `GtkSignalListItemFactory` showing a
  flattened `ShortcutRow` list (section headers expand/collapse,
  double-click/Enter activates, `GtkSingleSelection` drives the
  remove-button sensitivity).
- `.ui` — `GtkTreeView` removed (list built in code), `GtkButtonBox`→
  `GtkBox`, GTK3-only properties dropped.

Known simplifications: section collapse state is per-title (not per
path), list rebuilds on any keybinding change (scroll/selection not
preserved), inline description editing was dropped in favour of the
existing custom-shortcut dialog, and interactive column sorting is
gone (insertion order kept).

## Not started

- Nexariscontrol-center capplet GTK4-native port: all built capplets
  (appearance, display, keybindings, keyboard, mouse, time-admin,
  about-me, default-applications, accessibility, network, system-info)
  build with `-Wdeprecated-declarations` and emit zero warnings
  (verified 2026-12-27). windows excluded (X11/marco); typing-break
  deleted. (`time-admin` was ported and added to the build 2026-12-09.)
- libNexarisweather per-locale `Locations.<lang>.xml` generation
  (`po-locations/` not vendored).

(Nexarissettings-daemon has since been built and runtime-verified —
see its section above.)

## Recommendations (updated)

1. ~~Finish the frames.c raw-X11 rewrite~~ — **done**: marco GTK4 builds
   and links, and is **runtime-verified as a window manager** under
   Xvfb/X11 (see the marco section).
2. ~~Wait for GTK4 xfw~~ — **done**: in-tree `xfw-lite` shim enables the
   wncklet Wayland backend without external xfw (see Nexarispanel section).
3. ~~Decide libNexarisweather~~ — **done**: real upstream port builds,
   links, and fetches weather data (see the libNexarisweather section).
   Remaining polish: per-locale `Locations.<lang>.xml` generation and
   moving the widgets off GTK4's deprecated widget API.
4. **Usable-session gaps** (the real remaining work, in rough priority
   order): caja DnD drop targets + remaining GtkUIManager edge cases;
   the known Wayland/X11 gaps listed above (X11-only settings
   plugins); and a
   real-DRM (non-cage-nested) Wayland session test. X11 runtime
   verification is no longer a goal — X11/XWayland are being dropped.
   GTK4 theme coverage remains limited to the two themes with native
   `gtk.css` files; the remaining themes require the libAdapta runtime or
   complete GTK4 theme implementations for full application theming.

## Real-DRM validation workflow (2026-12-15)

`test-wayland-session.sh` now has safe real-seat modes:

- `--drm-check` verifies the user, inherited display environment,
  `/dev/dri`, logind session identity, and Wayfire executable.
- `--drm` repeats the preflight and starts Wayfire with
  `WLR_BACKENDS=drm` instead of the headless or nested backends.

The DRM mode must be started from a logind-managed TTY after the existing
graphical session is stopped. It is intentionally not launched from the
current desktop session. The host used for this update has `/dev/dri/card1`
and is enrolled in logind seat `seat0`; the preflight is blocked here only
because this shell inherited the active `wayland-0`/`:0` desktop and has no
`XDG_SESSION_ID`. That is the expected safe preflight result for an active
desktop session, not a DRM-launch attempt.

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
accelerator strings; `meson test` passes and the binary links
cleanly.

## Nexarispanel Wayland — runtime-verified rendering (this pass)

The panel now renders correctly at its configured 24px on both toplevels
under the nested Wayfire session. Verified via `grim` screencopy +
widget-tree inspection (gdb):

- **Both bars render applets.** Top: menu bar (Applications/Places/
  Desktop), clock, notification area. Bottom: show-desktop, window-list,
  workspace-switcher.
- **All six objects load in-process.** `NexarisPanelAppletFrameDBus` frames
  are used for every applet because Nexaris's in-process applets still speak
  the `org.nexaris.panel.applet.*` D-Bus protocol — the panel process itself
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
- ~~**"Blank" bottom bar was a theme-contrast artifact, not a bug.**~~ —
  resolved: `WNCKLET_HAVE_WAYLAND` is now on, so the wncklet applets
  build the real GTK4 tasklist/workspace-switcher UI instead of the
  placeholder labels.
- **Notification area** collapses to ~0px — expected, no StatusNotifier
  items are running in the test session. The headless Wayfire session loaded
  `libnotification-area-applet.so` and registered the panel as a StatusNotifier
  host; a transient item produced both `StatusNotifierItemRegistered` and
  `StatusNotifierItemUnregistered`. A real item's icon rendering/click
  behavior was not exercised. This GTK4 panel applet is separate from the
  notification daemon's unported GtkUIManager applet.

The in-process applet scanner accepts `.nexaris-panel-applet` metadata, while
these four panel applets previously installed `.nexaris-panel-applet` files.
Their Meson output names now match the scanner, allowing the default
notification-area object to load and publish the watcher service.

### wncklet Wayland backend — resolved via xfw-lite (2026-12-03)

`WNCKLET_HAVE_WAYLAND` is **enabled**. Since no GTK4-capable
`libxfce4windowing` exists (and upstream xfw speaks Xfce-private
protocols wayfire does not implement), an in-tree shim
`applets/wncklet/xfw-lite/` provides the xfw API surface the applets
use, backed by `zwlr_foreign-toplevel-management-unstable-v1`
(protocol XML vendored in `applets/wncklet/protocol/`, bindings
generated with wayland-scanner at build time). Known limitations of
the shim:

- **Real workspaces via wayfire IPC** — the shim includes a minimal
  JSON parser + IPC client (`$WAYFIRE_SOCKET` or
  `$XDG_RUNTIME_DIR/wayfire-<display>-.socket`, 4-byte LE length +
  JSON). Workspace groups map to wayfire workspace-sets
  (`window-rules/list-wsets`); each group's vwidth×vheight grid
  becomes XfwWorkspace cells. `xfw_workspace_activate` calls
  `vswitch/set-workspace {x,y,output-id}`; `wset-workspace-changed`
  and layout events drive a debounced refresh; per-window workspace
  coords come from `view-workspace-changed` events plus
  `window-rules/list-views` matching (app-id+title → wayfire view
  id). `xfw_window_move_to_workspace` uses `vswitch/send-view`;
  pinned/above/below use `wm-actions/set-sticky` /
  `set-always-on-top` / `set-always-on-bottom`; show-desktop uses
  `wm-actions/toggle_showdesktop` (toggle semantics — state is
  tracked optimistically). Requires the `ipc`, `ipc-rules`, and
  `vswitch` wayfire plugins (enabled in the shipped wayfire.ini).
  Without IPC, a single-dummy-workspace fallback is used.
- **No skip-tasklist/pager/urgent/shaded state** —
  wlr-foreign-toplevel only reports maximized/minimized/activated/
  fullscreen; those `is_*` predicates return FALSE and the
  corresponding setters are no-ops. Pinned/above/below ARE
  supported via IPC. Consequence: desk-helper windows (e.g. the
  caja desktop) appear in the task list.
- **No real capabilities** — all windows report the full capability
  set; unsupported ops (start_move/start_resize) return
  `G_IO_ERROR_NOT_SUPPORTED`.
- **activate()** passes serial 0 / the bound wl_seat; **set_rectangle**
  uses the panel's own wl_surface via `xfw_window_set_button_geometry`.
- **show-desktop** works via `wm-actions/toggle_showdesktop` IPC —
  the Show Desktop applet toggles wayfire's showdesktop mode.
- Window icons come from `.desktop` files via `app_id`; `get_icon()`
  renders the `GIcon` through a GtkImage snapshot (real icons, not
  fallback) — verified path compiles; themed fallback is
  `application-x-executable`/`unknown`.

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

## X11→Wayland hardening pass — caja + Nexaristerminal

Goal: make both apps compile and run correctly on a Wayland-only GTK4
build (no `GDK_WINDOWING_X11`, no X11 headers/libs), while keeping the
X11 paths intact for dual-backend systems.

### Nexaristerminal

- Unguarded `#include <gdk/x11/gdkx.h>` / `<X11/Xlib.h>` /
  `<X11/Xatom.h>` in `terminal.c` and `terminal-screen.c` are now
  `#ifdef GDK_WINDOWING_X11`.
- `get_initial_workspace()` (`_NET_CURRENT_DESKTOP` X11 property read)
  is fully `#ifdef`'d — returns -1 on non-X11.
- All other X11 uses were already `#ifdef` + `GDK_IS_X11_DISPLAY`
  guarded; `terminal_util_x11_clear_demands_attention()` prototype in
  `terminal-util.h` is now guarded too.
- `meson.build`: `dependency('x11')` is now `required: false` and only
  added to `term_deps` when found — Wayland-only GTK4 installs can
  configure.
- Builds clean (`builddir_gtk4`); runs under Wayland (cage smoke test,
  only the known benign `gtk_widget_compute_bounds` critical).

### caja

- **Every** remaining X11 symbol use is now inside
  `#ifdef GDK_WINDOWING_X11` (verified mechanically — 0 unguarded uses
  outside the guard). Previously most sites were only guarded by the
  runtime `GDK_IS_X11_DISPLAY()` check, which does not compile when
  GTK4 lacks the X11 backend (`GDK_IS_X11_DISPLAY` lives in
  `gdk/x11/gdkx11display.h`).
- Unconditional `<gdk/x11/gdkx.h>` / `<X11/...>` includes guarded in:
  `caja-main.c`, `caja-spatial-window.c`, `caja-application.c`,
  `caja-desktop-window.c`, `caja-window-manage-views.c`,
  `fm-directory-view.c`, `fm-desktop-icon-view.c`,
  `fm-desktop-wayland-bg-dialog.c`, `caja-icon-container.c`,
  `caja-mime-actions.c`, `caja-autorun.c` (`X11/XKBlib.h`),
  `caja-file-operations.c`, `caja-program-choosing.c`.
  Includes were moved after `gtk/gtk.h` where needed so
  `GDK_WINDOWING_X11` is defined at the guard point.
- **XF86 keysyms → `GDK_KEY_*`**: the (currently unused)
  `extra_window_keybindings`/`extra_navigation_window_keybindings`
  tables used `XF86XK_*` from `<X11/XF86keysym.h>`; replaced with the
  identical-valued `GDK_KEY_*` keysyms from `gdkkeysyms.h`
  (`GDK_KEY_Back`, `GDK_KEY_AddFavorite`, `GDK_KEY_ZoomIn`, ...).
  Works on both backends; `HAVE_X11_XF86KEYSYM_H` check removed from
  `configure.ac`.
- **`eel_gdk_parse_geometry()` no longer uses `XParseGeometry()`**:
  new portable `parse_geometry_string()` implements the same
  `[=][<w>[x<h>][{+-}x[{+-}y]]]` grammar and returns the same
  `EelGdkGeometryFlags` bits; `<X11/Xutil.h>` dependency dropped from
  `eel/` entirely.
- **Screen geometry** already had monitor-based Wayland branches
  (`gdk_monitor_get_geometry`/`gdk_monitor_get_workarea`); the X11
  `WidthOfScreen/HeightOfScreen(gdk_x11_screen_get_xscreen(...))`
  branches in `fm-desktop-icon-view.c` and `caja-icon-container.c`
  are now `#ifdef`'d so the monitor path is the only code compiled on
  Wayland-only builds.
- **`caja-desktop-window.c`**: Wayland layer-shell path
  (`gtk_layer_init_for_window`, background layer, "desktop" namespace)
  already existed; now the whole X11 side (`_NET_WM_WINDOW_TYPE_DESKTOP`,
  `CAJA_DESKTOP_WINDOW_ID` root property, `XClassHint`,
  `XDeleteProperty`, `set_wmspec_desktop_hint`, `set_desktop_window_id`,
  the X11-only `draw` snapshot and its `g_assert(GDK_IS_X11_DISPLAY)`)
  is `#ifdef GDK_WINDOWING_X11`.
  `HAVE_WAYLAND` checks were tightened to
  `defined(HAVE_WAYLAND) && defined(GDK_WINDOWING_WAYLAND)` because
  `GDK_IS_WAYLAND_DISPLAY` requires the GTK4 Wayland backend, not just
  wayland-client + gtk4-layer-shell.
- **`caja-application.c` desktop-manager selection**: replaced the
  GTK3-era `gtk_selection_owner_set_for_display()` +
  `gdk_x11_atom_to_xatom_for_display()` calls (both stubs/removed in
  GTK4) with direct Xlib: `gtk_widget_realize()` the invisible widget,
  `XSetSelectionOwner()` with `gdk_x11_get_xatom_by_name_for_display()`
  and `gdk_x11_get_server_time()`. The ownership pre-check uses
  `XGetSelectionOwner()` directly. Wayland path unchanged.
- **`caja-autorun.c` `is_shift_pressed()`**: `XkbGetState()` path
  `#ifdef`'d; returns FALSE on Wayland (no equivalent without
  libei/portal — media-key autorun is X11-only for now).
  (Superseded by a later pass — see "Caja — X11 removal completed"
  below, which ports it to `gdk_device_get_modifier_state()`.)
- **`caja-mime-actions.c`**: XID lookup for the packagekit
  `InstallMimeTypes` call is `#ifdef`'d (xid stays 0 off X11).
- **`configure.ac`**: `x11` removed from required `CORE_MODULES`;
  `PKG_CHECK_MODULES([X11], [x11], [], [...])` makes it optional.
  Note: `configure` could not be regenerated here (pre-existing
  gtk-doc.m4 stub issue in `autoreconf -fi`); generated files were
  restored. The Makefile.am build is unaffected.
- **`Nexarissubmodules/libegg`** already guards its X11 startup
  notification/XSMP code with `GDK_WINDOWING_X11`; `HAVE_X11` is never
  defined in this build so the guards behave correctly. Untouched.

### Verified

- `make -j4` full caja build: clean (only pre-existing deprecation
  warnings). `./src/caja --version` and `--check` pass.
- Wayland runtime smoke test: `cage` + `GDK_BACKEND=wayland` —
  `caja /tmp` constructs its window and stays alive ~18s with only the
  known stubbed-drawing GTK-CRITICAL noise; no X11 errors, no crashes.
  `Nexaristerminal` likewise runs under Wayland.
- Remaining X11-only functionality with no Wayland equivalent (all
  `#ifdef`'d, inert on Wayland): `_NET_*` EWMH hints, desktop-manager
  selection ownership, XSMP session management, Xkb media-key state,
  `WINDOWID` env var, `gtk_widget_add_events(GDK_PROPERTY_CHANGE_MASK)`.

## X11-support removal pass — panel, session-manager, settings-daemon, desktop

Goal: components build and run on a GTK4 **without** the X11 backend
(`GDK_WINDOWING_X11` undefined, no X11 headers/libs). Verified with a
shadow-header harness (`/tmp/nox11*` stub `gdkconfig.h`/`gdkx.h`/`X11/*`)
that makes any unguarded X11 include or symbol a compile error.

### Nexarispanel (meson)

- `meson.build` auto-detects the GTK4 backend: `enable-x11` /
  `enable-wayland` now default to whether `GDK_WINDOWING_X11` /
  `GDK_WINDOWING_WAYLAND` are compiled into GTK4 (compile check), so a
  Wayland-only GTK4 disables X11 code even if libX11 is installed.
- `HAVE_X11` gates `xstuff.c`, `panel-xutils.c` (already guarded) plus
  fixes in `showdesktop.c`, `wncklet.c`, `window-list.c` where guards
  had been broken by earlier edits.
- `builddir_wlonly` (`-Denable-x11=disabled -Denable-wayland=enabled`):
  all 119 sources pass the no-X11 harness; ninja build clean; installed
  and runtime-verified in the headless wayfire session below.

### Nexarissession-manager (meson + autotools configure.ac)

- `meson.build`: `x11_dep`, `xext_dep`, `xau_dep`, `xtrans_dep`,
  `xtst_dep`, `xrender_dep` all `required: false`; `have_x11` now
  requires **both** libX11 and a GTK4 X11 backend (same compile check
  as panel). `tools/Nexarissession-check-accelerated*` (GLX/X11-only)
  only build when `have_x11`.
- `configure.ac`: same GTK4-X11-backend check drives
  `AM_CONDITIONAL(GTK4_X11)`; X11 libs (`X11_LIBS`, `XINPUT_LIBS`,
  `XKB.h` header check) only probed when the backend exists;
  `--enable-keyboard-xkb` forced off without it.
- Source guards (`GDK_WINDOWING_X11`): `gsm-manager.c`, `gsm-util.c`
  (`gsm_util_session_is_wayland`), `msm-gnome.c` (smproxy X11-only),
  `gsm-inhibit-dialog.c` (XRender path), `gs-idle-monitor.c` (XSync/
  XTest idle monitoring; Wayland ext-idle-notify path already existed),
  `mdm.c` (Xauth), `test-inhibit.c`.
- **XSMP/ICE/SM kept**: `gsm-xsmp-client/server` implement the X11
  session-management protocol (libSM/libICE) which `gsm-manager`
  depends on structurally; they contain no GTK/Xlib display code and
  still compile without X11 headers. `sm`/`ice` remain required meson
  deps — they are protocol libs, not display deps.
- Harness: 33 files checked, only the two (now `have_x11`-gated)
  accelerated-check tools reference X11. Normal `builddir_installer`
  rebuild clean.

### Nexarissettings-daemon (autotools)

- `configure.ac`: new GTK4-X11-backend check → `GTK4_X11` conditional.
  `X11_LIBS`/`XINPUT_LIBS`/`XKB.h` probe only run when the GTK4 X11
  backend exists (previously `AC_PATH_XTRA` + unconditional `-lX11`
  made X11 mandatory).
- `plugins/Makefile.am`: X11-only plugins moved behind `GTK4_X11` —
  disabled on Wayland-only GTK4: `a11y-keyboard`, `clipboard`,
  `keybindings`, `keyboard`, `mouse`, `xrandr`, `xrdb`, `xsettings`
  (XKB layouts, XRandR, Xresources, XSETTINGS, XInput pointer/keyboard
  control have no Wayland equivalent in msd today).
- Kept plugins made backend-clean: `media-keys` (whole keygrab/event
  thread/`acme_handle_event`/`init_kbd`/`update_kbd_cb` X11 blocks now
  `GDK_WINDOWING_X11`-guarded; media keys simply don't grab on
  Wayland), `common/msd-keygrab.[ch]` (Xlib/XEvent API decls guarded;
  `Key`/`key_uses_keycode`/`grab_key_unsafe` remain portable),
  `common/msd-input-helper.[ch]` (XInput touchpad probe stubbed to
  FALSE off X11), `background`, `mpris`, `dummy`, `typing-break`
  (vestigial `gdkx.h`/`Xatom.h` includes guarded).
- **Verified both ways**: normal configure+make clean (X11 present,
  `GTK4_X11=yes`, all plugins build); and a VPATH no-X11 build
  (`CFLAGS=-I<shadow gdkconfig.h>` simulating Wayland-only GTK4,
  `INCLUDES=-I/tmp/nox11` for stub X11 headers) — `GTK4_X11=no`, the
  8 X11 plugins dropped from `SUBDIRS`, everything else compiles and
  links with **zero** X11 references.

### Nexarisdesktop (meson)

- `x11_dep` made `required: false` in root and `libNexaris-desktop`
  meson.builds; XRandR/NexarisRR code was already stubbed in
  `Nexarisgtk4-stubs.c`. `builddir_wlcheck` builds all 134 targets clean.

### Inherently-X11 exceptions (documented, not ported)

- **marco**: raw-X11 frame layer by design; Wayfire is the Wayland WM.
- **libwnck-gtk4**: X11 window-tracking library (wncklet uses it only
  on X11; the Wayland backend uses the in-tree xfw-lite shim instead of
  `libxfce4windowing`).
- **libNexariskbd-gtk4**: XKB keyboard-layout library (`X11/XKBlib.h`,
  `XKBgeom`); keyboard layout on Wayland is the compositor's job.
  Only consumer was the now-disabled `keyboard` msd plugin.
- **XSMP session management** in Nexarissession-manager (see above).

### Verified

- Nexarispanel `builddir_wlonly` ninja build clean; installed.
- Nexarissession-manager `builddir_installer` rebuild clean; installed.
- Nexarissettings-daemon in-tree configure+make clean (X11 path) and
  VPATH no-X11 build clean (Wayland-only path); installed.
- `./test-wayland-session.sh` headless wayfire session: Nexarissession,
  Nexarispanel (layer-shell surfaces), caja all spawn and run ~2 min,
  clean shutdown; only pre-existing noise (a11y.Bus activation,
  systemd1, wayfire layer-shell exclusive-zone warnings).

## Caja — headless cage Wayland smoke test + warning cleanup (this pass)

Ran `caja /tmp` under `cage` on the wlroots headless backend
(`WLR_BACKENDS=headless WLR_RENDERER=pixman dbus-run-session -- cage --
caja /tmp`): the window constructs, stays alive for the full 40s
timeout, and **no longer crashes or emits the previous criticals**.
Verified gone vs. the earlier runs:

- `gtk_snapshot_append_cairo: bounds != NULL` failures (were ~33/run,
  from `caja-icon-container`, `eel-canvas`, `eel-labeled-image`,
  `eel-editable-label`, `eel-background-box`, `caja-desktop-window` —
  fixed by the earlier icon-container input/snapshot pass).
- `g_simple_action_set_state: state_type != NULL` (was 11/run —
  resolved by the stateful-action fix in `caja-ui-manager-gtk4.c`).
- `gtk_widget_get_next_sibling: GTK_IS_WIDGET` popover-menu crash path.
- `gtk_widget_unparent` non-widget SIGSEGV.
- `Gtk-ERROR` from `gtk_builder_new_from_resource` on
  `caja-file-management-properties.ui` / `caja-bookmarks-window.ui`:
  GTK3-only `border-width` properties and a `CairoSurface` list-store
  column aborted the builder; all removed/typed as `gpointer`.

Fixes this pass (commit 2df1e51):

- `gtk_drop_target_async_new()` takes ownership of the passed
  `GdkContentFormats` (transfer full) — removed the double
  `gdk_content_formats_unref()` in `caja-dnd.c`, `caja-icon-dnd.c`,
  `caja-information-panel.c`; added a `gdk_content_formats_ref()` on
  the shared cached formats in `caja-tree-view-drag-dest.c`.
- `caja-sidebar-title.c`: `gtk_style_context_get()` style-property
  queries return NULL under GTK4 — guarded all `*c` dereferences;
  title font now read from `gtk_widget_get_pango_context()` instead of
  the removed `GTK_STYLE_PROPERTY_FONT` query.

Remaining log noise (~96 lines per 40s run, all non-fatal dead
signal/property connects — functionality loss, not crashes):

- GTK3 signal names that don't exist in GTK4 and therefore never
  connect: `connect-proxy` on every `GtkActionGroup` (~30/run),
  `button-press-event`/`button-release-event`/`drag-data-get`/
  `drag-begin` on `GtkToggleButton`/`GtkBox`, `style_set`,
  `event_after`, `focus-in-event`, `popup-menu`/`button_press_event`
  on `CajaNotebook`, `delete_event` on `CajaNavigationWindow`,
  `root`/`unroot`/`changed`/`transitioned` on `NexarisBG`/views.
- Removed widget properties: `is_important` on `CajaNavigationAction`/
  `CajaZoomAction`, `active` on `GtkSpinner`, `screen` on
  `CajaNavigationWindow`, `image` on `GtkToggleButton`,
  `stock-size` on `GtkCellRendererPixbuf`, `surface` cell attribute.
- ~5 floating-object-finalized warnings and a handful of
  `validate_and_install_class_property` READABLE-without-getter
  warnings on custom classes.
- Icon/sidebar `surface` cell-renderer attributes need a real
  `GIcon`/`GdkPaintable` port; `GtkMenuToolButton`/ui-manager menu-item
  proxies remain stubbed.

## Caja — widget *_event signal port via compat event-controller shims (this pass)

Finished wiring the remaining dead GTK3 `*_event`/`-event` signal connects
through a new compat layer in `caja-gtk4-compat.h`. The header gained
`caja_compat_connect_*` helpers that install the matching GTK4
`GtkEventController*`/`GtkGesture*` and synthesize the compat
`GdkEvent*` structs the legacy handlers expect:

- button press/release -> `GtkGestureClick` (button 0 = all buttons,
  `n_press` carries the click count)
- key press/release -> `GtkEventControllerKey` (`key-pressed`/
  `key-released`, gboolean return honoured)
- motion/enter/leave -> `GtkEventControllerMotion`
- scroll -> `GtkEventControllerScroll` (BOTH_AXES)
- focus in/out -> `GtkEventControllerFocus` (enter/leave)
- delete_event -> `GtkWindow::close-request` via an adapter thunk that
  preserves the (widget, GdkEventAny{GDK_DELETE}, data) signature
- popup-menu -> `GtkEventControllerKey` matching `GDK_KEY_Menu` and
  Shift+F10 (GTK3 ::popup-menu semantics)
- root/unroot -> `notify::root` property notify
- draw -> `snapshot` + `gtk_snapshot_append_cairo` (cairo_t returned
  by append_cairo is drawn into and destroyed by the caller)
- `key_press_capture` variant sets `GTK_PHASE_CAPTURE` for
  event_after-style post-processing that must see consumed keys
- accessor shims `gdk_event_get_event_type`/`_get_position`/
  `_get_modifier_state`/`_get_time`/`gdk_key_event_get_keyval` read the
  compat event structs (safe because no real GdkEvent objects are ever
  produced — `gtk_get_current_event()` is stubbed)
- `gtk_menu_popup_at_pointer` compat no longer calls real
  `gdk_event_get_position()` on compat events; positions are already
  widget-relative

Call sites converted (all previously dead connects):

- `caja-icon-container` interactive-search popup (delete/key/button/
  scroll on the GtkWindow popup). The GTK3 modal-grab forwarding of
  outside presses has no GTK4 equivalent: presses on the popup now only
  hide it, and `button_press_event()` on the container itself hides a
  visible search popup — reproducing click-outside dismiss+select.
  `GtkEntry` "populate-popup" connect removed (signal and popup are
  both gone in GTK4); the disable/enable popdown callback chain was
  deleted with it.
- `fm-list-view` tree_view: motion/enter/leave/button press+release/
  key press/focus in/popup-menu. Double-click activation now keys off
  `event->n_press >= 2` (compat maps GDK_2BUTTON_PRESS onto
  GDK_BUTTON_PRESS, so the old type check matched every press).
  Drag-start path still goes through the stubbed
  `gtk_drag_begin_with_coordinates` (DnD gap, unchanged).
- `fm-icon-view` icon_container focus_in; `fm-properties-window`
  name_field focus_out + the three cairo "draw" canvases (pie chart /
  used / free legends) now paint via the draw->snapshot bridge.
- `fm-directory-view`/`fm-tree-view` root/unroot -> notify::root
  dispatchers.
- `caja-bookmarks-window` list button/key, window delete_event,
  name/uri focus_out, window key_press (Ctrl+W close accelerator).
- `caja-places-sidebar` bookmarks tree: popup-menu, button-press,
  motion, button-release, key-press (all dash variants).
- `caja-emblem-sidebar` emblem event_box button-press + enter/leave
  notify (prelight pixbuf swap works again).
- `caja-navigation-window-pane` notebook button-press/popup-menu,
  location-entry focus-in; `caja-navigation-window` sidebar
  size_allocate -> notify::width; `caja-navigation-action` and
  `caja-window-menus` toolbar proxy middle-click press/release.
- `caja-application` window delete_event -> close-request
  (`caja_window_close()` still does the real teardown);
  `caja-property-browser`, `caja-progress-info`,
  `caja-file-management-properties`, `caja-mime-actions`,
  `caja-autorun` (combo Enter=OK), `caja-spatial-window`
  location-button press, `caja-pathbar` button press/release,
  `caja-location-bar` label press + style_set -> direct call +
  notify::scale-factor, `caja-location-entry` event_after ->
  capture-phase key controller, `caja-zoom-control` style_set ->
  notify::scale-factor, `test/test.c` delete_event.

Verified: full `make` clean, `make check` passes under `Nexarisenv.sh`
(check-eel/check-caja), `src/caja /tmp` runs the full 20s smoke window
on the host Wayland session with no crash and no new invalid-signal
warnings — remaining log noise is the known GtkUIManager/GtkAction
compat layer and the DnD signal gap (drag-data-get/-received/-begin/
-drop connects still dead by design).

Known limitations of this pass:

- GtkGestureClick "pressed"/"released" are void signals, so legacy
  gboolean returns from button handlers are dropped (the gesture still
  consumes the event). Key/motion/scroll/focus returns ARE honoured.
- GtkTreeView's own GTK4 event controllers also see the same events;
  ordering vs. the compat bubble-phase controllers is GTK4's, not
  GTK3's user-handler-first order. Keys the treeview handles natively
  (arrows, Return) may shadow the legacy handlers — native behaviour
  is close but not identical (e.g. Shift+Return alternate-activate).
- `gtk_drag_check_threshold`/`gtk_drag_begin*` remain stubs, so
  press-drag-move in list/icon views does not start a drag yet.
- `gdk_window_set_cursor` hand-cursor hover in list view is a no-op.

### Icon attributes + drag sources pass (2026-11-30, commits 8fc473f, ccb8b69, 982862c)

- **`"surface"` cell-renderer attribute fixed everywhere.** GTK4's
  deprecated `GtkCellRendererPixbuf` has no `surface` property — only
  `texture` (GdkTexture), `pixbuf`, `gicon`, `icon-name`. A
  `g_value_register_transform_func` (cairo-surface → GdkTexture) was
  added to `caja-gtk4-compat.h` and registered once in
  `caja_application_class_init`; all `gtk_tree_view_column_set_attributes`
  / `gtk_cell_layout_set_attributes` call sites (bookmarks sidebar +
  window, history sidebar, places sidebar, autorun combo, open-with
  dialog, fm-list-view, fm-tree-view) now use `"texture"`. Models keep
  storing `CAIRO_GOBJECT_TYPE_SURFACE` columns unchanged. The
  `pixbuf_cell_data_func` hidden-file alpha path converts the final
  surface to a `GdkPixbuf` and sets `"pixbuf"` directly.
  Verified: zero `surface`-attribute warnings at runtime.
- **fm-list-view row drags work.** `gtk_tree_view_enable_model_drag_source`
  (real GTK4 signature — the compat header's GTK3-signature macro is
  `#undef`'d in this file) + `egg_tree_multi_drag_add_drag_support()`
  install a `GtkDragSource` that drags the whole selection via the
  model's `EggTreeMultiDragSource` iface (which already returns a
  `GdkContentProvider`). The dead manual
  `gtk_drag_check_threshold`/`gtk_drag_begin_with_coordinates`/
  `drag_data_get`/`drag_begin` path was removed.
- **caja-property-browser property drags work.** The removed
  `drag_begin`/`drag_data_get`/`drag_end` widget vfuncs were replaced:
  `element_clicked_callback` now computes the payload
  (`property/keyword` string, `application/x-color` 4×uint16 array, or
  the image-file URI — NUL-terminated for string payloads) and starts
  the drag with `gdk_drag_begin()` + `gdk_content_provider_new_for_bytes`.
  The drag icon uses `gtk_drag_icon_set_from_paintable` (pixbuf →
  GdkTexture); `GdkDrag::dnd-finished` replaces `drag_end` and still
  hides the browser unless `keep_around`.
- **ATK cleanup**: deleted the `#if 0`'d custom AtkObject/AtkAction/
  AtkValue implementation in `caja-zoom-control.c` (~230 lines); the
  remaining `atk_object_set_name` sites already go through the
  GtkAccessible shims in `caja-gtk4-compat.h` (verified the shim calls
  `gtk_accessible_update_property` correctly — no format string needed).
- **Noise reduction**: `GtkActionGroup` compat class now registers
  `connect-proxy`/`disconnect-proxy`/`pre-activate` signals (never
  emitted — no widget proxies in the GTK4 menu layer) so the ~30
  invalid-signal criticals per run are gone. Runtime critical count
  dropped ~55 → 19, all remaining are known dead-signal/property noise.

Verified: `make -j` clean, `make check` passes (check-eel/check-caja),
`caja /tmp` 20s run stable on host Wayland.

The places-sidebar drop destination is now implemented with GTK4
`GtkDropTargetAsync` and asynchronous payload reads in
`caja-places-sidebar.c`; the current source builds and `make check`
passes. Interactive drag/drop remains unverified.

**Still stubbed in caja**: XDS direct-save,
`_NET_WORKAREA`/`gtk_widget_style_get` metrics, `GtkMenuToolButton`
ui-manager proxies, remaining dead `*_event` connects on a few widgets
(button_release/canvas leftovers), icon-view rubber-band selection
edge cases.

## Workspace audit fixes (2026-12-03)

Full audit + rebuild pass (`install.sh --keep-going`, all projects
build and install clean; headless wayfire session ~75 s, zero
CRITICAL/ERROR):

- **`install.sh` now covers all 12 components**: added
  `libNexariskbd-gtk4` (autotools, builds via `./autogen.sh && make`)
  and `Nexariscontrol-center-master` (meson, last in dependency
  order) with a `meson_options` mapping matching the verified
  `builddir_gtk4` config (`-Daccountsservice=disabled
  -Dlibappindicator=disabled -Dwayland=disabled`). Previously a
  fresh `./install.sh` could not reproduce the staged
  control-center or the GTK4 libNexariskbd in `stage/`.
- **Nexariscontrol-center has Meson tests**: `display-head` and
  `display-layout` (2/2 pass) — earlier notes saying it had none
  were wrong.
- **Nexarispanel warning cleanup**: fixed the last 10
  `-Wmaybe-uninitialized` warnings (GCC 16). One was a real bug —
  `xstuff_zoom_aniNexaris()` used `toplevel` uninitialized whenever
  `opt_rect` was passed (`gtk_native_get_surface` on a garbage
  pointer). The rest were defensive initializations in
  `button-widget.c`, `panel-widget.c`, `panel-ditem-editor.c`, and
  `panel-toplevel.c`. Panel now builds with **zero warnings**.
- **Nexarisdesktop warning cleanup**: wrapped the two
  `gtk_style_context_get_color` calls in
  `Nexarisdesktop-utils.c` in `G_GNUC_IGNORE_DEPRECATIONS` (no
  non-deprecated GTK4 equivalent for arbitrary style color lookup)
  and fixed const-discard/unused-variable warnings in
  `Nexarisdesktop-item.c`. Now builds with **zero warnings**.

## Caja desktop window + wallpaper on Wayland (2026-12-03, this pass)

The desktop layer surface now renders correctly under wayfire. Major
fixes, all verified live in the nested session (wayfire IPC
`window-rules/list-views` shows `desktop | background | 1280x720`):

- **Link order**: `$(WAYLAND_LIBS)` moved to the *front* of caja's
  `LDADD` so `libgtk4-layer-shell.so.0` precedes wayland-client/gtk in
  `DT_NEEDED` (layer-shell must interpose before GTK binds the display).
- **`caja-desktop-window.c`**: real gtk4-layer-shell init (BACKGROUND
  layer, namespace "desktop", 4-edge anchors, keyboard on-demand) plus
  a ported wayfire-IPC workarea client (`window-rules/list-outputs`)
  driving negative `gtk_layer_set_margin` for panel exclusive zones.
  Invalid `"monitors-changed"` display signal replaced by `items-changed`
  on the monitors `GListModel`.
- **Transfer-none bug (root cause of monitor-list corruption)**:
  `gdk_display_get_monitors()` is transfer-none; several files were
  unref'ing the display's own GListStore, producing thousands of
  `g_list_model_get_n_items: assertion 'G_IS_LIST_MODEL'` criticals
  inside GTK internals. Fixed ownership in `eel-background.c`,
  `eel-gtk-extensions.c`, `caja-bookmark.c`, `fm-list-model.c`,
  `fm-tree-model.c`, `fm-desktop-icon-view.c`,
  `fm-desktop-wayland-bg-dialog.c`, `caja-desktop-window.c`.
- **`NexarisBGCrossfade` is a real GObject** in `Nexarisgtk4-stubs.c` with a
  `finished` signal (never emitted — `Nexaris_bg_crossfade_is_started`
  returns FALSE so callers draw immediately); fixes "signal 'finished'
  is invalid" criticals and lets wallpaper paint while `background-fade`
  is enabled.
- **Guarded signal connects**: `caja-gtk4-compat.h` now routes all
  `g_signal_connect*` variants through a `g_signal_lookup` guard — GTK3
  DnD/selection signals (`drag_*`, `selection_*`) that don't exist on
  GTK4 widgets are skipped with a one-time warning instead of critical
  spam. ~20 dead connects silenced at once.
- **GtkStatusbar is not a GtkBox in GTK4**: `caja-spatial-window.c`
  packed the location button *inside* the statusbar (valid in GTK3 where
  GtkStatusbar subclassed GtkBox). Now wrapped in a real hbox
  (`gtk_box_prepend` for correct order).
- **`GtkAction` shim**: added ignored `is-important` property (canonical
  name; construct arg `is_important` canonicalizes to it) — fixes a
  SIGSEGV in `g_param_spec_boolean` during menu setup.
- **`caja-notebook.c`**: GtkSpinner has no `active`/`running` property
  in GTK4 — visibility is now the running-state proxy.
- **`fm-desktop-icon-view.c`**: `gtk_scrolled_window_*` calls retargeted
  to `FMDirectoryView->scrolled_window` (the view is a plain GtkWidget
  in GTK4, not a GtkScrolledWindow).
- **`caja-places-sidebar.c`**: dropped nonexistent `stock-size` property
  on GtkCellRendererPixbuf.

Result: caja runs with **0 GLib/Gtk criticals** under
`G_DEBUG=fatal-criticals`; wallpaper renders (verified via temporary
draw-path instrumentation: `eel_background_draw` paints the 1280x720
desktop surface from `blue_ridge.png`, `draw_background=1`). Wayfire has
no screencopy protocol so pixel verification isn't possible headless.

**Remaining known gaps**: GtkUIManager menus are stubs (actions exist,
menus/toolbars don't render); DnD signals are connected-skipped (drag &
drop non-functional); "floating object finalized" refcount warnings
(~11/run); per-directory backgrounds use the same draw path but aren't
runtime-verified.

## Caja menu/UI-manager + warning cleanup follow-up (2026-12-03, this pass)

Verified the GtkUIManager compat layer actually works at runtime —
`build_menubar` produces a populated GtkPopoverMenuBar (4 top-level
menus) and `build_toolbar` a 13-item toolbar; `/MenuBar` resolves and
attaches to the window grid.

- **`caja_ui_prepare_merge_ui`/`caja_ui_unmerge_ui` implemented**
  (were stubs): now create a real `GtkActionGroup` + merge id via the
  compat GtkUIManager, so per-view menu contributions (Open With,
  Scripts, Templates, extension actions in fm-directory-view) populate
  their placeholders. Correct refcounting: prepare holds creation ref,
  insert_action_group holds manager ref, unmerge drops both.
- **Theme CSS ported to GTK4**: `caja.css` `-gtk-gradient` (GTK3-only,
  no GTK4 equivalent) replaced with flat rgba background; `text-shadow`
  `alpha()` → `rgba()`. All theme parser warnings gone.
- **Floating-object refcount fix**: `caja_compat_image_set_from_surface`
  unref'd a floating GtkWidget — now `g_object_ref_sink`s first
  (was aborting under fatal-warnings in caja-pathbar).
- Compat dead-signal skip demoted `g_warning` → `g_debug` (expected
  noise, was tripping fatal-warnings).

Result: caja runs with **0 criticals and 0 warnings** under
`G_DEBUG=fatal-warnings` (25s+ soak), apart from the environmental
a11y-bus spawn failure. Remaining known gaps: DnD still stubbed
(GtkDragSource/DropController port pending), extension-menu actions
(`caja_action_from_menu_item`) still return NULL.

## Caja accelerators + list-view selection runtime fixes (2026-12-03, this pass)

Runtime-tested with wayfire's `zwlr_virtual_pointer_manager_v1` /
`zwp_virtual_keyboard_manager_v1` (custom `/tmp/vpin/vpinject` injector —
absolute pointer motion/buttons + xkb keymap via memfd). This exposed
and fixed several real bugs:

- **Dead accelerators reworked**: `gtk_window_add_accel_group` used to
  snapshot `manager->groups` once at window setup — before any action
  group was merged — leaving every accelerator dead. Now each window
  gets a `GtkShortcutController` bound to a per-window `GListStore`
  (`gtk_shortcut_controller_new_for_model`) that
  `ui_manager_refresh_shortcuts()` rebuilds on every group/action/accel
  mutation (insert/remove group, add/remove action, add_action_with_accel,
  set_accel_path, remove_ui). Weak pointers handle window-before-manager
  teardown.
- **`GtkShortcut` has no `activate` signal** — shortcuts now use
  `gtk_callback_action_new()` wrapping `gtk_action_activate()`.
  `gtk_shortcut_new()` takes ownership of trigger AND action (an extra
  `g_object_unref(trigger)` caused a heap-corruption SIGSEGV in
  `gtk_shortcut_dispose` on window close).
- **`add_action_with_accel` ordering bug**: accel was stored after
  `add_action()` had already refreshed shortcuts — added a second
  refresh.
- **Merge-ui double-free**: `gtk_action_group_finalize` /
  `gtk_action_finalize` freed `proxies`/`radio_group` lists without
  clearing (radio_group is shared across group members) → heap
  corruption on `caja_ui_unmerge_ui`. Lists now cleared/nulled;
  add_actions/add_radio_actions NULL-tolerant; `unmerge_ui` no longer
  unrefs a group the manager already freed.
- **Signal param type fixes**: `path-event` (caja-pathbar) and
  `button_press` (caja-icon-container) declared `GDK_TYPE_EVENT` but
  emit stack `GdkEventButton` stand-ins → SIGSEGV on click. Changed to
  `G_TYPE_POINTER`, matching sibling signals.
- **List-view selection rewritten for GTK4 native handling**
  (fm-list-view.c): the GTK3 manual `gtk_tree_selection_*` block in
  `button_press_callback` ran on top of GtkTreeView's own controllers —
  ctrl+click produced erratic counts (n=3 after two clicks) and
  deselect was broken. Removed all manual selection mutation; kept
  bookkeeping (row_selected_on_button_down, drag coords, expander,
  popup). `did_not_drag` collapse-to-row now restricted to unmodified
  clicks so it can't fight native Ctrl/Shift handling. Button-1
  double-click activation removed (native `row-activated` covers it —
  was double-firing); middle/right double-clicks stay manual.

Verified live: Ctrl+W closes window, Ctrl+A/Ctrl+I fire view actions,
plain/ctrl/shift-click selection all correct (n=1→2→1 toggle, range
select, collapse-on-reclick). Note: per-directory `caja-default-view`
GVfs metadata returned NULL in testing — `default-folder-viewer`
gsettings is the reliable way to force list view.

## Caja GtkTreeView css-node assertion workaround (2026-12-03, this pass)

Typing a printable key while a `GtkTreeView` had focus produced
`Gtk-CRITICAL: gtk_css_node_insert_after: assertion
'previous_sibling == NULL || previous_sibling->parent == parent' failed`
(backtrace: `gtk_widget_reposition_after` ←
`gtk_tree_view_ensure_interactive_directory` ←
`gtk_tree_view_forward_controller_key_pressed`). This is an **upstream
GTK 4.24 bug** (same backtrace as transmission#4574): column header
buttons are widget children of the tree view, but GTK deliberately
reparents their CSS nodes under the internal `header` CSS node
(`gtk_tree_view_update_button_position`). When interactive search (or a
cell editor via `gtk_tree_view_put`) later calls
`gtk_widget_set_parent()` on the tree view, the redundant CSS insert
after the last widget child's CSS node asserts because the column
button's CSS parent is `header_node`, not the tree view node. GTK's own
explicit `gtk_css_node_insert_after(..., header_node)` already placed
the popover/editor CSS node correctly, so the failure is cosmetic — but
it is a critical on every typeahead search and every cell-edit start.

Workaround in `caja-gtk4-compat.h`:
`caja_compat_tree_view_avoid_css_assert()` parents a hidden,
non-focusable `GtkBox` to the tree view **before any columns are
added**. Column buttons are prepended (`gtk_widget_insert_after
(..., NULL)`), so the dummy stays the last widget child and its CSS node
remains a direct child of the tree view's CSS node — the assertion now
passes. Applied at all 9 `gtk_tree_view_new*` sites (fm-list-view,
fm-tree-view, column-chooser, mime-application-chooser,
open-with-dialog, query-editor, bookmarks/history/places sidebars).

Verified live via vpinject: click + 'a' typeahead and F2-style cell
editing produce **0 criticals** (previously the css_node assertion on
every trigger). Side effect: the redundant CSS insert now succeeds and
moves the popover/editor CSS node to just after the dummy (first CSS
child) — no visual overlap with header buttons or rows, so paint order
is unaffected.

## Caja clipboard copy/cut/paste fix (2026-12-03, this pass)

Full copy/cut/paste verified end-to-end in the nested wayfire session
via the virtual-input injector (`/tmp/vpin/vpinject`, evdev keycodes:
a=30 c=46 v=47 w=17 x=45, ctrl = `mod 4`).

Bugs fixed (commit 6fdb9b5):

- **Double-unref of union content providers** —
  `gdk_content_provider_new_union()` takes ownership of its provider
  array; four call sites (fm-directory-view, fm-tree-view,
  caja-clipboard-monitor, caja-dnd) unref'd each element anyway, so
  `gdk_clipboard_set_content` received a provider failing
  `GDK_IS_CONTENT_PROVIDER` -> NULL. Ctrl+C fired but copied nothing.
- **Ctrl+V eaten by view key handlers** — fm-list-view and
  caja-icon-container swallowed Control+V (and all modified keys fell
  into typeahead). Removed the eat-cases; added a modifier guard so
  shortcuts reach the window-level GtkShortcutController.
- **Nested-main-loop clipboard read deadlock** — the sync-read helpers
  pumped `g_main_loop_run(NULL)` on the default context (contended by a
  "gmain" worker thread -> futex stall), and the finished callback then
  drained the `GdkPipeInputStream` with a *blocking*
  `g_input_stream_read()` whose cond wait can only be satisfied while
  the context keeps iterating — self-deadlock. Both helpers now use a
  private `GMainContext` pushed as thread-default plus chained
  `g_input_stream_read_async()` calls.
- **Paste-time crashes** — empty clipboard lines produced empty URIs ->
  `g_file_new_for_uri("")` -> NULL basename -> `g_utf8_validate(NULL)`
  SIGSEGV in `custom_basename_to_string`; skip empty lines/items and
  NULL-guard the basename.
- **Progress-dialog UAF** — `caja_compat_box_reorder_child()` called
  `gtk_widget_unparent()` without holding a ref, finalizing freshly
  packed progress widgets and leaving `ProgressWidgetData` dangling ->
  SIGSEGV in `update_data()`. Hold a temp ref across the move; also
  disconnect `info` signal handlers in `progress_widget_data_free`.

Verified: Ctrl+A selects all, Ctrl+C publishes
`x-special/Nexariscopied-files` + `text/uri-list` with correct file://
URIs, Ctrl+V duplicates into the same dir (auto " (copy)"), and
Ctrl+X/Ctrl+V *moves* files between two browser windows (GDK_ACTION_MOVE,
clipboard cleared afterwards). **0 criticals** across the session.

Note: keycodes for vpinject are **evdev codes** (a=30, c=46, v=47,
w=17, x=45) — earlier notes claiming ASCII-ish values (97/99/118)
were wrong; verify with a key-logging GTK4 app before assuming.

## Caja — X11 removal completed (2026-12-03, this pass)

Follow-up to the audit: the earlier `#undef GDK_WINDOWING_X11` sweep
was inconsistent (undef placed after the `gdk/x11/gdkx.h` include
guards in half the files, and libegg still compiled its XSMP backend).

- **Uniform undef placement**: every caja TU now drops
  `GDK_WINDOWING_X11` before any X11 include block —
  `caja-gtk4-compat.h` for files that include it (moved above the
  include guards in `caja-application.c`, `caja-main.c`,
  `caja-spatial-window.c`, `caja-window-manage-views.c`,
  `fm-directory-view.c`), explicit `#undef` after the gtk/gdk
  includes in `eel-background.c`, `caja-autorun.c`,
  `caja-file-operations.c`, `caja-icon-container.c`,
  `caja-mime-actions.c`, `caja-program-choosing.c`. No caja TU
  includes `gdk/x11/gdkx.h` or `<X11/...>` anymore.
- **libegg XSMP backend removed**: `eggsmclient-xsmp.c` dropped from
  `EGG_SMCLIENT_FILES` and `-DEGG_SM_CLIENT_BACKEND_XSMP` from
  `libegg_la_CFLAGS` (autotools + meson.build);
  `PKG_CHECK_MODULES(LIBEGG, ice sm gtk4)` -> `gtk4` only in
  configure.ac. `egg_sm_client_get()` now falls back to the dummy
  client (XSMP session save/restore is X11-only anyway). Added the
  same `#undef` to `eggdesktopfile.c` so its startup-notification
  `gdk_x11_*` calls compile out.
- **`is_shift_pressed()` ported**: the X11-only `XkbGetState` path
  (which the undef reduced to `return FALSE`) is replaced by
  `gdk_device_get_modifier_state()` on the default seat's pointer —
  works on Wayland and X11 alike.
- Regenerated `configure`/`Makefile.in`s (`autoconf`,
  `automake-1.18`, `config.status --recheck` with the original
  PKG_CONFIG_PATH + `local-pkgconfig` so `-lNexaris-desktop-2` resolves
  to `stage/usr/lib64`).

Verified: full `make` clean; `src/.libs/caja` has **zero** undefined
`gdk_x11_*`/`Ice*`/`Smc*`/`X*` symbols and no `libSM`/`libICE` NEEDED
entries (libX11/libxcb remain only as transitive deps of libgtk-4
itself). `make check` passes check-eel + check-caja (needs
`LD_LIBRARY_PATH=stage/usr/lib64` — the staged lib isn't on the
default linker path; pre-existing env quirk). `caja --check` self-tests
run clean headless aside from the known no-display icon-theme
critical.

At the time of this audit, the no-op DnD/binding-set stubs in
`caja-gtk4-compat.h` included a dead places-sidebar drop target and empty
`GdkContentFormats` on tree-view drag sources. The sidebar destination was
later implemented with `GtkDropTargetAsync` (see above); ~10 GTK4 TODOs in
`caja-icon-dnd.c` (including XDS) and other interaction gaps remain.

## Workspace audit fixes (2026-12-04, this pass)

Full-workspace audit follow-up. Fixes applied and verified:

- **marco-master removed from the build**: the source tree was deleted
  from the working tree (400 files) while `install.sh` still listed it,
  so a plain `./install.sh` failed with "Project directory not found".
  `marco-master` is removed from `install.sh`'s `projects` list and
  `meson_options()`, and the tree deletion is committed. The project
  targets Wayfire-only anyway (X11/XWayland being dropped); the staged
  `stage/usr/bin/marco` + `libmarco-private` binaries remain but can no
  longer be rebuilt. AGENTS.md updated accordingly.
- **install.sh dependency list corrected**: `gtk-layer-shell-devel`
  (GTK3) -> `gtk4-layer-shell-devel`, `vte291-devel` ->
  `vte291-gtk4-devel` — both are real Fedora packages and what the GTK4
  builds actually need. Nexarispanel's forced `-Denable-x11=enabled` is
  now `-Denable-x11=auto` so Wayland-only configurations are possible.
- **Nexarispanel meson layer-shell dep fixed**: `meson.build` required
  BOTH `gtk4-layer-shell-0` and `gtk-layer-shell-0` .pc files, silently
  disabling Wayland on systems without the GTK3 variant. Now prefers
  `gtk4-layer-shell-0` and only falls back to `gtk-layer-shell-0` when
  the GTK4 one is missing. Verified: `builddir_installer`
  reconfigured with `-Denable-x11=auto` and compiles clean.
- **caja aux dialogs fixed** (previously only the main `caja` binary
  was verified):
  - `data/caja-file-management-properties.ui` and
    `data/caja-bookmarks-window.ui` converted from GTK3 GtkBuilder
    syntax (~250 + ~34 offending properties: `window-position`,
    `type-hint`, `internal-child`, `<packing>`, `use-underline`,
    `draw-indicator`, `<attributes>`, `shadow-type`,
    `layout-style`, `tab-fill`, button `image` props, etc.) and
    `gtk+` requirement bumped to 4.0. Both parse and resolve under
    GTK4.
  - **`gtk_main()`/`gtk_main_quit()` were silently no-ops**:
    `caja-gtk4-compat.h` defined a working GMainLoop-backed
    implementation early in the file, then re-defined `gtk_main()` as
    `((void) 0)` and `gtk_main_quit` as a no-op ~2000 lines later —
    the later definitions won, so every `gtk_main()` caller returned
    instantly. Removed the shadowing block; the real implementation
    now applies. (Nexariscc-gtk4-compat.h already had it right — its stub
    is unused, not a redefinition.)
  - `caja-connect-server-dialog-main.c` never called `gtk_init()` —
    the SIGSEGV in `gtk_css_value_initial_compute` on first widget
    creation. Added `gtk_init()` and replaced the dead `"destroy"`
    signal connect with a `g_object_weak_ref` notify (GTK4 windows
    finalize on `gtk_window_destroy`/`close-request`, verified
    empirically).
  - `caja-file-management-properties-main.c` now calls
    `caja_compat_register_surface_texture_transform()` — the autorun
    combo boxes' `"texture"` cell-renderer attributes need the
    cairo-surface -> GdkTexture transform that only `caja-application`
    used to register, causing ~80 GLib-GObject-CRITICALs per dialog
    open.
  - Verified: `caja-connect-server` and
    `caja-file-management-properties` (src/.libs and staged
    `stage/usr/bin/`) map their dialogs and stay running with **zero
    criticals/warnings** besides the transient-parent note; `make`
    clean, `make check` PASS (check-eel + check-caja).
- **test-wayland-session.sh**: preferred the stale `stage/usr/local`
  tree over `stage/usr` for wayfire.ini — reordered to
  `stage/usr` -> `stage/usr/local` -> `builddir_gtk4`.
- **wayfire.ini**: removed the stale "swaybg placeholder background"
  comment (msd's GTK4 background manager is ported and autostarts).
  **Correction to an earlier claim in this document**: `[command]`
  `binding_*` keys are NOT dead in wayfire 0.10.1 — runtime logs show
  `command/binding_<id>` is a demanded option alongside
  `always_binding_`/`release_binding_`/`repeatable_binding_` (the
  unset modes log harmless "neither specified nor has a default
  value" errors regardless of which mode is used). `binding_*` is the
  correct normal-mode prefix — `always_binding_*` would fire shortcuts
  even on the lock screen. Kept `binding_*`; updated all generated
  copies (`builddir*/wayfire/wayfire.ini`, both staged copies).
- **startmewayland executable bit**: staged
  `stage/usr/bin/startmewayland` and `stage/usr/local/bin/` copy were
  mode 0644 — `Nexariswayland.desktop`'s `TryExec` would fail. chmod +x
  applied to staged copies and all `builddir*/wayfire/` generated
  files.
- **Repo hygiene**: `local-pkgconfig/` added to `.gitignore`;
  deleted stray `vk.xml`/`vk_try` (duplicate virtual-keyboard
  protocol XML) and `firebase-debug.log`; removed empty root
  `builddir/`; deleted 34 `.la`/`.a` libtool artifacts that
  `make install` drops into `stage/usr/lib/Nexarissettings-daemon/`.
  (~150 `*.src.rpm` remain at root — gitignored, needed for
  local-tools rebuilds.)

Still open: the ~10 GTK4 TODOs in `caja-icon-dnd.c`, the no-op
DnD/binding-set stubs in `caja-gtk4-compat.h`, uncommitted
Nexariscontrol-center changes, and the stale `stage/usr/local` duplicate
tree (now last-resort only).

## Workspace audit (2026-12-04, second pass)

Full re-audit of all 11 `install.sh` components: git trees clean,
`meson compile` no-op-clean on all 8 Meson projects, in-tree autotools
`make` clean for caja + libNexariskbd. Findings and fixes:

- **Stale `stage/usr/lib64/pkgconfig/Nexarisdesktop-2.0.pc` (real bug,
  fixed)**: the staged .pc had `prefix=/usr` (left over from an
  earlier `/usr`-prefix install), so `pkg-config --cflags
  Nexarisdesktop-2.0` emitted `-I/usr/include/Nexarisdesktop-2.0`, which
  does not exist. This broke the supported `./install.sh` autotools
  path for **Nexarissettings-daemon-master** (`main.c` fatal error:
  `libNexaris-desktop/Nexarisgsettings.h: No such file or directory`) and
  would break any fresh autotools consumer of staged libs. Fixed by
  `meson install -C Nexarisdesktop-master/builddir_installer`, which
  regenerated the .pc with `prefix=$PWD/stage/usr`. Verified: msd's
  `./autogen.sh && make && make install` now completes clean via
  `install.sh --only Nexarissettings-daemon-master`.
- **Stale staged binaries refreshed**: `stage/usr` predated the latest
  builds for Nexarispanel, Nexarissession-manager, Nexariscontrol-center,
  Nexarissettings-daemon, and libNexariskbdui. Reinstalled all five from
  their build dirs; every staged binary/lib now postdates its build
  output. Notably the previously staged msd binary predated the
  Nov 29–30 Wayland port changes — the running session would not have
  had them.
- **msd `builddir/` is a broken ad-hoc autotools dir**: reconfigured
  Dec 3 but never rebuilt; `make` there fails on the .pc issue above
  even with `Nexarisenv.sh` sourced. Not used by `install.sh` (which
  builds in-tree); safe to delete.
- **msd is now deprecation-clean**: the wlrandr rollback-confirmation
  dialog's deprecated GTK4 dialog calls (`gtk_message_dialog_new`,
  `gtk_dialog_add_button`, `gtk_dialog_set_default_response`,
  `gtk_dialog_get_content_area`, `gtk_dialog_response`) are wrapped in
  `G_GNUC_BEGIN/END_IGNORE_DEPRECATIONS` (matching the libNexarisweather
  precedent) and the no-op `gtk_widget_show` on the countdown label was
  removed; the dead `delayed_toggle_bg_draw` in xsettings was deleted.
  `make` rebuilds `libwlrandr` and `libxsettings` with zero warnings,
  matching panel and Nexarisdesktop.
- **Doc staleness**: the "uncommitted Nexariscontrol-center changes" open
  item is resolved — Nexariscc repo is clean at `51ba655` (4 commits ahead
  of upstream `origin/master`, 3 behind; the GTK4 work is local-only,
  unpushed). libwnck-gtk4 and Nexarismenus are each 1 commit ahead,
  also unpushed.
- **Tracked build artifacts**: `libNexariskbd-gtk4` has ~86 compiled
  `.o`/`.libs`/`.deps` files committed to git (autotools in-tree
  outputs). They get dirtied by any local `make`; consider
  `git rm -r --cached` + gitignore, or leave as-is knowingly.
- **Still present (known)**: `stage/usr/local` duplicate tree,
  stale `stage/usr/bin/marco` + `bin/Nexariswm` + `libmarco-private.pc`
  (component removed, cannot rebuild), `.root-owned` builddir
  leftovers in libNexarisweather/libwnck/Nexarisdesktop, ~10 GTK4 TODOs in
  `caja-icon-dnd.c` (XDS direct-save, drag-icon, drop-finish paths),
  no-op DnD/binding-set/`GtkStatusIcon` stubs in
  `caja-gtk4-compat.h` (tray icon will not appear), `Nexarisrr` RandR
  unported, libNexarisweather per-locale `Locations.<lang>.xml` not
  generated, Nexaristerminal known regressions (geometry hints, window
  move restore, icon-from-file).

Not re-verified this pass: runtime Wayfire session boot and `meson
test` suites (display-dependent; last verified states are recorded
above).

## GTK3 dependency removal pass (2026-12-04, this pass)

Removed the remaining GTK3 build/runtime dependencies across the
workspace; nothing in `stage/` links `libgtk-3` anymore (verified via
`readelf -d` NEEDED scan of every staged binary and library).

- **libNexarisweather-gtk4**: `Nexarisweather.pc` / `Nexarisweather-uninstalled.pc`
  `Requires:` changed `gtk+-3.0` -> `gtk4` (the library already built
  against gtk4; the .pc was stale). Reinstalled; staged .pc now correct.
- **Nexarisdesktop-master**: `configure.ac` `GTK_REQUIRED` 3.22.0 -> 4.0.0
  (it was already checking `gtk4`).
- **Nexarissubmodules (caja + Nexaristerminal subproject)**: stale GTK3
  `configure.ac`/`meson.build` metadata (`gtk+-3.0`, `GTK_REQUIRED
  3.22.0`) updated to gtk4. These files are not used by the parent
  builds (caja is autotools-only and feeds `LIBEGG_CFLAGS=gtk4`;
  Nexaristerminal uses the meson subproject, whose meson.build was
  already gtk4).
- **Nexariscontrol-center-master**: the autotools build was the last
  GTK3 build system left (`gtk+-3.0`, `libcanberra-gtk3`,
  `libmarco-private` — marco is gone, so it could not build anyway).
  Removed `configure.ac`, `autogen.sh`, all `Makefile.am`, `git.mk`,
  `gla11y.mk`, `makepot`, `its/`; meson is now the only build system.
  CI workflows already guard autotools with `if [ -f autogen.sh ]`.
- **AppIndicator (GTK3-only) removed**: dropped the `libappindicator`
  meson option and `appindicator3-0.1`/`ayatana-appindicator3-0.1`
  deps from Nexariscontrol-center (only used by unbuilt typing-break),
  excised the appindicator code from `typing-break/drwright.c`,
  removed the dead `--enable-appindicator`/`ayatana-appindicator3`
  check from Nexarissettings-daemon's `configure.ac` (no source used
  `HAVE_APP_INDICATOR`), and dropped
  `libayatana-appindicator-gtk3-devel` + `libNexariskbd-devel` (system
  GTK3 libNexariskbdui) from `install.sh`'s dnf package list. The staged
  GTK4 `libNexariskbdui` from `libNexariskbd-gtk4` is used instead.
- **Kept intentionally**: `gtk-3.0` *data paths* for theme/bookmark
  compatibility (`~/.config/gtk-3.0/bookmarks`, theme `gtk-3.0/` dirs
  in Nexaristheme-info), the `GTK_ENGINE_DIR` define (GTK2/GTK3 theme
  engine detection in the appearance capplet), and the
  `*-gtk4-compat.h` shims (they *are* the GTK4 port, not a GTK3 dep).
  typing-break/font-viewer and the unwired capplet dirs remain
  unported GTK3-era source but are not built by meson.
- **Verified**: `./install.sh --prefix=$PWD/stage/usr --only
  libNexarisweather-gtk4 --only Nexariscontrol-center-master` builds clean
  (m-c-c required wiping `builddir_installer` — its cached
  `cmd_line.txt` still had the removed `libappindicator` option).

## Test-session log noise fixes (2026-12-04, this pass)

- **wayfire.ini `[command]`**: every `command_*` key is seen by all four
  command-plugin binding compounds (regular/repeatable/always/release);
  missing `always_binding_*`/`release_binding_*`/`repeatable_binding_*`
  siblings produced 15 `compound-option` errors at startup. Added empty
  sibling keys for each command — verified they parse cleanly and emit
  no bindings. Errors gone in the nested test session.
- **Nexarispanel wayland-backend**: the panel requested a layer-shell
  exclusive zone while anchored to two edges ({top,left} corner state)
  and the autohide input window used `exclusive_zone = -1` on a
  two-edge surface. wayfire only supports exclusive zones on
  single-edge surfaces and logged an error per surface. The panel now
  only requests a zone when exactly one edge is anchored (0 otherwise),
  and the autohide window requests 0 — matching what wayfire already
  effectively did. Errors gone.
- **test-wayland-session.sh**: the private `dbus-run-session` bus has
  no systemd --user, so dbus activation of `org.a11y.Bus` failed with
  "Permission denied". The script now launches
  `at-spi-bus-launcher` explicitly (distro-tolerant path lookup)
  before wayfire; the a11y bus comes up cleanly.
- **Remaining benign noise** (not fixable in-tree): `org.freedesktop.
  systemd1` activation retries (the session service file is a
  `Exec=/bin/false` stub; the real session bus has systemd --user),
  `/usr/share/wayfire/metadata` WW (vendored wayfire's compiled-in
  default dir; `WAYFIRE_PLUGIN_XML_PATH` still works), gvfs
  fusermount, xkbcomp warnings, adaptive-sync/xwayland notices.

## Nexarisapplets-master — GTK4 applets, in-process modules (2026-12-06, this pass)

All 14 `Nexarisapplets-master` applets build under GTK4 via a new
Meson build (`Nexarisapplets-master/meson.build` + per-applet
`meson.build`) into `Nexarisapplets-master/builddir_gtk4` /
`builddir_installer`:

- **In-process is the primary target**: GTK4 has no GtkPlug/GtkSocket,
  so `libNexaris-panel-applet` refuses out-of-process applets unconditionally
  (`Nexarispanel-applet-factory_main_internal` returns 1) and the panel
  manager filters `InProcess=false` applets off Wayland entirely.
  Each applet therefore also builds a `shared_library`
  (`lib<name>-applet.so`, `-DENABLE_IN_PROCESS`) installed to
  `libdir/Nexarispanel/`, and its `.Nexarispanel-applet` file gets
  `InProcess=true` + `Location=<the .so>`. The libexec executables are
  still built (harmless; the OOP path is a GTK4 stub) for parity with
  the autotools build.
- **Registration verified**: `_Nexaris_panel_applet_shlib_factory` is
  exported by all 14 `.so`s (checked with `nm -D`) and a ctypes
  `dlopen` + factory call returns 0 for spot-checked modules.
  `Nexaris_panel_applet_get_applet_widget` resolves through the module's
  DT_NEEDED dep on libNexaris-panel-applet-4, same as GTK3 in-process
  applets.
- **Applet files land in `share/Nexarispanel/applets/` as
  `*.Nexarispanel-applet`** (no `.desktop` suffix — the panel only scans
  that exact suffix; a `.desktop` suffix makes the applet invisible).
- **Built + install-tested** (`meson install` into `stage/usr`):
  accessx-status, battstat, charpick, command, cpufreq, drivemount,
  geyes, invest-applet, Nexarisweather, multiload, netspeed, stickynotes,
  timerapplet, trashapplet — `.so` module, `.Nexarispanel-applet` file,
  D-Bus service file, and gsettings schema each.
- **Compat layer** (`gtk4-compat/`): `Nexarisapplets-gtk4-compat.h` is
  force-included and supplies the GTK3 API surface the applets use —
  `GtkUIManager`/`GtkAction` (real impl in
  `Nexarisapplets-ui-manager-gtk4.c`, backed by GtkPopover menus via
  `Nexarisapplets-menu-compat.c`/`Nexarisapplets-panel-menu.c`), widget
  `*_event` signal bridges (`Nexarisapplets_compat_connect_*`),
  `size_allocate`/`gtk_widget_get_allocated_size`/preferred-size
  shims, icon-theme surface/pixbuf helpers, `delete-event` →
  `close-request`, selection/clipboard stubs.
- **`gtk_widget_override_{background_color,color,font}` are real**
  (per-widget `GtkCssProvider` + unique class), so stickynotes keeps
  its note colors/fonts; `gtk_font_button_*` maps onto
  `GtkFontDialogButton` (the `.ui` files already use it).
- **Notable source ports**: trashapplet (DnD → `GtkDropTarget`,
  `size_allocate` → GTK4 signature, event vfuncs → compat connects),
  drivemount (DriveList → GtkGrid subclass, container hooks → explicit
  relayout), charpick (GtkIconFactory/stock removal), geyes
  (builder signal connects), cpufreq (class vfuncs → compat connects,
  `Nexaris_PIXMAPSDIR`), multiload/netspeed (builder signal connects,
  libgtop include/lib fixups), Nexarisweather (location browser rebuilt
  on the new `NexarisWeatherLocation` tree API, ATK relations →
  `GtkAccessible` relations), stickynotes + battstat + accessx-status
  (`delete-event` → `close-request`, X11/XKB code kept X11-gated).
- **Runtime-tested in a live nested Wayland session (2026-12-06)**: all
  14 applets were added to the panel layout via dconf and loaded
  in-process. This exposed a real bug: GCC 16 -O3 miscompiled
  `Nexarisapplets_panel_setup_menu_from_resource()` — `g_strndup()` was
  called with an uninitialized length (the `g_bytes_get_data()` out-param
  was read before being written), aborting the whole panel on the first
  menu-using applet. Fixed by splitting the call into
  `g_bytes_get_size()` + `g_bytes_get_data(bytes, NULL)`; after rebuild
  all applets load with no crash. Remaining log noise is cosmetic GTK4
  port warnings (size_allocate, monitor-added on Wayland).
- **Known degradations (documented, compile-clean)**: window
  move/resize client-side drags are no-ops (`gtk_window_begin_*_drag`
  stubs), `gtk_label_set_angle` no-op,
  `gtk_image_set_from_animation` shows the static first frame,
  accessx-status XKB event filter is stubbed (X11-only applet anyway).

## Session update — panel action protocol + force-quit on Wayland (2026-12-06)

The last two documented Wayland gaps in Nexarispanel are now implemented:

- **`_Nexaris_PANEL_ACTION` replacement**: `panel-action-protocol.c` was
  rewritten for GTK4. The X11 ClientMessage/atom machinery is gone
  (`gdk_window_add_filter`/`GdkXEvent` do not exist); instead the panel
  registers `org.nexaris.Panel.Actions1` at `/org/nexaris/Panel/Actions` on
  the session bus (the same `GDBusConnection` that owns
  `org.nexaris.Panel`, exposed via new `panel_shell_get_dbus_connection()`).
  Methods `MainMenu`, `RunDialog`, `KillDialog` map to the GTK4 menu
  popup helpers (`panel_menu_bar_popup_menu`,
  `panel_menu_button_popup_menu`, `panel_run_dialog_present`,
  `panel_force_quit`); the standalone-menu fallback uses
  `panel_menu_popup_at_widget` with orientation-aware gravities.
  `panel_action_protocol_init()` is now called unconditionally in
  `main.c`.
- **Force quit**: `panel-force-quit-stub.c` deleted;
  `panel-force-quit.c` lists toplevels (title/app-id/pid/minimized)
  from the Wayfire IPC socket (`window-rules/list-views`, `pid` field
  available since wayfire 0.8.1) using a minimal synchronous IPC client
  + json-glib, and kills the selected window with SIGTERM → SIGKILL
  after 4 s. Non-Wayland displays get an error dialog.
  `panel-action-button.c` now calls `panel_force_quit()` on all
  backends; the "only available on X11" path is removed.
- **Build**: `panel-action-protocol.c`, `panel-force-quit.c` and their
  headers moved out of the `have_x11` source block;
  `json-glib-1.0` added as an optional dep (local-rpms include/lib
  workaround, same as invest-applet). `install.sh --only
  Nexarispanel-master` builds and installs cleanly.
- **GCC 16.2.1 miscompile found**: at `-O3` the 47-byte request literal
  was synthesized into `.rodata.cst16` movdqa constants with a byte
  inserted (`list-vieews`). Worked around by building the request with
  `g_strdup_printf`; worth reporting upstream if reproducible.
- Verified: `Nexarispanel` binary contains the D-Bus object path,
  introspection XML, `WAYFIRE_SOCKET` handling and the correct
  `window-rules/list-views` method string.

## Workspace-wide GTK4 port pass (2026-12-06)

Goal: port **every** component in the workspace to GTK4, not just the
core shell. `install.sh` now lists all buildable components; each was
verified with `./install.sh --prefix=$PWD/stage/usr --only <name>`
against the staged prefix.

### Verified this pass

| Component | Result | Notes |
|-----------|--------|-------|
| Nexarispolkit | ✅ GTK4, zero warnings, installed | New `Nexarispolkit-gtk4-compat.h` (copy of the Nexariscc shim) + `Nexarispolkit-compat.c` (GtkIconPaintable→GdkPixbuf rasterizer). AppIndicator disabled (`-Dappindicator=no` default) — libayatana-appindicator is GTK3-only. Tray icon uses the shared `nexaris-libs/nexaris-sni` StatusNotifierItem (libdbusmenu-glib for menus); the GTK3 AppIndicator option/code was removed. `gdk/gdkx.h` usage dropped; `gtk_window_present()` used unconditionally. |
| libNexarismixer | ✅ builds+installs | No GTK dependency at all (GLib mixer lib, alsa/pulse/oss backends) — nothing to port. |
| caja-dropbox | ✅ GTK4, installed | GTK comes transitively via `libcaja-extension` (now `gtk4`). Ported `gtk_icon_theme_get_default`→`get_for_display`, `append_search_path`→`add_search_path`, `get/set_search_path` signature changes. Needed `ltmain.sh` copied from workspace root for autoreconf. |
| Nexarisuser-share | ✅ GTK4, installed | Autotools: `gtk+-3.0`/`gdk-x11-3.0`→`gtk4`, `libcanberra-gtk3`→`libcanberra`, dropped `-lX11`. **X11 selection-owner singleton replaced by `flock()` on `$XDG_RUNTIME_DIR/Nexarisuser-share.lock`** (no X selection on Wayland). `GtkInfoBar`-derived `CajaShareBar` rewritten as a `GtkBox` subclass emitting its own `response` signal (GtkInfoBar is non-subclassable in GTK4). `file-share-properties.ui` ported: GtkButtonBox→GtkBox, GtkAlignment→GtkBox, `lib="gtk+" version="4.0"`. obexpush uses the shared `nexaris-libs/nexaris-sni` StatusNotifierItem; the GTK3 `GtkStatusIcon` shim was removed. The optional Bluetooth path is compiled manually with `dbusmenu-glib-0.4`; the default build leaves Bluetooth disabled (and therefore does not compile obexpush). `pygobject`-style docutils needed for build (`pip3 install --user docutils` used). |
| mozo | ✅ GTK4, installed, launches | Full Python rewrite: `GtkUIManager`→`Gtk.Popover` menus built in code, `Gtk.AccelGroup`→`Gtk.EventControllerKey`, `GtkDialog`→`GtkWindow` + `Gtk.Builder(scope_object_or_map)`, drag&drop `drag_*` signals→`Gtk.DragSource`/`Gtk.DropTarget`, `Gtk.show_uri`→`Gtk.UriLauncher`, Delete key→`Gdk.KEY_Delete`. `mozo.ui` rewritten to GTK 4.0 (GtkButtonBox→GtkBox, `image` prop→`icon-name`). `NexarisMenu-2.0` typelib enabled via Nexarismenus introspection; `GI_TYPELIB_PATH` added to `Nexarisenv.sh`. Runtime-verified under Xvfb to main-loop. |
| python-caja | ✅ C extension builds+installs | Links `libcaja-extension` (GTK4); `pygobject-3.0.pc` + headers vendored into `local-rpms/usr` (python3-gobject-devel not installed system-wide). Python **examples** still use GTK2-era API (`Gtk.HBox`, `Gtk.MessageDialog`) — they are docs-only (`share/doc/python-caja/examples`), not shipped as working extensions; port to `gi.require_version('Gtk','4.0')` still TODO. |

### Build-infra fixes this pass

- `install.sh`: added all remaining components to `projects` (dependency
  order: libNexarismixer → notification-daemon → sensors-applet →
  caja-extensions → caja-dropbox → eom → Nexarismedia →
  Nexarispower-manager → Nexarisuser-share → caja-actions → mozo →
  python-caja), plus `Nexarispolkit-master`. Meson projects without
  special options now get default prefix/buildtype options instead of
  failing.
- `ltmain.sh` copied into all autotools components that lacked it
  (autoreconf was installing it into the workspace parent dir).
- `python3-docutils` needed by caja-dropbox/caja-extensions doc builds
  (installed via pip --user).
- `pygobject-3.0.pc` + `pygobject-3.0/*.h` extracted from the Fedora
  `python3-gobject-devel` RPM into `local-rpms/usr` for python-caja.
### Still GTK3 — not yet ported

| Component | Size | Blockers / notes |
|-----------|------|------------------|
| Nexarisensors-applet | ~8.5k C | GtkTreeView/GtkTreeStore settings dialog + applet; needs full list-view port. libgtop/libupower headers already vendored in `local-rpms`. |
| eom | ~35.6k C | Uses `libpeas-gtk-1.0` (GTK3-only — plugins can't port without a GTK4 libpeas-gtk), `gtk+-unix-print-3.0` (removed in GTK4 — printing gone), GtkTreeView thumbnail browser. Largest port; plugin architecture is the hard blocker. |
| Nexarismedia | ~14.7k C | Nexarisvolume-control applet; `libcanberra-gtk3`→drop to `libcanberra`, `gdk-wayland-3.0` dep gone in GTK4, `GtkStatusIcon` usage, libNexarismixer now built. |
| Nexarispower-manager | ~22.6k C | meson `gtk+-3.0`; also has policykit agent + tray icon pieces. |
| caja-actions | ~70k C (incl. tools/docs) | largest; full GUI port pending. Application layer migrated to GTK4 — base-application.c now drives the main loop via GtkApplication/g_application_run (with GOptionContext option parsing) and compiles clean; GUI surfaces (GtkAssistant→GtkStack, GtkTreeView/GtkContainer, GtkAction/GtkUIManager) still need porting. Earlier GTK4 visibility fix (show_widget_recursive) applied. |

These components remain on GTK3 and are not part of the default GTK4 `install.sh` run. They are listed in `install.sh` only when explicitly selected via `--only` (dependency order permitting).

### GTK4 build — remaining follow-ups

| Component | Size | Blockers / notes |
|-----------|------|------------------|
| Nexariscontrol-center capplets | 8 dirs | all built capplets are GTK4-native (appearance, display, keybindings, keyboard, mouse, time-admin, about-me, default-applications, accessibility, network) and rebuild with `-Wdeprecated-declarations` emitting zero warnings (verified 2026-12-27); system-info builds clean too (gated on libgtop-2.0 + udisks2); windows excluded (X11/marco); typing-break deleted. |
| Nexarisrr (libNexaris-desktop) | small | RandR is X11-only; `wlrandr` covers Wayland — deprioritized per status notes. Part of libNexaris-desktop which builds under GTK4. |

### Blocked / needs a decision

- **Nexarisindicator-applet** — requires `ayatana-indicator3-0.4` /
  `indicator3-0.4`, both GTK3-only; there is no GTK4 indicator stack.
  The applet embeds GTK3 indicator menus into the GTK4 panel — cannot
  work. Options: keep GTK3 build alongside (dual-stack), or drop the
  component (upstream Nexaris is deprecating it anyway).
- **Nexarissystem-monitor** — C++/gtkmm-3.0; **gtkmm is not packaged for
  Fedora 45 at all** (no gtkmm-3.0 or gtkmm-4.0). Would need a full
  rewrite to plain GTK4 C or a gtkmm4 package. Blocked on packaging.
- **Nexarisnetbook** — `maximus` needs libfakekey + libwnck + XTest
  (X11-only, no Wayland equivalent for synthetic input); the
  window-picker applet needs libwnck which is X11-only in-tree.
  Blocked under the Wayland-only direction unless rewritten against
  xfw-lite + a Wayland virtual-keyboard protocol.
- **Nexarisuser-guide, Nexarisbackgrounds, Nexarisicon-theme, Nexaristhemes** —
  docs/assets only, no GTK code to port.
- **python-caja examples** — GTK2-era demo scripts (see above).

## X11→Wayland audit pass — wayfire-porting-plan.md reconciliation (2026-12-06)

Audited every remaining X11 reference against
`porting-plan/wayfire-porting-plan.md` and updated the plan to match
verified reality. Findings:

- **Nexarissession-manager**: already fully dual-pathed. Fixed a real
  bug in `gs-idle-monitor.c`: `gs_idle_monitor_init()` opened a
  Wayland connection unconditionally under `HAVE_WAYLAND`, then the
  constructor opened a *second* one on Wayland displays (leaking the
  first `wl_display`) and a pointless one on X11 displays. Backend
  init now lives solely in the constructor; also cleared
  `wl_source_id` on dispatch failure and added the missing
  `<gdk/wayland/gdkwayland.h>` include for `GDK_IS_WAYLAND_DISPLAY`
  (the file had an uncommitted edit referencing it that did not
  compile). `gsm-inhibit-dialog` window snapshots stay disabled —
  no client-side Wayland equivalent. `mdm` Xauthority auth and
  `msm-gnome` smproxy are correctly X11-gated (no Wayland meaning).
- **Nexarispanel applets**: all Wayland paths verified present —
  clock popup via layer-shell anchor reconstruction, wncklet via
  xfw-lite, showdesktop/window-menu/window-list/workspace-switcher
  via `GDK_IS_WAYLAND_DISPLAY` branches. Panel meson build already
  gates `xstuff`/`panel-xutils`/`panel-struts` behind `have_x11`.
- **Nexarissettings-daemon**: clipboard (wlr-data-control),
  background (layer-shell), wlrandr (wlr-output-management) all have
  real Wayland backends. Remaining `X11Only=true` plugins — mouse,
  keyboard, keybindings, media-keys, a11y-keyboard, xrdb, xsettings,
  xrandr — are compositor-domain on Wayland (no client protocol
  exists); they stay gated. Note: `clipboard` is still listed in
  `x11_plugins` in `plugins/Makefile.am`, so a Wayland-only GTK4
  build (no X11 backend) would drop it despite the Wayland backend —
  cosmetic since Fedora GTK4 ships the X11 backend, but worth fixing
  if Wayland-only GTK4 builds matter.
- **caja**: X11 compiled out entirely (`#undef GDK_WINDOWING_X11`);
  Wayland desktop window/background/icon-view paths in place.
- **Nexarisscreensaver**: already ported — ext-session-lock-v1 lock,
  `gs-watcher-wayland`, `gs-window-wayland`, `gs-grab-wayland`,
  `gs-fade-wayland`, `gs-manager-wayland`.
- **Nexariscontrol-center**: built capplets (appearance, display,
  keybindings, keyboard, mouse) guard X11 paths with
  `GDK_IS_X11_DISPLAY` and degrade on Wayland; display capplet hands
  off to wlrandr.
- **Still X11-only by design**: libwnck-gtk4, libNexariskbd-gtk4,
  marco remnants (frozen), XSMP/ICE protocol libs.

Open decision (documented in the plan): whether to build a
GSettings→wayfire.ini/IPC bridge for the X11Only msd plugins, or
accept compositor-owned configuration.

## msd Wayfire IPC bridge + clipboard gating fix (2026-12-06, this pass)

Resolved the open decision from the audit: built the
GSettings→Wayfire bridge for the input plugins instead of leaving
them compositor-configured.

- **`plugins/common/msd-wayfire-ipc.[ch]`** (new, in `libcommon.la`):
  finds `wayfire-*.socket` under `$XDG_RUNTIME_DIR` and speaks
  Wayfire's length-prefixed JSON IPC (`wayfire/get-config-option`,
  `wayfire/set-config-options` with a flat option map — verified
  live against a running wayfire; a `{"options":{...}}` wrapper is
  rejected). IPC sets are runtime-only, which is sufficient: msd
  reapplies everything at session start and GSettings remains the
  persistent store.
- **keyboard plugin**: `X11Only` removed. On non-X11 displays it
  pushes repeat/rate/delay (`input/kb_repeat_*`), numlock default
  state (`input/kb_numlock_default_state`), and the
  `org.nexaris.peripherals-keyboard-xkb.kbd` layout/model/options
  (`input/xkb_*`) to wayfire on start and on every GSettings change.
  XKB/numlock X11 code is now gated on `GDK_WINDOWING_X11` +
  `HAVE_X11_EXTENSIONS_XKB_H`; the plugin compiles and runs on
  Wayland-only GTK4 builds (moved to unconditional `enabled_plugins`).
- **mouse plugin**: `X11Only` removed and the plugin is now built
  without GTK4's X11 backend. Its X11 manager and locate-pointer helper
  are selected only for X11-capable builds; a separate Wayland manager
  reads the same mouse/touchpad GSettings and uses the shared mapping
  helper. On Wayland it maps
  peripherals-mouse/touchpad GSettings onto wayfire `input/*`
  options: left-handed/middle-emulation, natural scroll
  (`mouse_natural_scroll`/`natural_scroll`), accel speed
  (Nexaris 1–10 → libinput [-1,1], same formula as the X11 path),
  accel profile, tap-to-click, disable-while-typing, scroll_method
  (two-finger > edge), click_method (clickfinger when any
  finger-click emulation is on), cursor_size. Unmapped keys are
  skipped (locate-pointer, tap-button-*, touchpad-enabled,
  cursor-theme, double-click, drag/motion-threshold — no Wayfire
  equivalent).
- **clipboard gating fixed**: `plugins/Makefile.am` now builds
  clipboard when `GTK4_X11` **or** `BUILD_WAYLAND` (was X11-only
  despite the wlr-data-control backend). `msd-clipboard-manager.c`'s
  ~850 lines of X11 selection code are now fully
  `#ifdef GDK_WINDOWING_X11`-gated and `xutils.c/h` only build under
  `GTK4_X11`, so the plugin compiles on Wayland-only GTK4.
- **Still X11/compositor domain** (unchanged): keybindings,
  media-keys, a11y-keyboard, xrandr, xrdb — no client-side Wayland
  protocol exists; equivalents are wayfire.ini `[command]`/`[input]`
  config. xsettings already runs dual-pathed for XWayland clients.
- Verified: full `make` + `make install` clean (no new warnings);
  standalone test of `msd_wayfire_ipc_call`/
  `msd_wayfire_set_config_options` against a live wayfire socket
  returns ok and the option value changes.

## Workspace audit + cleanup pass (2026-12-07)

Full audit of the workspace after the GTK3/X11 tree removal:

- **`Nexariscalc-master` deleted** — was the last GTK3-only app left on
  disk (`gtk+-3.0` in configure.ac, not in `install.sh`, undocumented).
- **`Nexarisscreensaver-master` — GTK4/Wayland port, runtime smoke-tested
  on the headless Wayland session**. Meson port is functional:
  `src/meson.build` + `savers/meson.build` exist and the project
  configures and compiles cleanly. Built targets: `Nexarisscreensaver`
  daemon (`gs-manager-wayland`, `gs-grab-wayland`, `gs-fade-wayland`,
  `gs-watcher-wayland`, `gs-listener-dbus`, `gs-theme-manager`,
  `gs-prefs`, `gs-job`, `gs-monitor`), `Nexarisscreensaver-lock`
  (ext-session-lock-v1 lock client with PAM auth via `gs-auth-pwent`),
  `Nexarisscreensaver-command`, and savers `floaters`, `popsquares`,
  `slideshow`, `starfield` (+ `libgs-theme-engine`). Savers were ported
  to GTK4 snapshot drawing; `gs-theme-window` uses undecorated
  fullscreen + gtk4-layer-shell overlay. A `Nexarisscreensaver-gtk4-compat.h`
  shim (same pattern as caja/Nexariscc) is force-included. Wayland protocol
  codegen for ext-session-lock-v1/ext-idle-notify-v1 is wired up.
  `Nexarisscreensaver-preferences` + `copy-theme-dialog` are now also
  ported and compile: the savers GtkTreeView was replaced with a
  GtkListBox (same sort order/separator row), the GtkFileChooserButton
  with a GtkFileDialog-backed GtkButton (thumbnail preview dropped —
  GtkFileDialog has no preview widget), drag-and-drop with a
  GtkDropTarget/GdkFileList, `draw` signals with `snapshot`, and the
  X11 GL-visual helper path removed. The `.ui` file was updated
  (GtkListBox, plain dialog children — GtkDialog internal-child
  vbox/action_area do not exist in GTK4, stock images/use_stock
  removed). NOT built: `gs-window-wayland.c` (dead code — Wayland
  daemon uses no per-monitor windows). All X11 backend files
  (`gs-window-x11`, `gs-grab-x11`, `gs-watcher-x11`, `gs-lock-plug`,
  `Nexarisscreensaver-dialog`, `Nexarisscreensaver-gl-helper`,
  `gs-visual-gl`) have been removed from the tree. `configure.ac` remains the GTK3 autotools
  build. **Freeze fix (2026-12-08)**: a real-session freeze was
  traced to the lock path — the build linked `gs-auth-pwent`, which
  reads `/etc/shadow` via `getspnam()` and can never succeed as an
  unprivileged user (`gs_auth_priv_init()` was also never called),
  so once `ext-session-lock-v1` engaged (GNOME/mutter and wayfire
  ≥0.10's session-lock plugin both support it) the lock screen
  could never be unlocked → permanent lock → reboot. Fixed by
  building `gs-auth-pam` instead: meson detects libpam
  (`dependency('pam')` or `-lpam` fallback), defines
  `PAM_STRERROR_TWO_ARGS`, links the lock client against it, and
  installs `data/Nexarisscreensaver` to `sysconfdir/pam.d`. pam-devel
  was not installed system-wide; a local overlay was unpacked into
  `local-rpms/usr` (headers + `libpam.so` symlink + `pam.pc`) and
  `pam-devel` was added to `install.sh`'s dnf package list for
  real installs. PAM auth verified end-to-end with a test harness
  (`pam_start`/`pam_authenticate`/conversation all work; wrong
  password correctly rejected). Also fixed: the meson build
  previously installed **no data files at all** — added
  `data/meson.build` covering saver `.desktop` files
  (`datadir/applications/screensavers`), `Nexarisscreensavers.menu`
  (`sysconfdir/xdg/menus`), `.directory`, preferences `.desktop`,
  gsettings schema + `glib-compile-schemas` install script, D-Bus
  session service, `Nexarisscreensaver.pc`, man pages, pixmaps,
  cosmos slideshow images + wallpaper metadata, the autostart
  entry (`sysconfdir/xdg/autostart`), and the PAM service file.
  `sysconfdir`-relative installs use the absolute sysconfdir (NOT
  prefix-joined) so real `/usr` installs land in `/etc/xdg` and
  `/etc/pam.d`; staged builds should pass
  `-Dsysconfdir=$PREFIX/etc`. Runtime-verified on the staged
  headless wayfire session
  (2026-12): daemon answers D-Bus (`-q`/`-a`/`-d`), theme
  resolution via Nexarisscreensavers.menu works when
  `XDG_CURRENT_DESKTOP=Nexaris`, `starfield`/`popsquares`/`slideshow`
  spawn and stop cleanly across repeated activate/deactivate cycles
  (a use-after-free of `GSThemeInfo->exec` in
  `manager_select_saver_for_job` was found and fixed), `blank` saver
  added (`GS_BLANK_SAVER` pointed at a nonexistent binary), and
  `Nexarisscreensaver-preferences` loads its `.ui` cleanly (remaining
  GTK3-isms removed: `packing` blocks → hexpand/vexpand,
  `GtkButtonBox` → `GtkBox`, `border_width`/`type_hint`/
  `mnemonic-widget`/`shadow_type`/`layout_style`/`draw_indicator`
  dropped, `format-value` signal → `gtk_scale_set_format_value_func`,
  `size-allocate` hack → `GtkScrolledWindow:max-content-height`,
  snapshot connects → `gtk_drawing_area_set_draw_func`). Known
  limitations: locking requires compositor `ext-session-lock-v1`
  (wayfire ≥0.10's session-lock plugin and mutter ≥48 support it —
  verified the lock client engages and stays running; compositors
  without it degrade gracefully to an unlocked saver), saver
  visuals could not be screenshotted on the headless backend,
  `floaters` requires an image argument by design, and the staged
  PAM service file lives under the staged `etc/pam.d` so PAM auth
  in the test session reports failure until a real install puts it
  in `/etc/pam.d`. Now included in `install.sh`.
  **Menu rename fix (2026-12-15)**: `gs-theme-manager` requests
  `nexaris-screensavers.menu` but the build still installed
  `nexaris-screensavers.menu` — renamed `data/nexaris-screensavers.menu.in`
  → `nexaris-screensavers.menu.in` and updated `data/meson.build`,
  `data/Makefile.am`, and `configure.ac` (also `libnexaris-menu` →
  `libnexaris-menu` pkg-config checks).
- **`./install.sh --dry-run` verified**: all 17 projects produce sane
  meson/autotools commands in dependency order.
- **Known leftovers**: `stage/usr/bin/` still contains stale
  `marco`/`Nexariswm`/`startNexariswayland` binaries (harmless; stage is
  generated). ~4,500 file deletions from the GTK3 removal are still
  uncommitted in git.

## Caja standalone Wayland runtime smoke test (2026-12-08)

Ran the staged `caja /tmp` in a headless Cage compositor for 40 seconds
using `WLR_BACKENDS=headless` and `WLR_RENDERER=pixman`. Caja stayed alive
until the intentional timeout and emitted no Caja crash or GTK critical.
This resolves the earlier conflicting claim that Caja still dies during
view construction for this standalone window path; it does not verify
desktop icons or full file-manager interactions.

The run produced non-fatal environment warnings from the portal,
accessibility bus, and Mesa/Vulkan surface probing. Full interaction
coverage and a real DRM session remain unverified.

## Headless Wayland session recheck (2026-12-08)

Ran `./test-wayland-session.sh --headless` with a 90-second timeout. At
the 50-second process check, `wayfire`, `Nexarissession`, `Nexarispanel`,
`Nexarissettings-daemon`, and Caja were all still running. The compositor
continued until the intentional timeout; no crash or GTK critical appeared
in the sampled log. The run is a headless startup/stability check, not a
visible nested-session or hardware test.

Expected environment noise included unavailable `systemd --user`
activation, headless output-mode/adaptive-sync warnings, XKB keymap
warnings, and Mesa/Xwayland diagnostics. Staged login assets
(`Nexariswayland.desktop`, `startNexariswayland`, and `wayfire.ini`) are present;
a clean real installation and display-manager login have not been tested.

## Caja extension GTK4 progress (2026-12-08)

- Fixed `configure.ac` so sendto-related Automake conditionals are defined
  when sendto is disabled.
- Ported the `open-terminal` configuration UI to GTK4. Its module builds
  with `GTK_DISABLE_DEPRECATED`, installs under `stage/`, has no unresolved
  shared-library dependencies, and its schema is in the staged schema cache.
- `wallpaper` and `xattr-tags` needed no GTK3 API changes; both also build
  with GTK deprecations disabled and are installed under `stage/`.
- Ported image-converter's resize, rotate, error, and progress windows to
  GTK4; replaced synchronous dialog responses with button callbacks and fixed
  its GTK4 configure dependency/option check. Its module builds with
  `GTK_DISABLE_DEPRECATED`, installs under `stage/`, and has no unresolved
  dependencies (`ldd -r`); its linked GTK library is GTK4.
- `Nexarisenv.sh` includes staged Caja extension directories in
  `CAJA_EXTENSION_DIRS`. Caja startup was observed in headless Wayfire, but
  actual extension loading and menu/UI behavior are not verified.
- Still to port: share, sendto, gksu, and audio/video properties. Caja module
  loading and interactive menu behavior remain to be verified.

## Caja DnD audit + fixes (2026-12-09)

Audited the remaining "press-drag does not start a drag" claim — it is
stale. All DnD paths are already on GTK4 primitives:

- Icon view: `EelCanvas` "event" signal → `canvas_event_cb` → GTK3-style
  handlers; press-drag-move starts `caja_icon_dnd_begin_drag()` →
  `gdk_drag_begin()` with a `GdkContentProvider`. `gtk_drag_check_threshold`
  is still real GTK4 API (`gtkdragsource.h`), not a stub.
- List view: `gtk_tree_view_enable_model_drag_source` +
  `EggTreeMultiDragSource` iface (real GTK4 signature).
- Drops: `GtkDropTargetAsync` in `caja-icon-dnd.c`,
  `caja-tree-view-drag-dest.c`, places sidebar, emblem sidebar,
  information panel, location bar.
- The `gtk_drag_begin*`/`gtk_drag_source_set`/`gtk_drag_dest_set` compat
  stubs in `caja-gtk4-compat.h` have **no remaining callers** — dead
  code, harmless.

Fixes made this pass:

- `caja_icon_container_widget_to_file_operation_position()` was a
  passthrough TODO; now converts widget coords to canvas world coords
  via `eel_canvas_window_to_world()` (the GTK3 behaviour). Dropped
  text/raw files and move/copy operations now land at the actual drop
  position instead of being offset by scroll position.
- Ported the GTK3 `GtkBindingSet` Ctrl+F / Ctrl+Shift+F binding to a
  `GtkShortcutController` + `GtkKeyvalTrigger` + `GtkSignalAction`
  emitting `start_interactive_search` (added in
  `caja_icon_container_init`; dead `binding_set` var removed).
- Corrected stale comments claiming icon-container event handlers were
  "unassigned" (they are wired through the canvas "event" signal) and
  the icon-dnd "finish drop as failed" TODO (already implemented).

Verified: `make -j12` clean (pre-existing deprecation noise only),
`make check` PASS (check-eel + check-caja), `make install` refreshed
`stage/usr/bin/caja`, 45s `caja /tmp` run under headless cage — no
crash, no GTK criticals, no DnD warnings.

Remaining DnD gaps (all low-risk): XDS (XdndDirectSave) TODOs are
X11-only and unreachable on Wayland; the drag highlight frame uses a
hardcoded colour instead of the removed "dnd" style class; interactive
human drag/drop still unverified (no synthetic input in headless tests).

## Screen-lock path verification (2026-12-09)

Verified the lock chain end-to-end on the headless Wayfire session:

- `wayfire.ini` enables the `session-lock` plugin; vendored
  `libsession-lock.so` present; wayfire log shows
  `session-lock.xml` config loaded.
- `Nexarisscreensaver` daemon autostarts via
  `etc/xdg/autostart/Nexarisscreensaver.desktop` (OnlyShowIn=Nexaris;
  `XDG_CURRENT_DESKTOP=Nexaris` is set by both startNexariswayland and the
  test script).
- `Nexarisscreensaver-command --lock` returns 0 and spawns
  `libexec/Nexarisscreensaver/Nexarisscreensaver-lock`, which engages
  `ext-session-lock-v1`. `--deactivate` cleanly ends the cycle; lock
  clients exit when the compositor goes away (no orphans observed).
- Fixed stale `wayfire.ini.in` comments claiming Nexarisscreensaver was
  "not part of this build" and pointing screenshot at the vendored
  local-rpms grim; regenerated + reinstalled to `stage/usr`.

Still unverified: actual unlock (PAM password prompt needs a real
session + credentials), saver visuals on a visible output, and
`ext-session-lock-v1` on compositors other than wayfire.

## Caja extensions completed + login-path verification (2026-12-09)

Completed the remaining extension ports and verified loading at runtime:

- **share**: `share-dialog.ui` rewritten to GTK4 (GtkBox rows, async
  confirm dialog replacing `gtk_dialog_run`, CSS classes,
  `GtkEditable` API).
- **sendto**: `caja-sendto.ui` → `GtkDropDown`/`GtkBox`; upnp/pidgin/
  gajim/caja-burn/removable-devices plugins ported to GObject models +
  `GtkDropDown`. upnp and pidgin/gajim providers are disabled at build
  (gupnp/dbus-glib headers absent); emailclient/caja-burn/
  removable-devices build and install.
- **gksu**: 3 error dialogs ported; needed `NexarisLOCALEDIR` -D define.
- **audio-video-properties**: UI rewritten GtkGrid→GtkBox rows, dialogs
  → callbacks.
- All 9 extension `.so` + `.caja-extension` desktop files install under
  `stage/usr/lib/caja/extensions-2.0`; `install.sh` now builds
  `caja-extensions-master` after `caja-master` with extension dir
  `stage/usr/lib/caja/extensions-2.0`.

Runtime fix: every extension previously logged "Two different plugins
tried to register" because `CAJA_EXTENSION_DIRS` (Nexarisenv.sh) contains
the same directory as the compiled-in `CAJA_EXTENSIONDIR`, so
`caja_module_setup()` loaded every module twice. `caja-module.c` now
collects env dirs + the default into a list, dedupes, then loads each
directory once. Verified under cage: all extensions initialize, zero
registration criticals.

**Login/session path verified headless**: ran the actual DM entry point
(`stage/usr/bin/startNexariswayland`, the `Exec=` of
`share/wayland-sessions/Nexariswayland.desktop`) under
`WLR_BACKENDS=headless` + a private dbus session. It resolved the
compositor via `org.nexaris.session compositor` (default `wayfire`),
copied `wayfire.ini` to `$XDG_CONFIG_HOME/nexaris/wayfire/`, and exec'd
`wayfire -c <config>`; wayfire's `[autostart]` then ran
`Nexarissession; killall wayfire`, bringing up Nexarispanel. Killing
Nexarissession triggered `killall wayfire`, tearing down the compositor —
the exact liveness contract a display manager relies on to return to
the greeter. Only remaining untested link is a real DM (gdm/lightdm)
on real GPU/DRM hardware.

## Nexariscontrol-center time-admin capplet GTK4 port (2026-12-09)

Ported `capplets/time-admin` (previously excluded from the build) and
wired `subdir('time-admin')` into `capplets/meson.build`.

- **time-map.c** (TimezoneMap custom widget): `get_preferred_width/height`
  → `measure` vfunc; `draw` → `snapshot` vfunc via
  `gtk_snapshot_append_cairo`; `realize`/GdkWindow child removed (GTK4
  widgets have no own window); `button-press-event` → `GtkGestureClick`
  "pressed"; `gtk_widget_get_allocation` → `gtk_widget_get_width/height`;
  cursor via `gtk_widget_set_cursor` + `gdk_cursor_new_from_name`.
- **time-tool.c**: `gtk_calendar_get_date` GTK4 returns `GDateTime *`
  (was 3 out-params); `select_month`/`select_day(guint)` →
  `gtk_calendar_select_day(GDateTime *)`; seconds spin was wrongly
  treated as `GtkEntry` (spinbuttons aren't entries) — now uses
  `gtk_spin_button_*` API. `ChangeSpinBttonState` exported and now sets
  sensitivity for all manual-edit widgets (polkit auth && !NTP), fixing
  the GTK3 .ui `bind-source` bindings which were nonstandard.
- **time-zone.c**: `gtk_widget_hide_on_delete` → `set_visible(FALSE)` +
  `gtk_window_set_hide_on_close`; dialog hidden at creation (GTK4
  widgets default visible); `gtk_search_bar_connect_entry` takes
  `GtkEditable *`; `gtk_image_new_from_icon_name` GTK4 takes 1 arg.
  GtkEntryCompletion/GtkDialog/GtkMessageDialog kept — deprecated but
  still present in GTK4 and functional.
- **main.c**: added missing `main()` (capplet pattern: `capplet_init` +
  `gtk_main`); `gtk_builder_connect_signals`/`add_callback_symbols`
  removed (gone in GTK4) — signals wired manually with `g_signal_connect`;
  `.ui` `<signal>` elements removed; undefined `translate()` call
  replaced by the zone string directly; quit path uses `gtk_main_quit`.
- **time-admin.ui**: GTK4 cleanup — removed `can-focus`/`visible`/
  `receives-default`/`use-underline`/`homogeneous`/`label_xalign`/
  calendar `year`/`month`/`day` props and the titlebar placeholder;
  `version="4.0"`. GtkCalendar/GtkLockButton kept (present in GTK4).

Verified: `meson compile` clean, `meson test` 2/2 pass, installed to
`stage/usr`; 10s run under cage shows the window with no criticals
(only benign GtkImage baseline warnings from GTK 4.24 itself). The
timezone-picker dialog (map click, city search) still needs
interactive verification.

## install.sh hardening + env-script restore (2026-12-13)

`install.sh` robustness pass (no default build-order or option changes):

- **`--skip-unavailable` no longer masks build failures**: previously
  any failed build was logged "SKIPPED" and the run exited 0. It now
  skips only projects whose source dir or build system (meson.build /
  executable autogen.sh) is missing; compile/test failures still fail
  (and are recorded under `--keep-going`).
- **Preflight**: all selected projects are classified before building;
  every unavailable one is reported up front (exit 1 listing them)
  instead of aborting mid-build on the first missing dir.
- **`--list`**: prints selected projects in dependency order and exits
  before any dnf/sudo side effects (project table and `--only`
  validation moved ahead of the sudo re-exec, so `--only <bogus>`
  fails immediately instead of prompting for a password first).
- **`--jobs N`** (default `nproc`, validated positive integer): drives
  `meson compile --jobs`, `meson test --num-processes`, and autotools
  `make -j` (previously hardcoded `$(nproc)` in two places).
- **`--no-install` no longer triggers the sudo re-exec** for a `/usr`
  prefix (nothing is installed); `--dry-run`/`--list` likewise exempt.
- **Summary line** (`N built, M skipped, K failed` + skipped names) on
  completion/failure paths; deduped rename-leftover case patterns in
  `meson_options()` and a duplicated `--only` alias key; empty
  `--prefix=`/`--only=` values now rejected explicitly; sudo re-exec
  uses the resolved script path instead of `$0`.
- **`nexaris-env.sh` restored as a real file**: it was a dangling
  symlink to the deleted `nexaris-env.sh` (the `Nexarisenv.sh` the docs
  say to source never existed), which also broke
  `test-wayland-session.sh` (it sourced a nonexistent
  `nexaris--env.sh`). Content is the pre-rename `nexaris-env.sh` adapted
  (`NEXARIS_ROOT` + `Desktop_ROOT` alias, panel applets dir picked from
  whichever of `nexaris-panel`/`nexaris-panel` is staged, `local-tools/`
  paths corrected to the actual layout). `test-wayland-session.sh`
  now sources `nexaris-env.sh` and resolves `wayfire.ini` across both
  `nexaris-session-manager` and `nexaris-session-manager` spellings/staged
  trees, with an explicit error if none is found.

Verified: `bash -n` clean; `--list` (full + `--only` + legacy alias),
full `--dry-run` (20 projects, `--jobs=4` reaches meson/make), invalid
option matrix (`--jobs=0/abc/-1`, `--only=`, `--prefix=`, bogus
`--only`, unknown flag all exit 1 with clear errors), missing-dir
preflight + `--skip-unavailable` (dir temporarily hidden, restored),
real single-project build (`--no-install --only
nexaris-accessibility-master`: configures, compiles with ninja `-j`,
tests, summary, exit 0, as non-root), and `source ./nexaris-env.sh`
(PATH/PKG_CONFIG_PATH/panel-applets dir resolve against `stage/`).

## Full-tree verification + deprecation containment (2026-12-13)

Clean-copy test tree (`/tmp/kilo/test-tree`, build artifacts excluded,
`stage/` symlinked to the real staged install): full
`./install.sh --prefix=$PWD/stage/usr --keep-going` from scratch —
**20 built, 0 skipped, 0 failed**, installed RC=0.
`glib-compile-schemas --strict` passes on the staged schemas.
Headless Wayland smoke test (`./test-wayland-session.sh`): wayfire,
`nexaris-session`, `nexaris-settings-daemon`,
`nexaris-notification-daemon`, `nexaris-screensaver` (+ lock client)
and `nexaris-panel` all alive after 120 s; clean teardown on stop.

Warnings vs recreated baseline: 5,122 → 2,565 total, of which
deprecated-API 4,831 → 2,278. Eliminated/contained this pass:
`gtk_widget_get_allocation` (central shims in caja/applets/mnd compat
headers + direct fixes in eel/desktop/test), `gdk_cairo_set_source_pixbuf`
(premultiplied pixbuf→surface helpers in caja, daemon, screensaver,
libwnck, panel compat wrapper), `gdk_texture_new_for_pixbuf` and
`gtk_image_*_from_pixbuf` outside the compat projects (memory-texture
conversion in mnd themes, libwnck tasklist, kbd indicator, caja macro),
last direct `gtk_show_uri` (`GtkUriLauncher`), `g_memdup` → `g_memdup2`,
and `gtk_widget_get_style_context`/`gtk_style_context_save|restore|set_state`
(central pragma-wrapped helpers in caja/applets/mnd compat headers;
eel files intentionally do not include the caja compat header and
still warn).

Remaining deprecated families are real ports, not mechanical:
X11 accessors in settings-daemon/kbd plugins (`gdk_x11_display_get_xdisplay`,
error traps; no Wayland replacement, plugins inactive on Wayland),
`GtkTreeView`/`GtkListStore`/`GtkComboBoxText` widget families and
`GtkDialog`/`GtkMessageDialog` response APIs in caja/control-center,
`g_io_scheduler_*` in caja async operations, and a few
`gtk_style_context_add_class`/`get_color`/`gtk_render_*` eel sites.
These still compile and run; they need widget-level ports.

## Deprecation elimination waves A/B/C + combo/render ports (2026-12-14)

Continuing the containment pass by replacing APIs instead of
pragma-wrapping (the only retained pragma site is
`nexaris-desktop-utils.c` light/dark color helpers, which produce no
warnings):

- **Wave A (style context)**: all permanent
  `gtk_style_context_add/remove_class` converted to widget CSS classes;
  temporary save/add/restore sites bracketed with widget classes;
  `get_color`/`lookup_color` replaced with fixed colors; CSS providers
  moved to `load_from_string` + display/widget-scoped providers; Pango
  attributes replace per-widget `*` CSS rules in the RR labeler and
  caja sidebar title. `*_for_screen` eliminated
  (`gtk_icon_theme_get_for_display`, `gtk_settings_get_for_display`,
  `GtkWindow` placeholder for the removed `GtkInvisible`).
- **Wave B (X11 opt-in)**: settings-daemon gains `--enable-x11`
  (default off; Wayland is the default, X11 plugins compile out),
  `#undef GDK_WINDOWING_X11` in always-built daemon/kbd/libegg files,
  and the housekeeping disk-space plugin rewritten on
  `/proc/self/mounts` + `/etc/fstab` (no `g_unix_mount_*` entry APIs).
  `gdk_x11_display_get_xdisplay` and `g_unix_mount` deprecated counts
  are now zero.
- **Wave C (dialogs/io)**: housekeeping ldsm dialog ported from
  `GtkDialog` parent to `GtkWindow` + custom `response` signal;
  trash-empty worker moved from `g_io_scheduler` to `GThread` +
  `g_idle_add`, confirmation to `GtkAlertDialog`; desktop background
  dialog ported to `GtkDropDown` + `GtkColorDialogButton` +
  async `GtkFileDialog`.
- **Combo/render ports**: `nexaris-notification-properties` (position /
  monitor / theme combos → `GtkDropDown` with `GtkStringList` +
  parallel ID arrays; error dialog → `GtkAlertDialog`),
  `caja-connect-server-dialog` type combo → `GtkDropDown` (parallel
  `GArray` of method indices, filtered by supported GVfs schemes), and
  all remaining `gtk_render_layout/background/frame/focus` sites in
  caja icon canvas, eel editable label, and netspeed replaced with
  cairo/`pango_cairo_show_layout` drawing (fixed theme-matching
  colors: accent `#3584e4`, foreground `#2e3436`).

Fresh clean-copy verification (test tree recreated from the real
tree, artifacts excluded): full
`./install.sh --prefix=$PWD/stage/usr --keep-going` — **20 built,
0 skipped, 0 failed**, RC=0. Warnings: 5,122 (baseline) → 2,565
(containment) → **2,155** now; deprecated-API 4,831 → 2,278 →
**1,858**. Zero-count families include `gtk_widget_get_allocation`,
`gdk_cairo_set_source_pixbuf`, `gdk_texture_new_for_pixbuf`,
`gtk_image_*_from_pixbuf`, `gtk_show_uri`, `g_memdup`,
`gtk_widget_show/hide`, `gtk_style_context_add/remove_class`,
`get_color`/`lookup_color`, `gtk_render_*`, `gdk_x11_*` (compiled
paths), `g_unix_mount`. `glib-compile-schemas --strict` passes.
Headless Wayland smoke test: wayfire, `nexaris-session`,
`nexaris-settings-daemon`, `nexaris-notification-daemon`,
`nexaris-screensaver` (+ lock client) and `nexaris-panel` alive
after 180 s; clean teardown.

Remaining deprecated families are the large widget ports:
`GtkTreeView`/`GtkTreeModel`/`GtkListStore` core views in caja
(fm-list-view, fm-tree-view, places/bookmarks sidebars,
query-editor), synchronous `GtkDialog`/`gtk_dialog_run`/
`GtkMessageDialog` flows (fm-directory-view, caja-mime-actions,
eel-stock-dialogs), `g_io_scheduler_*` in
`caja-file-operations.c`, remaining combo sites
(fm-properties-window, caja-autorun, weather prefs), the libwnck X11
backend, and `gtk_info_bar_*`/`g_simple_async_result_*` sites.

## Code audit fixes (2026-12-15)

- Initialized Caja owner dropdown backing data, preventing owner menus
  from remaining empty.
- Corrected RGB24 Cairo-to-pixbuf conversion to use opaque alpha.
- Updated desktop background color controls to GTK4 `notify::rgba`
  property callbacks.
- Made settings-daemon fstab parsing whitespace-aware so tab-separated
  mount entries are included.
- Added quick-settings to the panel build and corrected its GTK4 GType,
  switch, scale, drop-down, D-Bus, and Meson integration.
- Verified targeted builds: `nexaris-panel-master`,
  `nexaris-master`, and `nexaris-settings-daemon-master` compile
  successfully with `--no-install --no-tests`.

## Blank-desktop session-launch fixes (2026-12-15)

- `startnexariswayland` now resolves the system `wayfire.ini` template
  relative to the script (`../share/nexaris-session-manager/`) before
  falling back to the configure-time `@pkgdatadir@`; a stale baked-in
  build-tree path previously started Wayfire with no Nexaris config
  (no session/panel at all).
- Settings-daemon autostart installed as
  `nexaris-settings-daemon.desktop` (was `nexaris-settings-daemon.desktop`),
  matching the `default-session` lookup in GSM; previously the daemon
  (desktop background) never started.
- Caja `.desktop` Exec/TryExec use bare program names instead of the
  literal unsubstituted `@bindir@/caja`; previously the desktop-icon
  component failed to launch.
- `test-wayland-session.sh`: `XDG_CURRENT_DESKTOP=Nexaris` and
  `~/.config/Nexaris/wayfire/` (were mangled `nexaris-`/`nexaris--`);
  workspaces scenario now polls for the panel (Panel phase follows
  Initialization).
- Verified: live headless session shows settings-daemon, panel and
  caja processes; `./test-wayland-session.sh --test all` passes
  (lock, workspaces, caja, terminal, control-center, gtk4-apps).

## Screensaver/lock removal (2026-12-19)

- `nexaris-screensaver-master` dropped from `install.sh`'s project list;
  GDM remains the sole greeter/login screen (no in-session lock client).
- `wayfire.ini.in`: `session-lock` plugin and the `<super> KEY_L`
  lock binding/`command_lock` removed; regenerated template verified in
  `stage/usr/share/nexaris-session-manager/wayfire.ini`.
- `gsm-util.c`: `gsm_get_screen_locker_command` no longer probes
  `nexaris-screensaver-command`; xscreensaver remains the only fallback.
- `panel-util.c`: lock/prefs action uses xscreensaver only (lock menu
  entries hide when no locker is installed).
- Dormant integrations left in place (all degrade cleanly when the
  `org.nexaris.ScreenSaver` name/screensaver binaries are absent):
  settings-daemon media-keys + smartcard, session-manager presence,
  notification-daemon `screensaver_active`, caja `screensaver_active`,
  control-center app-shell xscreensaver→nexaris-preferences swap.
- `test-wayland-session.sh`: `lock` scenario and the
  screensaver-preferences launch check removed.
- control-center help: `config-screensaver.xml` dropped from
  `help/meson.build`.
- Staged tree cleaned: all `*screensaver*` files under `stage/usr`
  (binaries, libexec savers/lock client, autostart, dbus services,
  pam.d, pkgconfig, gschema, man pages, menus, desktop files, stale
  `mate-*` leftovers) plus the cosmos slideshow wallpaper assets;
  `gschemas.compiled` regenerated.
- `nexaris-screensaver-master/` source tree retained but unbuilt;
  delete it if the port is abandoned.

## Caja GTK4 visibility fix (2026-12-26)

GTK4's `gtk_widget_set_visible()` on a container is NOT recursive like
the removed `gtk_widget_show_all()`, so children packed into a container
whose parent is set visible may remain invisible. Audited caja for this
pattern and fixed two sites:

- **caja-actions-master/src/cact/base-window.c**: added a
  `show_widget_recursive()` helper that calls
  `gtk_widget_set_visible(widget, TRUE)` on a widget and recurses into
  all its children via `gtk_widget_get_first_child()` /
  `gtk_widget_get_next_sibling()`. `do_show_widgets()` now calls
  `show_widget_recursive()` on the toplevel instead of setting visibility
  on the toplevel alone.
- **nexaris-master/src/caja-query-editor.c**:
  `modtime_row_create_widgets()` and `size_row_create_widgets()` now call
  `gtk_widget_set_visible(combo, TRUE)` and
  `gtk_widget_set_visible(duration_combo|size_combo, TRUE)` on each child
  combo box right after `gtk_widget_set_visible(hbox, TRUE)`, so the
  combo boxes actually render under GTK4.

Same class of fix as the panel menu bar
(`gtk_widget_show()`/`hide()` → `gtk_widget_set_visible()` at
`nexaris-panel-master/nexaris-panel/menu.c`, 12 sites): any code ported
from `gtk_widget_show_all()` needs per-child visibility calls rather than
a single container call.

## Notification-daemon panel applet GTK4 port (2026-12-27)

The notification applet (`src/capplet/nexaris-notification-applet.c`,
`nexaris-notification-applet-history.c`) was still GTK3 and built off by
default. Ported it to GTK4 and turned it on:

- **Menu**: replaced the GTK3 `GtkActionGroup` + GtkUIManager
  `nexaris-notification-applet-menu.xml` with a native
  `GSimpleActionGroup` inserted as the `"notif"` action prefix
  (`g_simple_action_group_new` + `g_simple_action_new` +
  `gtk_widget_insert_action_group`), and converted the resource to a
  GtkBuilder `<menu>` (GMenuModel) consumed by
  `nexaris_panel_applet_setup_menu_from_resource`. `do-not-disturb` and
  `history-enabled` are stateful `GSimpleAction`s bound to GSettings via
  `change-state`; the popup is built by the panel-applet lib's right-click
  gesture.
- **History popup**: the old `GTK_WINDOW_POPUP` + `gtk_window_move`
  window is impossible on Wayland, so it is now a `GtkPopover` anchored to
  the applet (`gtk_popover_set_child` + `gtk_widget_set_parent` +
  `gtk_popover_popup`/`popdown`); the max height comes from
  `gdk_display_get_monitors`/`gdk_monitor_get_geometry` (replacing
  `gdk_screen_get_height`).
- **Icons/actions**: `gtk_icon_theme_load_surface`/`gtk_icon_theme_load_icon`
  and `GTK_ICON_LOOKUP_USE_BUILTIN` are gone in GTK4, so icons use
  `gtk_image_set_from_icon_name`/`gtk_image_new_from_file` +
  `gtk_image_set_pixel_size`; clicks use a `GtkGestureClick` controller;
  `gtk_container_add`/`gtk_box_pack_start` → `gtk_box_append`/
  `gtk_overlay_set_child`/`gtk_scrolled_window_set_child`; the size signal
  is `change-size` (hyphen).
- **Build enable**: `configure.ac` now defaults `--enable-applet` and
  `--enable-in-process` to `yes` (out-of-process applets need X11
  GtkPlug, so in-process is required on Wayland-only).

Verified: `./autogen.sh --prefix=/usr && make` builds
`libnexaris-notification-applet.so` with no warnings in the applet
sources, and the converted `menu.xml` parses via `gtk_builder_add_from_string`
into a `GMenuModel` (3 sections; actions `notif.do-not-disturb`,
`notif.history-enabled`, `notif.show-history`, `notif.clear-history`,
`notif.mark-all-read`, `notif.preferences`, `notif.about`).

## Notification-daemon crash/warning fix pass (2026-12-28)

Runtime smoke test (private D-Bus session + headless `cage` Wayland +
`Notify`/`GetCapabilities` over `gdbus`) exposed several real bugs, all
fixed:

- **`daemon.c`**: `monitor_id` in the notify path was used uninitialized
  when "use active monitor" was set and the pointer was over no surface —
  now initialized to `NULL` with a fallback to the last stack.
- **`stack.c`**: `NotifyStack` stored `GdkMonitor`/`GdkDisplay` as
  borrowed pointers — a hot-unplugged monitor could be finalized leaving
  a dangling pointer (and a recycled `GdkMonitor` address could
  false-match in `on_monitors_changed`). Stacks now hold refs, released
  in `notify_stack_destroy`; all public stack entry points gained NULL
  guards and `notify_stack_new` validates the monitor.
- **`daemon.c` finalize**: `daemon->gsettings` was never unreffed and its
  `changed::` handlers never disconnected — leak plus a latent UAF;
  now disconnected and cleared in `notify_daemon_finalize`.
- **`wayland.c`**: `wayland_move_notification` dereferenced a NULL
  `GdkSurface`/`GdkMonitor` (possible before the surface is mapped) —
  now guarded with a first-monitor fallback (GTK4 has no
  `gdk_display_get_primary_monitor`). Margins are clamped to >= 0 and
  the non-anchored edge margin is reset each call so a stack-side flip
  can't leave a stale margin. Both layer-shell entry points now no-op
  when `gtk_layer_is_supported()` is false, eliminating ~10
  "not a layer surface" warnings per notification on compositors
  without wlr-layer-shell (e.g. headless cage).
- **All four theme engines** (`standard`, `coco`, `nodoka`, `slider`):
  `g_signal_connect(win, "resize", ...)` targeted a signal `GtkWindow`
  doesn't have in GTK4 — every notification logged
  `signal 'resize' is invalid for instance ... of type 'GtkWindow'` and
  `windata->width/height` were never updated. Reconnected to the real
  `GtkDrawingArea::resize` signal on each theme's overlay draw area;
  `update_spacers` now receives `windata->win` (the widget carrying the
  `windata` data) instead of the draw area.
- **Dead/incorrect handlers removed**: slider's `on_window_map`
  (wrong GTK4 signature, empty), `on_window_realize` and
  `on_composited_changed` (unused); coco's duplicate `on_configure_event`
  connect+function and nodoka's unused `on_composited_changed`.
- **Missing returns**: `gboolean` draw callbacks in coco/nodoka/slider
  fell off the end without returning (return value is discarded by the
  `mnd_theme_connect_draw` bridge, but the warnings are now clean).

Verified: `make` builds warning-free in the touched files; the
bwrap+cage smoke test shows the name owned, `Notify` accepted,
`GetCapabilities` returns the capability list, zero `resize`/layer-shell
critical-warnings, and a clean SIGTERM shutdown. Layer-shell anchoring
itself still needs a real wayfire session to confirm visually.

## Session-manager + settings-daemon fix pass (2026-12-28, this pass)

Audit of `nexaris-session-manager` and `nexaris-settings-daemon`
Wayland paths found and fixed:

- **`gs-idle-monitor.c`**: `dispose` destroyed `wl_display`,
  `wl_notifier` and `wl_seat` *before* the `watches` hash — but
  `idle_monitor_watch_free` still needs those protocol objects to
  destroy its `zwp_idle_inhibit`/`ext_idle_notification` resources,
  leaving use-after-free on the wayland objects during teardown.
  Watch hash is now cleared first; `wl_seat` is also NULLed on the
  dispatch-failure path so a later notify doesn't dereference it.
- **`gsm-manager.c`**: the Wayland bounded-confirmation timer
  (`gsm-dialog-timeout`, armed in `show_logout_dialog` /
  `show_shutdown_dialog` for `GSM_MANAGER_CONFIRM_DIALOG_TIMEOUT`s)
  was only disarmed in `logout_dialog_response` /
  `confirm_dialog_timeout`. `gsm_get_dialog()` can destroy a
  still-open `current_dialog` *without* emitting `response`, leaving
  the timer armed with a dangling `GtkWidget *` → UAF on the next
  fire. New `logout_dialog_destroyed` handler on `"destroy"` removes
  the pending source; verified `GtkWidget::destroy` still exists and
  fires under GTK4/cage.
- **`plugins/common/msd-wayfire-ipc.c`** (settings-daemon): the IPC
  client used blocking `connect`/`send`/`recv` with no timeout — a
  wedged compositor socket could freeze the daemon's main loop
  indefinitely. Now: `SO_SNDTIMEO`/`SO_RCVTIMEO` (2 s) on every
  socket, a `send_all` loop for partial writes, `$WAYFIRE_SOCKET`
  honoured first (matching `msd-background-manager-wayland.c`), and
  all `wayfire-*.socket` candidates tried in order so a stale socket
  file from a dead session can't shadow the live one.
  `msd_wayfire_ipc_available` now probes with a real `connect`
  instead of trusting file existence.
- Reviewed and left alone: `msd-clipboard-manager-wayland.c`
  (wlr-data-control cache/reoffer logic is sound; the synchronous
  `source_write_all` can stall dispatch up to 10 s per mime when a
  target app doesn't drain the pipe — bounded and rare, noted only),
  `gsm-inhibit-dialog.c` (no timers; Wayland window snapshot returns
  NULL pending a screencast portal — known TODO),
  `gsm-logout-dialog.c` (`current_dialog` static is correctly
  cleared via its `destroy` handler).

Verified: `ninja -C nexaris-session-manager/builddir_installer`
clean; `make -C nexaris-settings-daemon/plugins/common` clean (no
new warnings). Runtime behaviour of the dialog-timer path needs a
live Wayland session to exercise.

## Session-manager tail + libNexaris-desktop fix pass (2026-12-28, this pass)

Continuation of the core/session audit:

- **`gsm-util.c`**: removed a `g_signal_connect(dialog, "close", ...)`
  in `gsm_util_dialog_run` — `GtkDialog::close` does not exist in
  GTK4 (replaced by `GtkWindow::close-request`), so every call logged
  an invalid-signal critical. Termination is already covered by the
  `"response"`/`"destroy"` handlers.
- **`gsm-presence.c` finalize**: unref `screensaver_proxy`,
  `bus_proxy`, `bus_connection` and unregister the presence D-Bus
  object (`dbus_g_connection_unregister_g_object`) — previously all
  leaked, leaving the bus dispatching to a finalized object.
- **`gsm-session-save.c`**: `g_hash_table_lookup(discard_hash, ...)`
  ran with `discard_hash == NULL` on the error-cleanup path
  (`gsm_session_clear_saved_session(tmp_dir, NULL)`) → GLib
  critical; now guarded.
- **`gsm-autostart-app.c`**: `g_file_monitor_file` can return NULL —
  `g_signal_connect` on it logged criticals; guarded. The
  `condition_monitor` was cancelled but never unreffed both when
  replaced in `setup_condition_monitor` and in `dispose` → leaked
  `GFileMonitor` + stale signal connection; now unreffed and NULLed.
- **`nexaris-rr-labeler.c`** (libNexaris-desktop): `"draw"` was
  connected on the label `GtkWindow`, which has no such signal in
  GTK4 (only `GtkDrawingArea::draw` does) — every label window logged
  an invalid-signal critical and the colored screen-identification
  frame/fill never painted. Restructured to a `GtkOverlay` with a
  `GtkDrawingArea` underlay carrying the draw callback; the label is
  centered on top. Also guarded `setup_from_config` against
  `num_outputs == 0`, which hit `g_assert` in `make_palette` and
  would abort the process for an empty RandR config.
- **`nexaris-desktop-item.c`**: `make_environment_for_screen` silently
  dropped the display variable when the inherited environment had no
  `DISPLAY`/`WAYLAND_DISPLAY` entry (`display_index` stayed -1) —
  children launched without a display. Now appends the variable in
  that case.

Verified: `meson compile -C nexaris-desktop/builddir_installer` and
`ninja -C nexaris-session-manager/builddir_installer` clean. The
rr-labeler fix needs a live RandR/Wayland session to confirm the
label windows paint correctly.

## nexaris-panel wncklet fix pass (2026-12-28, this pass)

Audit of the Wayland-specific panel applet code (`wncklet/` —
`xfw-lite/`, `wayland-backend.c`, `wayland-workspace.c`,
`window-list.c`, `workspace-switcher.c`, `window-menu.c`,
`showdesktop.c`):

- **`xfw-lite/xfw-lite.c`**: `xfw_window_finalize` dropped
  `window->app` without removing the window from `app->windows`, so
  the application kept a list of dangling `XfwWindow *` pointers —
  `xfw_application_get_windows` (used for window menus) would hand
  out freed objects. Added `xfw_application_remove_window` (defined
  next to `xfw_application_add_window`) and call it before dropping
  the app ref.
- **`wayland-backend.c`**
  `tasklist_manager_disconnected_from_widget`: the deferred-finalize
  path (tasklist widget destroyed while `ToplevelTask` buttons may
  still finalize later via their own `GDestroyNotify`) could double-
  unref `task->window` and dereference the already-freed `tasklist`
  from `toplevel_task_disconnected_from_widget`. Remaining tasks now
  get `g_signal_handlers_disconnect_by_data(window, task)` +
  `g_object_unref(window)` + `task->window = NULL` /
  `task->tasklist = NULL` up front, so the deferred notify only frees
  the `ToplevelTask` itself; the `tasks` GList nodes are freed with
  `g_list_free` (tasks are already unlinked via `tasklist = NULL`).

Audited clean: `wayland-workspace.c` (pager) disconnects every
signal it installs and `xfw_screen_get_workspace_manager` returns a
borrowed pointer owned by the screen — correctly not unreffed;
`window_skip_tasklist_changed` uses `g_signal_handler_find` dedup;
`on_idle_timeout` returning TRUE is correct idle-monitor semantics;
no remaining GTK3-era signal connects (`draw`, `expose-event`,
`size-allocate`, `*_event` widgets) outside already-fixed code —
remaining connects are `"destroy"` (still valid in GTK4) and
GTK4-native controller/tick-callback APIs.

Verified: `ninja -C nexaris-panel/builddir_installer` clean
(`libwnck-applet.so` + panel + applets). Window open/close and
workspace switching still need a live Wayfire session to exercise
the toplevel/IPC paths end-to-end.

## nexaris-panel remaining-appets fix pass (2026-12-28, this pass)

Continuation of the applet audit — `notification_area/` (status-
notifier host/item/menu), `clock/`, `fish/`, `osk/`,
`quick-settings/`:

- **`status-notifier/sn-item-v0.c`** — systemic async UAF: every
  `GDBusProxy`/`GDBusConnection` async callback used the `SnItemV0 *`
  as `user_data` with no ref, and `dispose` clears `proxy`/
  `cancellable`, so a callback dispatched after teardown dereferenced
  freed memory or a NULL proxy. Now every call site holds a ref
  (`constructed`→`proxy_ready_cb`→`get_all_cb`, `update_property`→
  the 8 `update_*` callbacks, and the 4 action calls
  Activate/ContextMenu/SecondaryActivate/Scroll), each callback
  unrefs on every exit, and disposed-but-alive objects are detected
  via `v0->cancellable == NULL`. The four action entry points also
  bail when `v0->proxy == NULL` (previously a click before `GetAll`
  completed crashed on a NULL proxy).
- **`status-notifier/sn-host-v0.c`** — same pattern for the watcher
  host: `proxy_ready_cb`/`register_host_cb` now hold refs and detect
  dispose via `bus_name_id == 0` (only cleared in `dispose`, unlike
  `cancellable` which `name_vanished_cb` also clears).
- **`status-notifier/sn-dbus-menu.c`** — same pattern for
  `proxy_ready_cb`/`get_layout_cb` (disposed detected via
  `cancellable == NULL || proxy == NULL`); `activate_cb`/`map_cb`/
  `unmap_cb`/`update_layout` now guard `menu->proxy == NULL` instead
  of calling sync methods on NULL; `need_update` in `map_cb` is now
  initialized (was read uninitialized on D-Bus error).
- **`main.c` (notification area)** — `na_tray_applet_realize` was not
  idempotent: an unrealize/remap cycle leaked the `GtkBuilder`,
  `GSettings`, and action group. Realize now returns early once
  `priv->actions` exists. `priv->dialog` is freed in `dispose`.
- **`fish/fish.c`** — added a `disposed` flag (set in `dispose`,
  `drawing_area` NULLed there too). `update_pixmap_in_idle` now holds
  a ref and bails when disposed (previously a resize→idle could fire
  on a dead applet); `fish_file_dialog_finish`/`show_help_finish`
  hold refs and skip UI work when disposed; the `GtkFileDialog` itself
  was never unreffed (leak per open).
- **`clock/clock.c` + `set-timezone.c`** — real UAF: `set_time()`
  passed raw `ClockData *cd` as async `user_data` to
  `set_system_time_async`; if the applet was destroyed while the
  SetTime D-Bus call was in flight, `set_time_callback` dereferenced
  freed `cd`. Added a `SetTimeCall` guard (linked from
  `cd->set_time_calls`): `destroy_clock` marks all pending calls dead
  and detaches them; the wrapped callback no-ops when dead; the
  `notify` frees the guard and unlinks it only while `cd` lives.
  Also fixed `set_time_async` silently returning when the datetime
  daemon proxy is unavailable — the callback now runs with a
  `G_IO_ERROR_FAILED` so the set-time window doesn't stay stuck.
- **`clock/calendar-window.c`** — four unguarded idle/timeout
  callbacks (`calendar_update`, `focus_task_entry_idle`,
  `hide_task_entry_idle`, `refresh_once`) now hold refs on their
  target and unref on dispatch; `priv->task_entry` is NULLed in
  `dispose` so the EDS callbacks can't touch a finalized child.

Audited clean: `na-grid.c`/`na-host.c`/`na-item.c` (host lifetime is
bounded by grid realize/unrealize; signal connections use
`g_signal_connect_object`), `sn-dbus-menu-item.c`,
`gf-sn-watcher-v0.c` (already refs across its recheck call),
`calendar-sources.c`/`system-timezone.c`/`clock-map.c`/
`clock-face.c` (timeout sources all have destroy notifies or are
removed in finalize), `osk-applet.c`, `quick-settings-applet.c`
(structurally fine — its Wi-Fi/Bluetooth/night-light/DND controls
are unimplemented stubs that only `g_info` log; noted, not changed).

Verified: `ninja -C nexaris-panel/builddir_installer` clean — all
applet `.so`s relink. The notification-area async fixes want a live
session with real StatusNotifierItems (e.g. nm-applet, blueman) to
exercise register/unregister churn; the clock set-time path needs
polkit authorization to fully verify.

## nexaris-menus fix pass (2026-12-28, this pass)

Full audit of `libmenu/` (`nexarismenu-tree.c`, `menu-layout.c`,
`entry-directories.c`, `desktop-entries.c`, `menu-monitor.c`,
`menu-util.c`):

- **`menu-layout.c`** — real UAF in `menu_layout_invoke_monitors`:
  the idle callback iterated `nr->monitors` while calling each
  monitor's callback with no protection. A callback that drops the
  last reference on the layout tree frees `nr->monitors` mid-loop
  (dangling `GSList` links), and `menu_layout_node_root_remove_
  entries_monitor` called re-entrantly frees the `monitor` struct
  and its list link out from under the iterator. Now the root node
  is ref'd for the duration of the dispatch, iteration runs over a
  `g_slist_copy`, and every `MenuLayoutNodeEntriesMonitor` carries a
  refcount (mirroring `menu-monitor.c`'s pending-event design): the
  dispatcher holds a ref on each monitor across its callback, and
  `remove_entries_monitor`/root teardown unref instead of `g_free`.
  Removed-but-pending monitors may still fire once — same semantics
  as `menu-monitor.c`'s queued notifies.

Audited clean: `menu-monitor.c` (pending events already refcounted;
`g_source_destroy` in finalize covers the idle handler),
`entry-directories.c` (`cached_dir` refcounting, monitor notify
user_data lifetime, `cached_dir_lookup` never returns NULL for
absolute paths), `nexarismenu-tree.c` finalize/`force_recanonicalize`
ordering (menu-file monitors removed before tree teardown; the
WITH_COLLECTION `emit_changed_signal` idle is `g_source_remove`d in
finalize; iter contents are ref'd), `desktop-entries.c`
(`OnlyShowIn`/`NotShowIn`, `GDesktopAppInfo`/`GKeyFile` ownership),
`menu-util.c` (debug dump only), `util/test-menu-spec.c`.

Verified: `ninja -C nexaris-menus/builddir_installer` clean;
`meson test -C nexaris-menus/builddir` — 1/1 `nexaris-menu-testing`
passes (note: `meson test` must run against `builddir`, not
`builddir_installer` — the latter was configured with Meson 1.12.1
and the installed meson is 1.13.1).

## nexaris-master (caja) lifetime fix pass (2026-12-28, this pass)

- **`libcaja-private/caja-icon-container.c`** — the big one: the GTK3
  `GtkWidgetClass.destroy` vfunc held ALL pending-source cleanup
  (`rubberband_info.timer_id`, `idle_id` redo-layout,
  `stretch_idle_id`, `align_idle_id`, `selection_changed_id`,
  `size_allocation_count_id`, `typeselect_flush_timeout`). GTK4
  removed the vfunc, so `destroy()` was dead code and `finalize()`
  only removed the a11y idle handler — every other armed
  idle/timeout carried a raw `container` pointer and would fire on
  freed memory (rubberband mid-drag on window close, layout idle,
  type-ahead flush, etc.). All `g_source_remove` calls moved into
  `finalize()`; `keyboard_icon_reveal_timer_id` is now also removed
  (it was missing even from the GTK3 destroy path). The dead
  `destroy()` was deleted.
- Same file — `selection_changed_id` was re-armed unconditionally in
  `icon_destroy`: a second selected-icon removal before the idle
  fired orphaned the first source id (untracked callback + the
  orphaned fire clobbers the newer id to 0). Now guarded by
  `== 0`, matching the stretch/align scheduler pattern.
- Same file — `popup_menu()` was dead code (GTK3 "popup-menu"
  keybinding gone): Shift+F10 and the Menu key now route to it from
  `key_press_event`, restoring keyboard context menus on the icon
  canvas.
- **`libcaja-private/caja-ui-manager-gtk4.c`** — two real UAFs in the
  GtkAction compat layer: toolbar `button ->clicked-> action` and
  `GSimpleAction ->activate-> action` connections held raw `GtkAction`
  pointers with no disconnect; an action finalized while its proxy
  widget lived would be activated/dereferenced after free. Both now
  use `g_signal_connect_object` (auto-disconnect on action death).
- **Preference-signal hardening (~30 sites)** — every
  `g_signal_connect_swapped (immortal_GSettings, "changed::…", cb,
  mortal_object)` across `src/` and `libcaja-private/` (navigation
  window, pathbar, sidebars, window-menus, all three directory views,
  desktop icon view, desktop links/monitor/directory, icon container
  constructor) converted to `g_signal_connect_object (…, G_CONNECT_SWAPPED)`.
  Audit showed these were *already* covered by matching
  `g_signal_handlers_disconnect_by_func` calls in each object's
  dispose/finalize, so this is defense-in-depth that removes the
  whole bug class (and the manual disconnects remain as harmless
  no-ops).

Audited clean: `caja-menu-compat.c` (popover parenting/refcounting
correct; noted `CAJA_MENU_ATTACH_KEY` stores a raw attach-widget
pointer — narrow dangling window if the anchor dies between
attach_to_widget and popup), `caja-directory-background.c` and
`caja-information-panel.c` (already disconnect on teardown via weak
notify/finalize), `caja-progress-info.c` (already disconnects in
`progress_widget_data_free`), all `g_idle_add`/`g_timeout_add` sites
in icon-container (guarded or removed in unrealize), clipboard/trash
monitor connections (handler ids disconnected in dispose),
`ui_manager_flush_action_sync` (`sync_idle` removed in finalize),
shortcut tuples (weak pointers + model rebuild).

Not fixed (noted): `grab_notify_cb` is dead — GTK4 has no
grab-notify equivalent, so rubberband selection isn't explicitly
stopped when a modal dialog grabs (the rubberband timeout keeps
running; verify behavior live). `gtk_callback_action_new
(shortcut_func, action, NULL)` in `shortcut_for_action` still holds
a raw action pointer, but `ui_manager_refresh_shortcuts` rebuilds
the model synchronously on every action/group change, so the
exposure window is theoretical.

Verified: `make -j$(nproc)` clean in `nexaris-master` (autotools);
all touched objects recompiled and `src/.libs/caja` relinked. The
icon-container finalize path and Shift+F10/Menu-key menu want a
live session to exercise (close a window mid-rubberband; keyboard
context menu on desktop icons).

## Wayland media keys (2026-12-27)

The msd `media-keys` plugin is `X11Only=true` and stays that way: Wayland
has no client-side protocol for grabbing global multimedia keys, so on the
Wayland session the compositor owns them. Added the Wayland path:

- New `wayfire/nexaris-media-keys` helper (installed to bindir via
  `wayfire/meson.build`, exec bit restored by `meson_post_install.py`;
  autotools path in `wayfire/Makefile.am`). Actions: `volume-up/-down`,
  `volume-mute`, `mic-mute`, `brightness-up/-down`,
  `play-pause`/`next`/`previous`/`stop`. Audio picks the first of
  `wpctl` (PipeWire) / `pactl` (PulseAudio) / `amixer` (ALSA); brightness
  uses `brightnessctl` or writes `/sys/class/backlight/*` directly (same
  approach as the panel's quick-settings applet); playback uses
  `playerctl`. Actions with no backend are silent no-ops.
- `wayfire.ini.in` `[command]`: the media keys are bound to the helper.
  Volume and brightness use `repeatable_binding_*` so holding the key
  ramps continuously; mute and playback act once per press.
- **Key-name syntax**: Wayfire resolves binding key names against the
  Linux input-event codes (`linux/input-event-codes.h`), **not** XKB
  keysym names. So the keys are `KEY_VOLUMEUP`, `KEY_VOLUMEDOWN`,
  `KEY_MUTE`, `KEY_MICMUTE`, `KEY_BRIGHTNESSUP`, `KEY_BRIGHTNESSDOWN`,
  `KEY_PLAYPAUSE`, `KEY_NEXTSONG`, `KEY_PREVIOUSSONG`, `KEY_STOPCD`.
  The XKB names Wayfire *rejects* (logged as
  `bindings-repository.cpp:301 Failed to parse extension binding ... from
  option Static`) include `XF86AudioRaiseVolume` and `KEY_XF86AudioRaiseVolume`.

Verified: headless Wayfire 0.10.1 boot with the updated `wayfire.ini.in`
logs zero `Failed to parse` / compound-option errors; the helper passes
`sh -n` and dispatches every action across the wpctl/pactl/amixer and
brightnessctl/sysfs/playerctl fallbacks (missing-backend cases exit 0
silently; unknown action exits 2). Runtime key press not yet exercised on
real hardware.

## Caja extension menu items restored (2026-12-27)

Verified the caja-extensions modules load in Caja under GTK4/Wayland
(headless `cage`, `CAJA_EXTENSION_DIRS=/usr/lib64/caja/extensions-2.0`):
all 11 installed `libcaja-*.so` export `caja_module_initialize`, resolve
with no undefined symbols, and initialize at runtime with no
"Two different plugins" / load-error criticals. open-terminal, sendto,
image-converter, gksu, share, wallpaper, xattr-tags and dropbox print an
init line; av/python/user-share simply emit none. All 16 module
`Makefile.am` compile with `-DGTK_DISABLE_DEPRECATED -DGDK_DISABLE_DEPRECATED`
(the `caja-extensions` `configure.ac` change) — the modules carry no
remaining GTK3 deprecations.

The context-menu/toolbar items the modules provide were being **dropped**:
`add_extension_menu_items()` builds each item's action via
`caja_action_from_menu_item()`, which was a GTK4 stub returning NULL, so
every item hit `continue` and never reached `gtk_ui_manager_add_ui()`. The
runtime log confirmed it:

```
** (caja): WARNING **: caja_action_from_menu_item: GtkAction is gone in GTK4
```

Fixed by implementing `caja_action_from_menu_item()` /
`caja_toolbar_action_from_menu_item()` in `libcaja-private/caja-ui-utilities.c`
on top of the existing compat `GtkAction` → `GSimpleAction` bridge
(`caja-ui-manager-gtk4.c`): each `CajaMenuItem` becomes a compat
`GtkAction` whose activate callback emits `caja_menu_item_activate()` on
the item; the action holds its own ref to the item so it outlives the
caller's temporary list. The toolbar variant copies the item's
`priority` to `is-important`.

Verified with the rebuilt Caja: the `GtkAction is gone` warning is gone
and the caja-open-terminal background item
(`CajaOpenTerminal::open_terminal`) is now passed to
`gtk_ui_manager_add_ui()` (temporary trace) — i.e. it reaches the
context/popup menu model instead of being skipped. No new
criticals/warnings in the headless run.

## Essential panel applets validated (2026-12-27)

Validated the six essential panel objects — main menu (menu-bar),
window list, workspace switcher, notification area, clock, and
show-desktop — in a self-contained headless Wayfire session
(`WLR_BACKENDS=headless`, private `HOME`/`XDG_RUNTIME_DIR`/session bus,
`NO_AT_BRIDGE=1`). The session autostarts `nexaris-session`, which
starts the panel; a fresh dconf applies `default.layout`
(`/usr/share/nexaris-panel/layouts/default.layout`).

All six layout objects materialize (`dconf dump
/org/nexaris/panel/objects/` shows `menu-bar`, `clock`,
`notification-area`, `show-desktop`, `window-list`,
`workspace-switcher` with the expected `applet-iid`s), the panel's two
layer-shell toplevels map, and there are **no applet/panel
warnings or criticals** in the session log.

Per-applet evidence:

- **In-process applet modules load**: `/proc/<nexaris-panel>/maps`
  contains `libclock-applet.so`, `libwnck-applet.so` and
  `libnotification-area-applet.so` — i.e. clock, the wncklet trio
  (window-list / workspace-switcher / show-desktop) and notification
  area are all mapped into the panel process.
- **Notification area** owns `org.kde.StatusNotifierWatcher` on the
  session bus (`NameHasOwner` → `true`).
- **Workspace switcher**: `vswitch/set-workspace` moves the active
  workspace-set cell and `window-rules/list-wsets` confirms the new
  position (4×1 grid exercised 0,0 → 1,0 and back).
- **Show-desktop**: `wm-actions/toggle_showdesktop` (the path the
  wncklet `xfw-lite` backend calls) is accepted by Wayfire.
- **Window list / window tracking**: a launched Caja window appears in
  `window-rules/list-views`, the same source the wncklet window-list
  consumes.
- **Main menu**: built into the panel (`panel-menu-bar.c`); its
  `menu-bar` object loads with no warning.

This is headless validation (no visual output): it confirms the applets
load, register their services, and drive the compositor, but not their
on-screen rendering. A visible nested/DRM session is still needed to
confirm pixels.


## nexaris-terminal lifetime fix pass (2026-12-28, this pass)

Deep audit of the GTK4 port (terminal-window/screen/app/profile/
accels/util + skey-popup, tab-label, info-bar, search-dialog,
screen-container). The port is generally careful — async clipboard
reads hold refs (`PasteData`, `TerminalScreenDropRead`), dialog slots
are cleared on destroy/unrealize, and the accel-editor rewrite uses
`unrealize` correctly. Three real lifetime bugs fixed:

- **`src/skey-popup.c`** — `SkeyData->screen` was a borrowed pointer.
  The S/Key/OTP challenge dialog is modal to the window but not the
  screen: closing the tab (or the whole window's screen container)
  while the dialog is open leaves `data->screen` dangling, and
  clicking OK then calls `vte_terminal_feed_child()` on a finalized
  `VteTerminal`. `SkeyData` now owns a ref on the screen.
- **`src/terminal-screen.c`** — `profile_forgotten_callback` runs
  inside the old profile's `"forgotten"` emission;
  `terminal_screen_set_profile()` drops the screen's ref, which can
  be the last one (profile already removed from the app hash), so the
  profile could finalize mid-emission. The callback now holds a ref
  across `terminal_screen_set_profile()`.
- **`builddir_installer` reconfigured** — the directory was generated
  with Meson 1.12.1 vs installed 1.13.1 (same mismatch noted for
  nexaris-menus); `meson setup --reconfigure` fixed it, matching the
  `-Dskey=false -Dsm=true` options `install.sh` passes.

Audited clean: `terminal-window.c` (popup-info refcounting, paste
async, tab move/remove, confirm-close dialog, notebook gesture),
`terminal-app.c` (profile/manage/new-profile dialog slot cleanup on
"destroy" — GtkWidget::destroy does fire for these dialogs),
`terminal-accels.c` (keybinding store, capture entry is static),
`terminal-profile.c` (save idle removed in finalize), DnD drop paths
(custom MIME async reads ref screen+drop), `terminal-util.c`
PropertyChange bindings (object outlives widget in all uses —
profile editor is destroyed on the profile's "forgotten" signal
before it can finalize).

Verified: `meson compile -C builddir_installer` clean (after
reconfigure), `meson test` 1/1 pass; `builddir_clean` (skey enabled)
also compiles the touched files warning-free.

## nexaris-control-center lifetime fix pass (2026-12-28, this pass)

The control-center shell can embed the appearance and display capplets
in-process (`shell/embedded-page.c`), so their `AppearanceData`/`App`
state is freed when the page widget is destroyed — while global async
machinery (thumbnail factory, theme-change registry, Wayland backend
callbacks) may still hold raw pointers into it. That made this the
highest-UAF-density component audited so far. Standalone capplets quit
their main loop on close, so pending sources die with the process.

Fixed:

- **`shell/control-center.c`** — `activate()` built a full
  `AppShellData` (menu tree + all categories/tiles) on *every*
  activation even when an existing window was merely re-presented;
  the duplicate was never stored or freed. Construction moved into
  the no-window branch.
- **`shell/app-shell.c`** — `nexarismenu_tree_changed_callback`
  unreffed `app_data->tree` inside the tree's own `"changed"`
  emission; with the app hash ref already dropped that can be the
  last ref → finalize mid-emission. Callback now holds a ref.
- **`capplets/about-me/e-image-chooser.c`** — async
  `gdk_drop_read_value_async` used the chooser as unref'd
  `user_data`; now refs/unrefs.
- **`capplets/common/theme-thumbnail.c` + `.h`** — new
  `theme_thumbnail_cancel_data()`: drops queued `ThemeQueueItem`s and
  clears func/user_data/destroy on the in-flight request so
  `message_from_child()` discards the reply. `func` call in
  `message_from_child` is now NULL-guarded.
- **`capplets/appearance/appearance-page.c`** —
  `appearance_page_data_free()` calls `theme_thumbnail_cancel_data()`
  before shutdown.
- **`capplets/common/mate-theme-info.c` + `.h`** — new
  `nexaris_theme_info_unregister_theme_change()`; the global
  `callbacks` list previously grew forever holding raw
  `AppearanceData *` (leak + UAF on theme change after page destroy).
- **`capplets/appearance/appearance-themes.c` / `appearance-style.c`** —
  `themes_shutdown()`/`style_shutdown()` unregister their
  `theme_changed_on_disk_cb`/`changed_on_disk_cb`.
- **`capplets/display/wlrandr-capplet.c`** — untracked
  `g_idle_add(confirm_configuration, app)` now stored in
  `app->confirm_idle` and removed in `display_page_free_notify()`.
- **`capplets/display/display-backend-protocol.c`** — pending
  `ProtocolApply` (compositor round-trip) had no owner tracking:
  `protocol_free` during an in-flight apply left the wl-proxy
  listener able to call `done(error, app)` on freed `App`. The apply
  now records `owner`; `protocol_free` destroys the configuration
  proxies without invoking `done`.
- **`capplets/display/scrollarea.c`** — auto-scroll idle
  (`scroll_idle`) was never stopped on dispose; `stop_scrolling()`
  now runs in `foo_scroll_area_dispose`.

Audited clean: `bookmark-agent.c` (monitor lifecycle), `search-bar.c`
(timeout removed in finalize), `display-backend-wlout.c` /
`display-labeler.c` (sources removed in free/hide), `time-admin`
(timers removed in QuitApp), `mouse` double-click test (static ids,
process-lifetime), `file-transfer-dialog.c` (ref'd dialog), compat
header coverage for scroll/chooser/event APIs.

Note: `font-viewer/` is GTK3-era and **not built** (absent from
`meson.build` subdirs) — its `button-release-event` connect and
GtkIconView usage are dead code, not port bugs.

Verified: `meson compile -C builddir_installer` clean (52 targets,
only pre-existing deprecation warnings).

## nexaris-weather-gtk4 lifetime fix pass (2026-12-28, this pass)

`WeatherInfo` is a plain `g_malloc`'d struct (not a GObject) passed as
raw `user_data` to every async soup/libsoup-pixbuf callback. Callers
(`weather_info_free` in the clock applet's location setup and the
nexarisweather applet) could free it while METAR/IWIN/MetOffice/BOM/WX
requests or the two-stage radar pixbuf decode were still in flight —
the classic async-UAF. `wx_finish` was the worst case: it dereferences
`info->radar` on the success path with no cancel guard.

Fix: `WeatherInfo` gained a `ref_count`. `weather_info_free()` is now
refcount-decrement semantics (public API and all call sites
unchanged); each `*_start_open()` takes a ref before issuing its soup
request and the matching `*_finish` drops it after `request_done()`.
`weather_info_clone()` resets `ref_count` and NULLs the memmove-copied
`soup_session` pointer (clones never fetch — previously a latent
double-unref). Also removed a stray `g_print` of the whole BOM forecast
in `weather-bom.c`.

Also reconfigured `builddir_installer` (Meson 1.12.1 → 1.13.1, same
mismatch as nexaris-menus/nexaris-terminal).

Audited clean: `location-entry.c`/`timezone-menu.c` (GObject dispose
paths correct), `nexarisweather-location.c`/`timezone.c`/`prefs.c`/
`xml.c`/`parser.c` (no async or network), sun/moon/metar math.

Verified: `meson compile -C builddir_installer` clean, warning-free in
touched files; `meson test` 1/1 pass.
