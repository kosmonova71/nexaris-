# Nexaris Desktop GTK4 Port — Consolidated Status Document

> **Single source of truth for GTK4/Wayland porting status.** This document
> consolidates `GTK4_Porting_Status.md`, `GTK4_Porting_Plan.md`,
> `GTK4_Porting_Final_Summary.md`, `GTK4_Porting_Audit_Report.md`,
> `GTK4_Porting_Audit_Summary.md`, `porting-plan/wayfire-porting-plan.md`,
> `TODO.md`, and `TODOs_Audit.md`. It supersedes all of them.

## How to read this document

- **Verified component status** is the authoritative snapshot (build/runtime/Wayland).
- **Known gaps** lists runtime feature gaps (none block the build).
- **Pass log** is chronological, newest last — cross-cutting changes (install.sh,
  wayfire.ini, GTK3-dependency removal) live there.
- **Capplet findings** detail per-capplet GTK4/deprecation status.
- **Wayfire porting** covers X11→Wayland equivalents per component.
- **Remaining work** is the prioritized TODO list.

---

## Source of truth note

`AGENTS.md` previously pointed to `GTK4_Porting_Status.md` as source of truth.
All prior porting documents are now superseded by this file. Earlier drafts
(Plan, Final Summary) overstated readiness; the table below reflects what was
actually verified by building each component against GTK 4.24 in this
environment.

---

## Executive summary

- **Core shell builds and runs under GTK4/Wayland**: libNexaris-desktop,
  Nexarissession-manager, Nexarispanel (+ clock/notification-area/wncklet
  applets), Nexarissettings-daemon, Nexaristerminal, caja, and the GTK4-native
  control-center capplets all link and run in headless/nested Wayfire sessions.
- **Wayland support**: wncklet Wayland backend enabled via in-tree `xfw-lite`
  shim over `zwlr_foreign-toplevel-management` (wayfire `foreign-toplevel`
  plugin) plus real workspaces via wayfire JSON IPC (`ipc`/`ipc-rules`/`vswitch`).
- **marco removed** from the workspace (2026-12-04); project targets Wayland-only
  (Wayfire compositor; X11/XWayland being dropped). Staged binaries remain but
  cannot be rebuilt.
- **Panel X11 backend disabled** in the default Meson option and `install.sh`;
  the verified installer build reports Wayland enabled and X11/XRandR disabled.
- **libAdapta** is the theming bridge for GTK4/libadwaita apps on non-GNOME
  desktops; themes ship `libadapta-1.5` subdirectories.
- **GTK3 dependency removal complete** (2026-12-04): nothing in `stage/` links
  `libgtk-3` anymore.
- **Screensaver/lock removed from build** (2026-12-19): GDM is the sole login
  screen; Wayland session-manager lock requests now use optional
  `swaylock --daemonize`, while X11 keeps the xscreensaver fallback. PAM
  authentication and suspend/lock behavior still need live-session verification.

---

## Verified component status

Build status reflects `install.sh` / `builddir_installer` (meson) or in-tree
autotools builds; runtime reflects Wayland test sessions. "Wayland" = runs
correctly under Wayfire.

