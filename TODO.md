# Nexaris Wayland Desktop TODO

Prioritized follow-up work for making the GTK4/Wayland desktop dependable for
regular use. See [GTK4_Porting_Status.md](./GTK4_Porting_Status.md) for the
verified component status and known limitations.

## Critical: safe, real-session use

- [x] ~~**Verify screen locking on a real installation.**~~ Obsolete:
  the Nexaris screensaver/lock components were removed (2026-12-19);
  GDM is the sole login screen and no in-session lock exists. If lock
  is wanted later, use xscreensaver or a new ext-session-lock client.
- [ ] **Test on a real DRM seat.** Boot the Wayfire/Nexaris session on hardware
  and verify display output, graphics, keyboard, mouse, suspend/resume, logout,
  and reboot. Keep a working recovery path (TTY or SSH) and test with a
  non-critical account before relying on the session.
  - [ ] Confirm login and display output.
  - [ ] Check keyboard, mouse, workspaces, panel, Caja, and terminal.
  - [ ] ~~Test screen lock/unlock~~ (no lock component; see above)
- [x] **Resolve Caja runtime-status discrepancies.** A 40-second standalone
  headless Cage smoke test stayed alive without a Caja crash or GTK critical.
  Full desktop and file-operation workflows remain unverified; see
  [GTK4_Porting_Status.md](./GTK4_Porting_Status.md).

## High: complete core desktop workflows

- [ ] **Finish and verify Caja's GTK4 interactions:** navigation, file
  operations, dialogs, drag-and-drop, desktop icons, and wallpaper in a live
  session.
  - [x] Current Caja sources build; `make check` passes. A GTK4 async drop
    destination exists in the places sidebar, but interactive drag-and-drop
    still needs a live test.
- [x] **Nexaristerminal Wayland regressions investigated (2026-12-27):**
  grid-size handling, menus, accelerators, tabs, and drag-and-drop are
  ported and runtime-verified. The two remaining "regressions" — resize
  snapping to character cells (old geometry hints) and window-position
  restore — are inherent GTK4/Wayland limits (no
  `gtk_window_set_geometry_hints`/`gtk_window_move`, compositor decides
  placement); `--geometry` restores size only. Documented in
  [GTK4_Porting_Status.md](./GTK4_Porting_Status.md) → "Nexaristerminal —
  Wayland resize/geometry limits".
- [x] **Validate essential panel behavior (2026-12-27):** main menu, window
  list, workspace switching, notification area, clock, and show-desktop
  verified in a headless Wayfire session — all six layout objects materialize,
  the in-process applet modules (`libclock/wnck/notification-area-applet.so`)
  map into the panel, the notification area owns
  `org.kde.StatusNotifierWatcher`, `vswitch/set-workspace` and
  `wm-actions/toggle_showdesktop` work over the IPC, and there are no
  applet/panel warnings. Headless only (no visual rendering); see
  [GTK4_Porting_Status.md](./GTK4_Porting_Status.md) → "Essential panel
  applets validated".
- [ ] **Verify settings integration.** Test display settings and document
  keyboard, shortcut, and input settings that must be configured in Wayfire.

## Medium: improve completeness and repeatability

- [x] **Finish the GTK4 Caja extensions** and verify their installation and
  loading. The source tree is present at `nexaris-extensions/`.
  - [x] Port the `open-terminal` configuration UI and build that module
    against the staged GTK4 libraries with GTK deprecations disabled.
  - [x] Install the module into the staged prefix; its shared-library
    dependencies resolve.
  - [x] Confirm `wallpaper` and `xattr-tags` already build against GTK4 with
    deprecated GTK APIs disabled, and stage both modules.
  - [x] Port image-converter dialogs to GTK4, build with deprecated GTK APIs
    disabled, and stage the module.
  - [x] Verify the extension menu items and behavior in Caja: all modules load
    under GTK4/Wayland and initialize cleanly. The extension
    context-menu/toolbar items were being dropped by the stubbed
    `caja_action_from_menu_item`; implemented it (and the toolbar variant) on
    the compat GtkAction bridge so the items reach `gtk_ui_manager_add_ui`
    (2026-12-27). The modules carry no remaining GTK3 deprecations.
- [ ] **Verify installation and login integration:** confirm a clean install
  offers the Nexaris Wayland session and starts the expected services. The staged
  session entry, launcher, and Wayfire config exist; clean-install and
  display-manager login remain unverified. The staged launcher is generated
  with the staged prefix; test real installs with the configured install
  prefix, not by relocating staged files.
- [x] **Repeat the headless Wayland session smoke test.** Wayfire, the Nexaris
  session, panel, settings daemon, and Caja remained running through the
  90-second test; see [GTK4_Porting_Status.md](./GTK4_Porting_Status.md).
- [ ] **Repeat the visible nested Wayland smoke test** after core changes and
  verify interactive workflows.
