# Nexaris

Nexaris is a GTK4/Wayland desktop environment for Linux — a Mate-derived
environment migrated to modern GTK4, using the Wayfire compositor and
libAdapta for theming traditional (non-GNOME) desktops.

The workspace contains the full component set: panel and applets,
session manager, settings daemon, control center, file manager (Caja),
terminal, notification daemon, and supporting libraries — ported from
GTK3 to GTK4.

## Status

The GTK4 port is substantially complete and actively built by
`install.sh`. `GTK4_Porting.md` is the authoritative per-component
status — trust it over any other document.

- **Core shell builds and runs under GTK4/Wayland**: libNexaris-desktop,
  Nexarissession-manager, Nexarispanel (+ clock/notification-area/wncklet
  applets), Nexarissettings-daemon, Nexaristerminal, caja, and the GTK4-native
  control-center capplets all link and run in headless/nested Wayfire sessions.
- **marco removed** from the workspace (2026-12-04); the project targets
  Wayland-only (Wayfire compositor; X11/XWayland being dropped).
- **GTK3 dependency removal complete** (2026-12-04): nothing in `stage/`
  links `libgtk-3` anymore.
- **Screensaver/lock removed from the build** (2026-12-19): GDM is the sole
  login screen and there is no in-session lock client; lock entries fall back
  to xscreensaver.

## Building

Target platform: **Fedora (dnf)**.

Prerequisites for the supported build path are installed automatically by
`install.sh` through `dnf`; run it as a regular user for a staged build or
with the appropriate privileges for a system-wide install.

```bash
./install.sh --dry-run   # preview the build
./install.sh             # build + install everything to /usr
sudo ./install.sh --prefix=$PWD/stage/usr   # staged install instead
```

`install.sh` installs dependencies, builds all components in dependency
order with Meson, runs tests, and installs into a prefix. Useful flags:
`--only <project>`, `--no-tests`, `--no-install`, `--no-deps`,
`--keep-going`, `--list`, and `--wipe`. Run `./install.sh --help` for the
full list.

After building:

```bash
source ./nexaris-env.sh          # PATH/pkg-config for the staged install
./test-wayland-session.sh        # smoke-test a Wayland session
```

Use `./install.sh --list` to show the 29-project build matrix in dependency
order. `--only` builds a selected subset without rebuilding dependencies,
so dependencies must already be installed for the selected prefix.

## Repository layout

- Component directories at the root map 1:1 to `install.sh` project
  names (a few historical `-master` names remain via `project_dirs`
  aliases — see `install.sh`).
- `AGENTS.md` — contributor/agent guide: conventions, build commands,
  project map, coding style.
- `GTK4_Porting.md` — verified build/port status per component; the
  single source of truth for porting status.
- `install.sh` — builds all GTK4 components in dependency order
  (Fedora/dnf). The `projects=` array is the authoritative project list.

> **Note:** `nexaris-menus/`, `nexaris-control-center/`, the
> `nexaris-submodules/` checkouts, and `nexaris-repos/` are nested git
> repositories that are **not tracked** by this repository. They exist
> only in this workspace until they are re-hosted — a fresh clone will
> not contain them. Their origin URLs point at
> `github.com/nexaris-desktop/*`, which currently returns 404 — **the
> only copy of this work is local**. Do not delete these directories.

## libAdapta theming

**libAdapta** (XApp soft-fork of libadwaita, based on 1.5) is the
theming bridge for GTK4/libadwaita apps on non-GNOME desktops including
Nexaris. Themes ship a `libadapta-1.5` subdirectory with stylesheets and
window controls, falling back to Adwaita when unsupported. See
`AGENTS.md` → "libAdapta & Theming" and `GTK4_Porting.md` →
"libAdapta & theming".

## Out of scope (do not port)

1. Atril → Evince/Papers (GTK4 PDF viewer)
2. Eye of Nexaris → Loupe (modern image viewer)
3. Pluma → GNOME Text Editor (any GTK4 text editor)
4. Engrampa → File Roller (archive manager)
5. Most Nexarisutils → modern tools
6. Extra applets, media tools, games → replace with existing apps

## License

Components are GPL (see each component's `COPYING`).