| Component | Build | Runtime | Wayland | Notes |
| ----------- | ------- | --------- | --------- | ------- |
| libNexaris-desktop | ✅ links | ✅ session | ✅ | `nexaris-gtk4-stubs.c`: `NexarisBG` now renders wallpaper images for all placements (was solid-white placeholder), plus real `create_thumbnail`/`is_dark`/`get_image_size`; `NexarisImageMenuItem` is a GtkButton subclass emitting `activate` with a real image+label layout; `NexarisColorSelection(Dialog)`/`NexarisHSV` remain compile stubs (no callers); `Nexarisrr` ported via upstream sources + GTK4 compat shims; `NexarisRRLabeler` ported to GTK4/Wayland via `gtk-layer-shell` |
| Nexarissession-manager | ✅ links | ✅ session | ✅ | Wayland media-key helper also toggles screen-reader startup with the Alt+Super+S shortcut; XSMP/ICE removed from the active build |
| Nexarispanel + applets | ✅ links, zero warnings | ✅ session | ✅ | layer-shell + in-process applets; StatusNotifier watcher verified; new keyboard-layout applet reads and switches Wayfire XKB layouts (build/desktop validation passed; session runtime pending); real-item icon rendering unverified |
| libwnck-gtk4 | ✅ links | n/a (lib) | ❌ X11-only | unused on Wayland (xfw-lite instead) |
| Nexarismenus | ✅ links | ✅ session | ✅ | rename completed: `nexaris-applications/settings.menu` + `nexaris-*.directory` installed; lib scans `share/nexaris/desktop-directories`; gir scan verified |
| libNexarisweather-gtk4 | ✅ links, zero warnings | ✅ widgets verified | ✅ | per-locale `Locations.<lang>.xml` not generated |
| libNexariskbd-gtk4 | ✅ builds | n/a (lib) | ❌ X11-only | legacy indicator/layout UI remains X11-only; the panel now has a separate Wayfire-IPC keyboard-layout applet |
| Nexaristerminal | ✅ links | ✅ verified | ✅ | resize-cell snapping and window-position restore are gone (inherent GTK4/Wayland limits); right-click popup translated into window coordinates, paste-confirmation dialog cleaned up on close-without-button, copied text trimmed without a clipboard round-trip race, Find dialog reference released on window close |
| Nexarissettings-daemon | ✅ builds, zero warnings | ✅ verified | ✅ | X11-only plugins are excluded from the pure-Wayland build; keyboard/mouse/wlrandr/clipboard/background have Wayland paths; global accessibility enable is wired to toolkit accessibility (runtime validation pending) |
| caja | ✅ builds (`make` clean) | ✅ standalone 40s headless cage smoke | ✅ partial | `GtkDropTargetAsync` places-sidebar destination; interactive DnD source paths ported; GtkUIManager edge cases need verification; eject-icon scale now uses the sidebar widget scale factor instead of the removed GTK3 root window |
| caja-actions | ✅ builds (`make` clean) | ❌ headless smoke not yet run | ❌ | GTK4 port complete: tree views→GtkListView/GListStore, GtkComboBox→GtkDropDown, assistants→GtkStack, GtkUIManager edge cases need verification; wired into install.sh (autotools) |
| Nexariscontrol-center | ✅ builds without Marco | ✅ capplets + shell launch | ✅ wlrandr + read-only wlout | appearance, display, keybindings, keyboard, mouse, time-admin, about-me (fingerprint: GtkAssistant→GtkStack), default-applications, accessibility, network (+ common lib) are GTK4-native; keyboard layouts/models/options use xkbregistry + Wayfire IPC (keyboard drawing preview not ported); system-info dependency-gated; windows excluded (X11/marco); typing-break deleted. Startup sizing now uses the GTK4 monitor model and clamps to the available primary-monitor geometry. |
| marco | ❌ removed | was WM-verified on X11 | n/a | tree deleted 2026-12-04; Wayfire-only direction |
| Nexarispolkit | ✅ links, zero warnings | n/a (agent) | ✅ | GTK4 port 2026-12-06; tray icon uses `nexaris-libs/nexaris-sni` SNI; `dbusmenu-glib-0.4` required |
| libNexarismixer | ✅ builds | n/a (lib) | n/a | no GTK dep |
| caja-dropbox | ✅ builds | n/a (ext) | ✅ | GTK via libcaja-extension (gtk4) |
| Nexarisuser-share | ✅ builds, zero warnings | partial | ✅ | `flock()` singleton replaces X selection; obexpush tray icon uses shared SNI; .ui ported to 4.0 |
| python-caja | ✅ builds | n/a (binding) | ✅ | C ext on GTK4 libcaja-extension; examples still GTK2-era (docs-only) |
| Nexarisapplets | ✅ links | ✅ session | ✅ | GTK4 port 2026-12-06; clean build with zero warnings; in-process applets |
| Nexarisnotification-daemon | ✅ GTK4, installed | ✅ D-Bus lifecycle + popup | ✅ | panel applet ported to GTK4 and enabled by default |
| mozo | ✅ GTK4, launches | ✅ Xvfb smoke | ✅ | menu editor rewritten to GTK4 (`Gtk.Popover`/`DragSource`) |
| nexaris-accessibility | ✅ links | ✅ verified | ✅ n/a | Central accessibility manager (D-Bus `org.nexaris.Accessibility`); GSettings schema `org.nexaris.accessibility`; GTK4 settings dialog |
| Nexarissensors-applet | ❌ GTK3 | — | — | gated behind `install.sh --with-gtk3` |
| eom | ❌ GTK3 | — | — | blocked on GTK3-only `libpeas-gtk` + `gtk+-unix-print` |
| Nexarismedia | ❌ GTK3 | — | — | `gtk+-3.0`; tray icon needs SNI path |
| Nexarispower-manager | ❌ GTK3 | — | — | `gtk+-3.0`; policykit agent + tray pieces |

**Not ported / out of scope:** Atril → Evince/Papers; Eye of Nexaris → Loupe;
Pluma → GNOME Text Editor; Engrampa → File Roller; most Nexarisutils → modern
tools; extra applets, media tools, games → replace with existing apps.

---

## Known Wayland/X11 gaps (2026-12-05 audit)

Runtime feature gaps; none block the build.

- **Nexarispanel force-quit dialog**: ported for Wayland
  (`panel-force-quit.c`, replacing `panel-force-quit-stub.c`). Lists toplevels
  (title, app-id, pid, minimized flag) from Wayfire JSON IPC socket
  (`window-rules/list-views`, which reports a `pid` per view since wayfire
  0.8.1) and sends SIGTERM with SIGKILL escalation after 4 s. On non-Wayland
  displays it shows an error dialog. Best-effort heuristic for hung windows
  (probes `/proc/<pid>/stat` for D/Z state); userspace deadlock (state S)
  cannot be detected.
