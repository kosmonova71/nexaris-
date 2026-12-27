# Nexaris GTK4 to Wayfire Porting Plan

## Overview

This plan outlines steps to port Nexaris's X11-dependent components to work with Wayfire as the Wayland compositor.

## Current State

### What's Already Working
- Nexarissession-manager supports wayfire as default compositor
- startNexariswayland.in launches wayfire for Nexaris Wayland sessions
- wayfire.ini.template with Nexaris-specific configuration
- xfw-lite shim provides libxfce4windowing API for wncklet applets over zwlr-foreign-toplevel-management

### What Needs Porting
Many components have X11-specific code gated by GDK_WINDOWING_X11 or HAVE_X11.

## Phase 1: Foundation (Already Done)
- [x] Session manager wayfire integration
- [x] xfw-lite shim for wncklet applets
- [x] wayfire configuration template

## Phase 2: Core Session Components — DONE (verified 2026-12-06)

### gsm-idle-monitor.c — DONE
- Wayland backend via ext-idle-notify-v1 (input-idle variant on v2)
  was already implemented; XSync path remains only under
  `GDK_WINDOWING_X11` for X11 sessions.
- Fixed: `gs_idle_monitor_init()` no longer opens a Wayland
  connection unconditionally (the constructor owns backend selection),
  removing a leaked `wl_display` on Wayland and a pointless connection
  on X11; `wl_source_id` is cleared on dispatch failure; added the
  missing `<gdk/wayland/gdkwayland.h>` include for
  `GDK_IS_WAYLAND_DISPLAY`.

### gsm-inhibit-dialog.c — DONE
- Pure GTK dialog; the XRender window-snapshot path is already
  disabled (`have_xrender` hardcoded FALSE) and has no Wayland
  equivalent without a compositor screencopy protocol — inhibitors
  fall back to desktop-file icons. No X11 positioning code exists;
  GtkDialog placement is compositor-handled.

### mdm.c — DONE (X11-only by design)
- Xauthority cookie auth is inherently X11; on Wayland
  `mdm_authenticate_connection()` returns FALSE and MDM features
  (logout-action query, FLEXI_XSERVER) are unavailable, which is
  correct — MDM manages X sessions, not Wayland ones.

### msm-gnome.c / gsm-util.c / gsm-manager.c / main.c — DONE
- GNOME_SM_PROXY window trick is X11-only and correctly skipped on
  Wayland; keyring compat still starts. Session manager already has
  extensive `gsm_util_session_is_wayland()` handling (phase timeouts,
  autostart, required-component skipping, DISPLAY/WAYLAND_DISPLAY
  fixup, stale-session recovery).

## Phase 3: Panel Applets Porting — DONE (verified 2026-12-06)

### clock/applet.c — DONE
- `position_calendar_popup()` has a full Wayland branch using
  gtk4-layer-shell anchor/margin reconstruction of the panel rect;
  X11 branch (XTranslateCoordinates + XMoveWindow) only compiles under
  `HAVE_X11 && GDK_WINDOWING_X11`.

### stickynotes/ — N/A for the Wayland session
- Lives in Nexarisapplets-master, still GTK3; not part of the GTK4
  panel build. Its `GDK_IS_X11_DISPLAY` early-return is correct until
  the applets package itself is ported.

### wncklet/ — DONE, runtime-verified
- Wayland backend via in-tree `xfw-lite` shim
  (zwlr-foreign-toplevel-management + wayfire JSON IPC for
  workspaces); `WNCKLET_HAVE_WAYLAND` gates the build. window-list,
  window-menu, workspace-switcher, showdesktop all have
  `GDK_IS_WAYLAND_DISPLAY` branches; remaining `HAVE_X11` blocks are
  the libwnck X11 path which is bypassed on Wayland.

### window-menu, window-list, showdesktop — DONE
- All route through the wncklet Wayland backend; no direct X11 calls
  remain on the Wayland path.

## Phase 4: Control Center Capplets + settings-daemon plugins

### clipboard — DONE
- `msd-clipboard-manager-wayland.c` implements the clipboard over
  wlr-data-control-unstable-v1 (+ ext-data-control-v1); manager
  dispatches on `GDK_IS_WAYLAND_DISPLAY`.