- [ ] **Document GTK3/X11-only app and feature replacements** and keep the
  status document aligned with actual test results.

## High: Wayland Protocol Expansion (Wayfire-based)

The Nexaris Wayland desktop builds on Wayfire 0.10.1 (wlroots-0.19.3)
installed from Fedora RPMs under `local-rpms/usr`. No Wayfire source tree
exists in the workspace (`nexaris-repos/wayfire-integration` is an empty
`.git` shell), so all protocol gaps must be closed by upgrading Wayfire or
enabling existing plugins — not by forking compositor code.

- [x] **Audit target protocol list against installed Wayfire 0.10.1/0.11.0.** Done:
  Wayfire 0.10.1 advertises 8 of 14 target protocols at runtime
  (`audit-results/wayfire-runtime.txt`). Wayfire 0.11.0 (built from source)
  adds `ext_image_copy_capture_manager_v1`, `wp_linux_drm_syncobj_manager_v1`,
  `wp_security_context_manager_v1`, `ext_session_lock_manager_v1` — all
  verified via `wayland-info`. Tablet (Wacom pen) seen at runtime.
  Only remaining gap: `zwp_input_method_v2` (still only v1).
- [x] **Enable `session-lock` plugin** in `nexaris-session-manager/wayfire/wayfire.ini.in`
  to advertise `ext_session_lock_v1`. The `libsession-lock.so` plugin ships
  with 0.10.1 but was not in the enabled `plugins =` list. Added `session-lock`
  and `vk-color-management` to the plugin list (2026-12-28). Rebuilt
  `nexaris-session-manager`; generated `wayfire.ini` regenerated via meson
  `configure_file`. Verified by `./test-wayland-session.sh --test all` —
  session boots, all core scenarios (workspaces, caja, terminal,
  control-center) pass.
- [x] **Enable `vk-color-management` plugin** in wayfire.ini.in to advertise
  `wp_color_management_v1`. The `.so` ships with 0.10.1 but was not enabled.
  Done together with `session-lock` above.
- [x] **Re-run `./test-wayland-session.sh --test all`** after enabling plugins.
  Session boots successfully with both plugins loaded. Core scenarios pass.
  `gtk4-apps` scenario shows one pre-existing failure: `nexaris-at-properties`
  crashes on missing UI resource `/org/nexaris/mcc/accessibility/at/at-enable-dialog.ui`
  — unrelated to protocol changes.
- [x] **Build Wayfire 0.11.0 from source.** Cloned v0.11.0 tag, installed
  dependencies (wlroots-devel 0.20.2, libinput-devel, glm-devel, cmake,
  cmake-data, libevdev, rhash, jsoncpp, and wlroots dep devels) into
  `local-rpms/`. Built successfully (563/563 targets) with
  `use_system_wlroots=enabled`, installed to `stage/usr/`. Wayfire 0.11.0
  adds `security-context-v1` plugin (new) plus `ext-toplevel` and `kde-appmenu`.
  `session-lock` and `vk-color-management` plugins still present.
- [x] **Runtime protocol introspection of Wayfire 0.11.0.** Verified via
  `wayland-info` against a running 0.11.0 session. 13 of 14 target
  protocols now advertised: `ext_image_copy_capture_manager_v1` (v1),
  `wp_linux_drm_syncobj_manager_v1` (v1), `wp_security_context_manager_v1`
  (v1), `ext_session_lock_manager_v1` (v1) are all NEW in 0.11.0.
  `wp_color_management_v1` is NOT advertised in headless (renderer lacks
  color transform support); `wp_color_representation_manager_v1` (v1) is.
  Only remaining gap: `zwp_input_method_v2` (still only v1).
- [x] **Resolve `zwp_input_method_v2` gap.** Wayfire master (post-0.11)
  supports `zwp_input_method_v2` via the `enable_input_method_v2` workaround
  option (default: false). Wayfire 0.11.0 does NOT include this. Options:
  (a) upgrade to Wayfire master to gain v2 support, (b) keep v1 which
  covers most input method clients (Fcitx5 works with v1). Recommendation:
  stay on 0.11.0 with v1 unless a specific client requires v2; v2 can be
  enabled by switching to master and setting `enable_input_method_v2 = true`
  in `[workarounds]`.
- [ ] **Verify color management on real hardware.** `wp_color_management_v1`
  requires renderer color transform support (unavailable in headless).
  Test on DRM backend with Intel GPU. `vk-color-management` plugin may
  provide VK-based color management as fallback.
- [x] **Confirm no duplicate protocols.** Verified: Nexaris uses Wayfire's
  protocol implementations exclusively (session-lock, security-context-v1,
  vk-color-management, foreign-toplevel, ext-image-copy-capture, etc.).
  No compositor code was reimplemented inside Nexaris. Wayfire remains
  the sole compositor; Nexaris owns only its desktop shell and services.