- **`_Nexaris_PANEL_ACTION`/`_GNOME_PANEL_ACTION` protocol**: X11 ClientMessage
  atoms are gone with `gdk_window_add_filter()`; `panel-action-protocol.c` now
  exports the same three actions (main menu / run dialog / kill dialog) over
  D-Bus on `org.nexaris.Panel` at `/org/nexaris/Panel/Actions`,
  interface `org.nexaris.Panel.Actions1`.
- **Panel Properties**: the GTK4 dialog uses a wider, clearer layout with
  consistent margins and a direct clear control for background images.
  External background-image setting changes now clear the chooser state as
  well as set it. The panel-size range now refreshes when monitor geometry or
  scale-factor changes, preventing stale limits after display changes.
- **Wayland panel autohide**: pointer containment now uses the panel and
  autohide-surface enter/leave state instead of comparing surface-local
  coordinates with monitor-global panel geometry.
- **Multi-monitor panel framing**: bevel placement now compares panel bounds
  against the selected monitor's origin and edges.
- **Panel background images**: the panel watches the containing directory and
  reloads its background when the selected image changes or is atomically
  replaced.
- **Panel popup stacking**: Wayfire xdg popups now follow their layer-shell
  parent's layer when it changes, keeping panel menus above the panel surface.
- **libwnck-gtk4 is X11-only**: `libwnck/util.c` requires `GDK_IS_X11_DISPLAY`;
  raw Xlib elsewhere. Nothing links it on Wayland (wncklet uses xfw-lite).
- **libNexariskbd-gtk4 keyboard visuals remain X11-only**: XKB event handling
  and status/indicator widgets use a private X connection. The GTK4 keyboard
  capplet now uses xkbregistry and GSettings; the settings daemon translates
  saved layout/variant pairs into Wayfire `xkb_layout`/`xkb_variant` options.
  The capplet settings now live in the settings-daemon schema, with one-time
  migration from the optional legacy keyboard schema. The preferences app
  starts on Wayland. A separate panel applet now displays and switches the
  active layout through Wayfire's existing IPC state query/event; the legacy
  library indicator and keyboard-drawing preview remain X11-only/unported.
- **Accessibility service coverage is partial**: the GTK4 capplet's global
  enable toggle uses `org.nexaris.accessibility`, and the settings daemon
  reflects it into `org.nexaris.interface/accessibility` while preserving
  automatic activation for screen-reader, on-screen-keyboard, and magnifier
  settings in `org.nexaris.applications-at`; accessibility media-key toggles
  and default-applications screen-reader startup now use the same schema.
  Runtime validation is pending.
  The manager/schema are present, but compositor
  integrations for magnification, colour filters, text scaling, visual alerts,
  speech notifications, and an on-screen keyboard remain unverified or
  unavailable.
- **Nexariscontrol-center mouse capplet**: without X the compositor owns input
  devices, but this compositor exposes no Wayland input-device protocol (the
  legacy MATE one is not implemented either), so the capplet receives no device
  capabilities and falls back to generic behavior. The compositor's
  `input/list-devices` IPC only reports name, type and enabled state. The
  unsupported touchpad enable/disable control is hidden on Wayland; the other
  touchpad settings continue to be sent to Wayfire. Cursor theme and size are
  now also applied through Wayfire's input configuration IPC. The settings
  daemon can discover touchpads through `input/list-devices` for media-key and
  touchpad UI presence checks. Media-key touchpad toggle/on/off actions now
  persist the touchpad-enabled setting instead of only showing OSD state.
- **caja spatial windows**: geometry autosave/window-state tracking use GTK4
  size/maximized notifications. Drop highlights use the `.drag-highlight`
  outline (`data/caja.css`), colored from `@theme_selected_bg_color`.
- **xfw-lite IPC**: frame sizes capped at 16 MiB; `\uXXXX` escapes validate hex
  digits and reject surrogates/out-of-range codepoints.
- **Wayland background fading**: repeated wallpaper changes preserve the
  current blended frame when restarting a fade, and reduced-motion settings
  finish the fade immediately instead of leaving stale timeout state.
- **Wayland background IPC discovery**: workarea queries scan the runtime
  directory for Nexaris/Wayfire sockets when the display-derived fallback name
  is unavailable.
- **Pure Wayland transition**: Wayfire disables XWayland in `[core]`, the
  session exports only Wayland session variables, and XSETTINGS is excluded
  from the settings-daemon plugin set because it exists only for X11/XWayland
  compatibility. Legacy source directories remain under audit and are not
  built by the active Wayland-only targets. Session-manager XSMP/ICE server
  support is also removed from active sources and build dependencies; D-Bus
  session clients remain supported. The session manager no longer probes X11
  libraries, compiles its X11 idle-monitor/smproxy paths, or depends on the
  unused startup-notification library.
  Settings-daemon configuration no longer probes or enables X11 libraries or
  XKB layout-switching support.