- `msd-clipboard-manager.c` X11 code is now fully `#ifdef
  GDK_WINDOWING_X11`-gated and `xutils.c/h` build only under
  `GTK4_X11`, so the plugin compiles on Wayland-only GTK4 builds;
  `plugins/Makefile.am` builds it when `GTK4_X11` **or** `BUILD_WAYLAND`.

### xrandr → wlrandr — DONE
- `plugins/wlrandr/` is a `WaylandOnly=true` plugin using
  wlr-output-management-unstable-v1; xrandr plugin stays `X11Only`.

### background — DONE (bonus, not in original plan)
- `msd-background-manager-wayland.c` draws the desktop background via
  gtk4-layer-shell + wlr-layer-shell surfaces.

### mouse / keyboard — DONE via Wayfire IPC bridge
- New shared helper `plugins/common/msd-wayfire-ipc.[ch]`: locates the
  `wayfire-*.socket` in `$XDG_RUNTIME_DIR` and speaks the length-
  prefixed JSON IPC (`wayfire/get-config-option`,
  `wayfire/set-config-options` — flat option map, verified live).
- **keyboard** plugin no longer `X11Only`: on non-X11 displays it
  pushes `org.nexaris.peripherals-keyboard` (repeat/rate/delay,
  numlock default state) plus `org.nexaris.peripherals-keyboard-xkb.kbd`
  (layouts/options/model → `input/xkb_*`) to wayfire `input/*`
  options on start and on every GSettings change. X11 path
  unchanged. Builds without the GTK4 X11 backend.
- **mouse** plugin no longer `X11Only` (still needs `GTK4_X11` at
  build time for its XInput code): on Wayland it maps
  `org.nexaris.peripherals-mouse`/`touchpad` onto wayfire `input/*`
  options — left-handed/middle-emulation, mouse/touchpad natural
  scroll, accel speed (`motion-acceleration` 1–10 → libinput
  [-1,1], same formula as the X11 path), accel profile, tap-to-click,
  disable-while-typing, scroll_method, click_method, cursor_size.
  Unmapped keys (locate-pointer, tap-button-*, touchpad-enabled,
  cursor-theme, double-click, drag/motion-threshold) are skipped.
- IPC sets are runtime-only, but that is sufficient: msd reapplies
  all settings at every session start and GSettings remains the
  persistent store.

### keybindings / media-keys / a11y-keyboard / xrdb / xrandr — X11Only, compositor domain
- These plugins stay `X11Only=true` / X11-build-gated: global
  keybindings, media keys, and sticky/slow/bounce keys have no
  client-side Wayland protocol, and xrdb/Xresources are meaningless
  without X. Wayfire equivalents live in wayfire.ini (`[command]`
  bindings, `[input]` options) or are N/A.
