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

- [ ] **Finish the GTK4 Caja extensions** and verify their installation and
  loading. The source tree is present at `caja-extensions-master/`.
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