- **XSettings HiDPI detection**: monitor model references are initialized and
  released correctly during scale-factor and DPI calculations.
- **XSettings on Wayland**: when XWayland is not ready during settings-daemon
  startup, the XSETTINGS/X resources bridge retries once per second and applies
  the saved values and overrides after a connection succeeds. Startup paths
  now avoid dereferencing an unavailable XSettings manager array.

---

## Migration plan (phases)

Following the 5-phase Nexaris Desktop GTK4 Migration Plan:

| Phase | Component | Status |
| ------- | ----------- | -------- |
| Phase 0 - Preparation | GTK3 deprecation cleanup, Wayland stabilization, GDK/X11 audit | Ongoing |
| Phase 1 - Foundation | libNexaris-desktop, session-manager, Meson builds/CI | Done — links under GTK4 |
| Phase 2 - Core Shell | settings daemon, Wayfire compositor, panel + 6 applets | Done — builds/runs under Wayland |
| Phase 3 - Key Applications | Caja (in progress), Nexaristerminal (done, runtime-verified) | Partial |
| Phase 4 - Integration & Polish | libAdapta theming, packaging, dual-stack period | Partial |
| Phase 5 - Transition Period | GTK3+GTK4 simultaneous builds, migration guide | Future |

---

## Capplet GTK4 findings (per-capplet deprecation audit)

Build wiring: all capplet directories are wired into `capplets/meson.build`
and build under GTK4 (`dependency('gtk4', version: '>= 4.0.0')`,
`-include nexariscc-gtk4-compat.h` forced on every C file):
`about-me`, `accessibility/at-properties`, `appearance`, `common`,
`default-applications`, `display`, `keybindings`, `keyboard`, `mouse`,
`network`, `system-info`, `time-admin`. `windows` capplet removed (X11/marco);
`typing-break` deleted. `time-admin` ported and added 2026-12-09.

### `.ui` readiness by capplet

| Capplet | `.ui` requires gtk4 4.0 | Notes |
| --------- | ------------------------ | ------- |
| about-me | `nexaris-about-me-*.ui` (3 files) | `mate-about-me-*.ui` remain GTK3-format |
| accessibility | `at-enable-dialog.ui` | GTK4-compatible |
| appearance | `appearance.ui` (in `data/`) | GTK4 |
| default-applications | `nexaris-default-applications-properties.ui` | GTK4 |
| display | `display-capplet.ui` | GTK4; wlrandr backend plus read-only wlout fallback |
| keybindings | `nexaris-keybinding-properties.ui` | GTK4 |
| keyboard | `nexaris-keyboard-properties-*.ui` | GTK4 |
| mouse | `nexaris-mouse-properties.ui` | GTK4 |
| network | `nexaris-network-properties.ui` | GTK4 |
| system-info | `nexaris-system-info.ui` | Still `version="1.0"` (GTK3-format) |
| time-admin | `time-admin.ui` | GTK4 cleanup applied (2026-12-09) |

### Source-code deprecation findings

- **about-me**: `GdkPixbuf` API (`gdk_pixbuf_new_from_file`, `scale_simple`,
  `get_height/get_width`, loader API) deprecated; struct changed to
  `GdkTexture *texture`; `about_me_update_photo()` needs significant refactor.
- **default-applications**: `gdk_screen_get_default()` →
  `gdk_display_get_default()`; `gtk_icon_theme_get_for_screen` →
  `gtk_icon_theme_get_for_display`; `gtk_cell_renderer_pixbuf_new` →
  `gtk_cell_renderer_icon_new`.
- **network**: `GtkListStore`/`GtkCellRendererText`/`GtkTreeView` deprecated;
  need `GListStore`/`GtkDropDown`/`GtkListView` port.
- **system-info**: `.ui` still GTK3-format (`version="1.0"`); `GdkScreen`
  migration needed; `GtkStatusIcon` → `MsdStatusIcon` pattern; `.ui` updates
  needed; `main()` converted from `gtk_main()`/`gtk_main_quit()` to
  `GtkApplication` (2026-12-29).
- **mouse**: `main()` converted from `gtk_main()`/`gtk_main_quit()` to
  `GtkApplication` (2026-12-29).
- **default-applications**: `main()` converted from `gtk_main()`/`gtk_main_quit()`
  to `GtkApplication` (2026-12-29); `GtkDropDown` already used for combo boxes.
- **network**: `main()` converted from `gtk_main()`/`gtk_main_quit()` to
  `GtkApplication` (2026-12-29); still needs `GtkTreeView`/`GtkListStore` →
  `GListStore`/`GtkListView` port and `GtkStatusIcon` → `MsdStatusIcon`.