- **media-keys — Wayland path DONE (2026-12-27)**: the msd media-keys
  plugin stays X11Only, but `wayfire.ini.in` now binds the volume /
  brightness / playback keys to the `wayfire/nexaris-media-keys`
  helper (wpctl/pactl/amixer, brightnessctl//sys, playerctl). Note
  Wayfire names keys by their Linux input-event code (e.g.
  `KEY_VOLUMEUP`), not by XKB keysym names (`XF86AudioRaiseVolume`).
- xsettings is already dual-pathed (XSettings over XWayland only).
## Phase 5: File Manager and Applications — mostly DONE (verified 2026-12-06)

### caja — DONE
- Built with `GDK_WINDOWING_X11` `#undef`'d in every file that touches
  it, so all X11 code compiles out; Wayland paths exist for the
  desktop window (`caja-desktop-window.c` wayland section),
  background dialog (`fm-desktop-wayland-bg-dialog.c`), and icon-view
  screen geometry. Remaining `#ifdef GDK_WINDOWING_X11` blocks are
  dead code on this build. DnD highlight uses a hardcoded color
  (cosmetic TODO).

### caja-application.c / caja-desktop-window.c X11 atoms — DONE
- X11 selection/atom code is compiled out; Wayland equivalents in
  place.

### Nexarissystem-monitor — still GTK3 (not an X11-port issue)
- libwnck-gtk4 exists but is X11-only; system-monitor itself remains
  GTK3-era source. Porting it is a GTK4 port task, tracked in
  GTK4_Porting_Status.md, not this plan.

## Phase 6: Theme and Decorative Elements

### marco-themes/ — legacy, N/A
- xfwm4 themes are decoration assets only; the compositor is Wayfire
  with client-side decoration preferred (`preferred_decoration_mode =
  client` in wayfire.ini). No functional port needed.

### libAdapta integration — PARTIAL
- GTK4 apps theme via libadapta-1.5 theme dirs when present; falls
  back to Adwaita. `preferred_decoration_mode = client` means GTK
  headerbars/CSD are used — verify Nexaris prefers traditional
  titlebars where apps support it.

### xrandr capplet — covered by wlrandr (Phase 4)
- `capplets/display/xrandr-capplet.c` hands off to the wlrandr backend
  on Wayland displays (line ~2633).
- Replace X11 auth with seat/kbd input management — N/A, covered by
  compositor.
## Technical Details

### X11-to-Wayfire Equivalents

| X11 Feature | Wayfire/Wayland Equivalent |
|------------|---------------------------|
| Display * | wlr_compositor / gdk_display_get_default() |
| Screen * | gdk_display_get_default_screen() |
| Window | wl_surface + zwlr_foreign_toplevel_handle_v1 |
| XSync | ext-idle-notify-v1 + wlr-idle-timer |
| XTest | wlr-input-inhibitor or gtk grab |
| XSelection | gtk clipboard + zwlr-text-input-management-v1 |
| XKB | libxkbcommon (already used by GTK4) |
| XRandR | wp_relative_input + gtk_layer_shell |
| XRootWindow | gdk_window_get_root_window() |
| XGetInputFocus | gtk_window_get_focus() |

### Coding Patterns to Follow

1. Conditional compilation: Keep #ifdef GDK_WINDOWING_X11 with #ifdef GDK_WINDOWING_WAYLAND counterparts
## Dependencies to Address

1. wayland-protocols - Already referenced in configure.ac
2. libxkbcommon - Already dependency of GTK4
3. libinput - For input device management
4. libseat - For session management (optional, systemd logind alternative)
5. wlr-layer-shell-ng - For dialog windows (if not using gtk-layer-shell)
6. gtk-layer-shell - Preferred for Nexaris dialogs

## Risks and Mitigations

| Risk | Mitigation |
|------|-----------|
| Breaking X11 builds | Keep #ifdef GDK_WINDOWING_X11 extensively; test both paths |
| Feature loss on Wayland | Prioritize core features; document X11-only limitations |
| Theme inconsistencies | Test with multiple GTK4/themes; use libAdapta as bridge |
| Performance regression | Profile X11 vs Wayland paths; optimize as needed |

## Next Steps

1. ~~Decide Phase 4 direction~~ — resolved: keyboard/mouse bridged to
   Wayfire IPC; keybindings/media-keys/a11y-keyboard/xrdb stay
   compositor/X11 domain.
2. GTK3→GTK4 ports for the remaining apps (system-monitor,
   power-manager, notification-daemon, sensors-applet, eom, etc.) —
   tracked in GTK4_Porting_Status.md, prerequisite for any Wayland
   work in them.
3. libwnck-gtk4 / libNexariskbd-gtk4 stay X11-only unless a Wayland
   consumer appears (wncklet uses xfw-lite instead).
4. Test full session on Wayfire after each change.
5. Iterate and fix remaining issues
2. Graceful degradation: On Wayland, use alternative implementations; on X11, keep original code
3. Configuration flags: Add --enable-wayland / --disable-wayland meson options where needed
4. Error handling: Return FALSE/NULL with clear messages when X11 features aren't available on Wayland

### Testing Checklist

- [x] Build all components with --enable-deprecations
- [x] Test session startup with wayfire compositor
- [x] Verify panel applets render correctly on Wayland
- [x] Test window management (move, resize, toggle, workspace switch)
- [ ] Test control panel capplets (mouse, keyboard, display)
- [x] Verify clipboard operations work (wlr-data-control)
- [ ] Test screensaver/inhibit functionality (ext-session-lock path exists; runtime-verify)
- [ ] Check theming with libAdapta
- Use libinput or wlr-input-device for input grabbing
- Replace X11/Xauth.h with Wayland session management