- **keyboard**: `main()` converted from `gtk_main()`/`gtk_main_quit()` to
  `GtkApplication` (2026-12-29); layout/model/options UI now uses xkbregistry
  and the Wayland settings-daemon bridge (2027-01-02).
- **at-properties** (accessibility): `main()` converted from `gtk_main()`/
  `gtk_main_quit()` to `GtkApplication` (2026-12-29); global enable now binds
  to the central `org.nexaris.accessibility` schema. Specific accessibility
  feature integrations remain incomplete.
- **caja**: `caja-connect-server-dialog-main.c` and
  `caja-file-management-properties-main.c` converted from `gtk_main()`/
  `gtk_main_quit()` to `GtkApplication` (2026-12-29).
- **Common**: `GTK_ENGINE_DIR` define references GTK3 theming engine path;
  GTK4 has no theming engines.

Recommended capplet action plan: complete time-admin verification; port
system-info (`.ui` still GTK3-format); port about-me (`about_me_update_photo()`
GdkPixbuf refactor); port default-applications (`gdk_screen_get_default()`);
port network (`GtkTreeView`/`GtkListStore` → `GListStore`/`GtkListView`).

Success criteria: all capplets compile with `-Denable-deprecation-flags=true`
→ zero new warnings; all link against `libgtk-4.so.1`; all `.ui` files carry
`<requires lib="gtk4" version="4.0"/>`.

---

## Wayfire porting (X11 → Wayland equivalents)

| X11 Feature | Wayfire/Wayland Equivalent |
| ------------- | --------------------------- |
| Display * | `wlr_compositor` / `gdk_display_get_default()` |
| Screen * | `gdk_display_get_default_screen()` |
| Window | `wl_surface` + `zwlr_foreign_toplevel_handle_v1` |
| XSync | `ext-idle-notify-v1` + wlr-idle-timer |
| XTest | wlr-input-inhibitor or gtk grab |
| XSelection | gtk clipboard + `zwlr-text-input-management-v1` |
| XKB | libxkbcommon (already used by GTK4) |
| XRandR | `wp_relative_input` + `gtk_layer_shell` |
| XRootWindow | `gdk_window_get_root_window()` |
| XGetInputFocus | `gtk_window_get_focus()` |

Coding patterns: use component-owned feature guards for optional backend code;
the session manager's `HAVE_X11` paths are disabled in this pure-Wayland build.
Use Wayland-native APIs and graceful degradation where compositor protocols are
optional.

### Phase status

- **Phase 1 (Foundation)**: session-manager wayfire integration, xfw-lite shim,
  wayfire config template — done.
- **Phase 2 (Core session)**: gsm-idle-monitor (ext-idle-notify-v1), gsm-inhibit-dialog,
  mdm (Xauthority authentication excluded), msm-gnome/gsm-util/gsm-manager/main — done.
- **Phase 3 (Panel applets)**: clock popup (layer-shell anchor reconstruction
  on the overlay layer); panel menus stay promoted while any cascaded popup is
  open, wncklet (xfw-lite shim, runtime-verified), window-menu/window-list/showdesktop — done.
- **Phase 4 (Control center + settings-daemon plugins)**: clipboard (wlr-data-control),
  xrandr→wlrandr (wlr-output-management), background (layer-shell), mouse/keyboard
  (Wayfire IPC bridge) — done. keybindings/media-keys/a11y-keyboard/xrdb/xrandr
  stay X11/compositor domain.
- **Phase 5 (File manager + applications)**: caja — done (X11 compiled out,
  Wayland desktop window/background/icon-view paths). Nexarissystem-monitor —
  still GTK3 (gtkmm not packaged for Fedora 45).

Open decision: whether to build a GSettings→wayfire.ini/IPC bridge for the
X11Only msd plugins, or accept compositor-owned configuration. The
`msd-wayfire-ipc.[ch]` bridge was built for keyboard/mouse plugins.

### Nexaris Wayfire fork — default plugin policy

The compositor is a full fork, so critical plugins are baked into the default
configuration rather than left to user config. Verified in-tree:
`foreign-toplevel` and `ext-toplevel` are both built
(`nexaris-compositor/plugins/protocols/meson.build:2`), layer-shell is core,
explicit sync (`linux-drm-syncobj`) is core, and screencopy/ext-image-capture
sources are core.

Default on: `foreign-toplevel ext-toplevel ipc vswitch decoration move resize
place grid wm-actions idle autostart command oswitch preserve-output
shortcuts-inhibit xdg-activation session-lock input-method-v1
security-context-v1 gtk-shell window-rules alpha zoom invert animate expo
scale switcher fast-switcher`.

Opt-in: `cube wobbly wrot blur simple-tile vswipe wsets extra-gestures
ipc-rules vk-color-management wayfire-shell` (the last only if wf-shell clients
are shipped). `fisheye` is not built and must not be advertised.

`nexaris-compositor/metadata/core.xml` and `nexaris-compositor.ini` are aligned
to this list; the Nexaris session template at
`nexaris-session-manager/wayfire/wayfire.ini.in` is authoritative for the
desktop (it disables `wf-shell` autostart and starts the Nexaris session). The
template currently uses `preferred_decoration_mode = client`; traditional
server-side titlebars require an explicit `server` switch plus Caja/GTK4
retesting.

Verification order: (1) dual foreign-toplevel plus the xfw-lite/panel contract,
(2) IPC contract/permissions/errors, (3) lock/idle end-to-end, (4) output
round-trips/hotplug/fractional scaling, (5) decoration SSD/CSD, input/IME,
(6) explicit sync/NVIDIA and capture, (7) eye candy/tiling/color. Caja DnD is
a Caja/GTK4 issue, separate from the compositor plugin set.

---

## Pass log (chronological, newest last)

The pass log lives in this section; newest entries first. Highlights:

- **2026-01-01**: polish/verification pass — compat-header consolidation into
  `nexaris-libs/gtk4-compat/` verified (9 components build+install clean);
  headless Wayland smoke test all scenarios PASS; fixed `GtkAlertDialog`
  misuse (`gtk_window_set_modal`/`set_transient_for` on a GObject, plus
  printf-format safety) in ge yes, multiload, netspeed, and nexarisweather
  applets; netspeed color callbacks no longer use uninitialized `GdkRGBA`.
- **2026-12-29**: compositor fork default plugin policy aligned — both
  foreign-toplevel protocols plus IPC/output/lock/IME/shortcuts protocols on by
  default; eye candy, `ipc-rules`, and `wayfire-shell` moved to opt-in;
  `fisheye` removed because it is not built. Default policy and verification
  order documented above.
- **2026-12-28**: session-manager + settings-daemon fix pass (idle-monitor
  teardown UAF, dialog-timer UAF, wayfire IPC socket timeouts,
  `gsm-util.c` invalid `close` signal connect, presence leaks,
  `discard_hash` NULL guard, `condition_monitor` leak,
  `nexaris-rr-labeler.c` draw→overlay restructure,
  `nexaris-desktop-item.c` display variable fix); panel wncklet fix pass
  (xfw-lite finalize UAF, tasklist deferred-finalize double-unref);
  panel remaining-applets fix pass (notification-area async UAF, clock
  set-time UAF, calendar idle refs, fish disposed flag); nexaris-menus UAF fix
  (menu_layout_invoke_monitors); nexaris-master (caja) lifetime fix pass
  (icon-container destroy→finalize cleanup, GSettings swapped-signal
  hardening); Wayland media keys helper; caja extension menu items restored;
  nexaris-terminal lifetime fix pass; nexaris-control-center lifetime fix
  pass (embedded-page UAF, thumbnail cancel, theme-change unregister,
  idle tracking); nexaris-weather-gtk4 lifetime fix pass (WeatherInfo
  refcount).
- **2026-12-27**: notification-daemon panel applet GTK4 port + crash/warning
  fix pass; Caja extension menu items (`caja_action_from_menu_item`
  implemented on compat GtkAction→GSimpleAction bridge); essential panel
  applets validated (headless Wayfire session).
- **2026-12-26**: Caja GTK4 visibility fix (`show_widget_recursive()` in
  caja-actions base-window.c and caja-query-editor.c).
- **2026-12-19**: screensaver/lock removal from build.
- **2026-12-15**: blank-desktop session-launch fixes (wayfire.ini template
  resolution, settings-daemon autostart `.desktop`, Caja `.desktop` Exec,
  test script desktop naming).
- **2026-12-14**: deprecation elimination waves A/B/C + combo/render ports
  (style context, X11 opt-in, dialogs/io).
- **2026-12-13**: install.sh hardening + env-script restore; full-tree
  verification + deprecation containment (20 built, 0 skipped, 0 failed;
  warnings 5,122→2,155; deprecated-API 4,831→1,858).
- **2026-12-09**: Caja DnD audit + fixes; screen-lock path verification;
  caja extensions completed + login-path verification; time-admin capplet
  GTK4 port.
- **2026-12-08**: Caja standalone Wayland runtime smoke test; headless
  Wayland session recheck; Caja extension GTK4 progress.
- **2026-12-07**: workspace audit + cleanup pass (Nexariscalc deleted,
  screensaver Meson port functional with PAM auth fix, install.sh dry-run
  verified).
- **2026-12-06**: workspace-wide GTK4 port pass (all buildable components
  verified); msd Wayfire IPC bridge + clipboard gating fix;
  wayfire-porting-plan.md reconciliation; notification-daemon panel applet
  GTK4 port; session-manager + panel action protocol + force-quit on Wayland.
- **2026-12-04**: X11-support removal pass (panel, session-manager,
  settings-daemon, desktop build without X11 backend); marco removed from
  workspace; GTK3 dependency removal pass; test-session log noise fixes.
- **2026-12-03**: caja headless cage smoke test; caja widget *_event signal
  port; caja icon attributes + drag sources; caja desktop window + wallpaper
  on Wayland; caja menu/UI-manager + warning cleanup; caja accelerators +
  list-view selection; caja GtkTreeView css-node assertion workaround;
  caja clipboard copy/cut/paste fix; caja X11 removal completed;
  workspace audit fixes.
- **2026-12-02**: X11→Wayland hardening pass (caja + terminal).
- **2026-12-31**: bugfix pass on GTK4-ported code: caja eject-icon scale factor uses the sidebar widget scale instead of the removed GTK3 root window; OSK `cancel_key_repeat` matches the `destroy` signal signature; terminal right-click popup translated into window coordinates, paste-confirmation data released on close-without-button, copied text trimmed without a clipboard round-trip race, Find dialog reference released on window close.
- **2027-01-02**: GTK4 dialog/accessibility pass: authentication, user-share error, session fatal-error, terminal search, and Caja timed-wait dialogs now use comfortable content padding and resizable/destroy-with-parent defaults. Added label/mnemonic relationships or accessible names across Caja, panel, terminal, applets, control center, OSK, weather, and caja-actions forms; restored keyboard focus on 65 interactive Builder controls and repaired malformed Caja-Actions icon-chooser Builder markup. All 65 GTK4-scope Builder files parse, and the selected 11 components build and test through `install.sh --no-install`.
- **2027-01-02**: panel's default and installer Meson options now explicitly
  disable X11. The targeted `install.sh --no-deps --no-install --only
  nexaris-panel` build/test reports Wayland enabled, X11/XRandR disabled, and
  passes its desktop-file test.
- **2027-01-02**: keyboard capplet layout/model/options UI moved off
  libxklavier to xkbregistry and the settings-daemon-owned GSettings schema;
  legacy values migrate when the old schema is installed. Settings-daemon IPC
  separates `layout<TAB>variant` entries into Wayfire `xkb_layout` and
  `xkb_variant`. The keyboard target builds and launches on Wayland; runtime UI
  preview remains absent. Accessibility's global enable toggle now uses the
  central accessibility schema; compositor feature integrations remain partial.
- **2027-01-02**: added a Wayland-only Wncklet keyboard-layout applet. It
  tracks the compositor's existing keyboard state/event IPC and switches
  layouts through `wayfire/set-keyboard-state`. The panel build and desktop
  validation pass; live applet runtime validation is pending.
- **2027-01-02**: the settings-daemon accessibility plugin now bridges the
  central accessibility `enable` setting to toolkit accessibility while
  retaining the existing screen-reader/on-screen-keyboard auto-enable behavior.
  The targeted build passes; runtime validation is pending.
- **2026-11-30**: caja icon-container input pass; caja GtkMenu compat layer;
  caja-actions base-window `show_widget_recursive` visibility fix.
- **2026-11-29**: current-tree verification (make clean, make check passes);
  nexaris-terminal libegg/SM-client GTK4 port.
- **2026-11-28**: marco GTK4 build links + runtime-verified as WM on X11.
- **2026-11-25**: libNexarisweather deprecation cleanup complete.
- **Earlier**: panel menu bar port, screenshot bindings (swappy),
  control-center Wayland port (X11 removed), control-center empty under
  non-Nexaris sessions, capplet launches + embedded appearance page,
  Nexarispanel porting pass, libNexarisweather real GTK4 port,
  GTK4 theme/greeter styling validation.

---

## Remaining work (prioritized)

### Critical (must fix for real session use)

1. Verify Wayland screen locking with PAM authentication and suspend/lock
   behavior (`swaylock` is an optional external client; not installed by core).
2. Test on real DRM seat (hardware).

### High (core workflows verification)

1. Caja GTK4 DnD live session testing.
2. Nexariscontrol-center unported capplets (system-info, network,
   default-applications, about-me remaining refactors).
3. Real-DRM (non-cage-nested) Wayland session test.

### Medium (completeness and repeatability)

1. Repeat headless Wayland smoke test.
2. Repeat visible nested Wayland smoke test.
3. Finish GTK4 Caja extensions verification (share, sendto, gksu,
   audio-video-properties remaining).
4. Verify installation and login integration (real DM on real GPU/DRM).
5. Document GTK3/X11-only app and feature replacements.

### Low (documentation and minor fixes)

1. Benign critical warnings cleanup.
2. `stage/usr/local` duplicate tree cleanup; stale staged binaries.
3. ~10 GTK4 TODOs in `caja-icon-dnd.c` (XDS direct-save, drag-icon,
   drop-finish paths).

### Still GTK3 — not yet ported

The GTK3 applications listed here are not present in this workspace and are
not in `install.sh`'s 29-project build list. Porting them requires restoring
their source trees or choosing external replacements; this checkout cannot
produce Wayland builds for those missing sources.

- eom (~35.6k C; libpeas-gtk blocker), Nexarismedia (~14.7k C), Nexarispower-manager (~22.6k C),
  nexaris-sensors-applet (~8.5k C), Nexarisindicator-applet (GTK3-only
  indicator stack; no GTK4 equivalent), Nexarissystem-monitor (gtkmm not
  packaged), Nexarisnetbook (libfakekey/libwnck/XTest X11-only).

---

## Build, test, and development commands

This workspace targets **Fedora (dnf)**. The supported path is `install.sh`,
which installs dependencies, builds every component in order with Meson, runs
tests, and installs into `stage/` or a prefix:

```bash
./install.sh --dry-run          # preview commands
./install.sh                    # full build + install to /usr (needs root)
sudo ./install.sh --prefix=$PWD/stage/usr   # staged install
```

Per-component builds use Meson directly:

```bash
cd nexaris-panel
meson setup builddir --prefix=/usr
meson compile -C builddir
meson test -C builddir
meson install -C builddir
```

Components still on autotools use `./autogen.sh && make && sudo make install`.
After building, `source ./nexaris-env.sh` to use the staged install, and
`./test-wayland-session.sh [--nested]` to smoke-test a Wayland session.

Test coverage is thin: nexaris-weather-gtk4, nexaris-desktop, nexaris-menus,
nexaris-terminal, and nexaris-control-center (display tests only) define Meson
tests. nexaris-panel, nexaris-session-manager, libwnck-gtk4, and
nexaris-kbd-gtk4 have no Meson tests yet.

---

## Coding style & naming conventions

- **automake** default settings via Makefile.am
- **meson** warning_level=1, buildtype=debugoptimized
- **c_std=gnu11** (marco, historical), **c_std=c11** (others)
- Indentation: 4 spaces (standard C style)
- Variable naming: lowercase_with_underscores
- No specific formatter config; rely on consistent style
- No strict type checking beyond GCC warnings

---

## Commit & pull request guidelines

Commit message conventions:

```text
feat:     new feature
fix:      bug fix
port:     GTK3 to GTK4 port
doc:      documentation update
deps:     dependency update
refactor: code refactoring
```

Pull request requirements:

- Code follows Nexaris conventions
- GTK3 deprecation flags enabled if not ported yet
- Wayland compatibility considered
- Theming compatibility noted (libAdapta)
- No API breakage without version bump
- Tests pass (`make check` / `meson test`)
- NEWS entry added for user-visible changes

---

## libAdapta & theming

**libAdapta** (XApp soft-fork of libadwaita, based on 1.5) is the practical way
to get proper theming for GTK4/libadwaita apps on non-GNOME desktops including
Nexaris.

- Same widgets and default look as libadwaita
- Adds real theme support: looks for a `libadapta-1.5` directory inside the
  active GTK theme and uses those stylesheets + correct window controls
- Falls back to the normal Adwaita look if the theme has no libAdapta support
- Includes a compatibility header so most code can switch between libadwaita
  and libAdapta with almost no changes
- Repository: <https://github.com/xapp-project/libadapta>

Theme requirements: themes need a `libadapta-*` subdirectory for proper
theming. During transition, themes should ship both classic GTK3 and GTK4/
libAdapta variants. Prefer traditional titlebars + window controls over forced
header-bar styling.

The theme package contains 20 themed directories: 14 indexed desktop themes
(13 full GTK4 themes plus HighContrastInverse, which is GTK2-only) and 6
metacity border variants. The 13 full GTK4 themes provide
`gtk-4.0/libadapta-1.5/{general,other,border}.css` and a native
`gtk-4.0/gtk.css` entry point. YaruGreen and YaruOk remain full native GTK4
themes; the other 11 define the six palette variables and import the shared
libAdapta stylesheets.

Validation commands:

```sh
python3 nexaris-themes/desktop-themes/validate-theme-css.py --gtk-version 4
python3 nexaris-themes/desktop-themes/validate-theme-css.py --gtk-version 3
```

---

## Nested git repositories (NOT tracked by this repo)

These directories are separate git checkouts, excluded via `.gitignore`,
and are **absent from a fresh clone**. Their origin URLs point at
`github.com/nexaris-desktop/*`, which currently returns 404 — **the only
copy of this work is local**. Do not delete these directories.

- `nexaris-menus/`, `nexaris-control-center/` — built by `install.sh` but
  live only on this machine
- `nexaris-master/nexaris-submodules/`,
  `nexaris-session-manager/nexaris-submodules/`,
  `nexaris-panel/nexaris-panel/nexaris-submodules/`,
  `nexaris-terminal/subprojects/nexaris-submodules/` — shared libegg/
  egg-smclient submodules
- everything under `nexaris-repos/` — archived upstream MATE/Wayfire
  reference checkouts (incl. `libraries/libwnck-gtk4`)

---
