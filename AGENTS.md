# Guiding Principles

1. Keep the classic Nexaris look and feel as the primary target
2. Prefer small, focused ports over trying to move every component
3. Treat libAdapta as the official bridge for modern applications
4. Do not block the core desktop on optional applications
5. Users can replace dropped apps with modern GTK4/libAdapta ones today

## Source of Truth

- **`GTK4_Porting.md`** — verified build/port status per component. Trust it
  over any other doc; earlier drafts overstated readiness.
- `install.sh` — builds all GTK4 components in dependency order
  (Fedora/dnf). Canonical project names match directory names; the
  `projects=` array in `install.sh` is the authoritative list.
  Historical `-master`-suffixed `--only` names still work via aliases.
- `nexaris-env.sh` — source to get PATH/PKG_CONFIG_PATH/XDG_* for the staged
  install in `stage/` + `local-rpms/`.
- `test-wayland-session.sh` — boots a headless/nested Wayland test session.
- `nexaris-libs/gtk4-compat/nexaris-gtk4-compat.h` — canonical GTK3→GTK4
  compat shim shared by nexaris-control-center, nexaris-polkit,
  nexaris-user-share, and nexaris-screensaver via thin per-component
  `*-gtk4-compat.h` wrappers. **Edit the canonical file, not the
  wrappers.** caja/applets keep their own divergent compat headers
  (they carry GtkUIManager/GtkAction machinery the shared header
  intentionally lacks).

## libAdapta & Theming

**libAdapta** (XApp soft-fork of libadwaita, based on 1.5) is the practical way
to get proper theming for GTK4/libadwaita apps on non-GNOME desktops including Nexaris.

### What it is

- Same widgets and default look as libadwaita
- Adds real theme support: looks for a `libadapta-1.5` directory inside the
  active GTK theme and uses those stylesheets + correct window controls
- Falls back to the normal Adwaita look if the theme has no libAdapta support
- Includes a compatibility header so most code can switch between libadwaita
  and libAdapta with almost no changes

### Repository

- GitHub: <https://github.com/xapp-project/libadapta>

### Theme Requirements

- Themes need a `libadapta-*` subdirectory for proper theming
- Example themes exist in the libadapta-examples repo
- During transition, themes should ship both classic GTK3 and GTK4/libAdapta variants
- Prefer traditional titlebars + window controls over forced header-bar styling

### Practical Advice

- For new GTK4 apps aimed at traditional desktops -> prefer linking against libAdapta
- Existing pure libadwaita apps still need either the Mint-style patch or a
  rebuild against libAdapta to theme properly
- libAdapta does NOT port Nexaris to GTK4; it only provides theming bridge

## GTK4 Migration Plan

### Phase 0 - Preparation (Ongoing)

- Finish GTK3 deprecation cleanup across all components
- Stabilize experimental Wayland support (Marco/Wayfire path)
- Audit every component for GDK/X11 usage, custom drawing, libwnck dependence,
  out-of-process applets, theme engine assumptions
- Recruit dedicated developers (current core is very small)

### Phase 1 - Foundation

- Port libNexaris-desktop first (shared API used everywhere) — **done, links under GTK4**
- Evaluate/replace libwnck dependence for panel applets
- Establish Meson builds and CI for GTK4
- Prototype basic session startup

### Phase 2 - Core Shell (highest risk/effort)

- Session manager + settings daemon — **session-manager links under GTK4**
- Compositor is **Wayfire** (Wayland-only; marco removed 2026-12-04,
  X11/XWayland being dropped)
- Nexarispanel + 6 essential applets only (**panel + clock/notification-area/wncklet link**):
  - Main menu
  - Window list / tasklist
  - Workspace switcher
  - Notification area / StatusNotifier
  - Clock
  - Show Desktop
- Minimal settings UI

### Phase 3 - Key Applications

- Caja (file manager) - large but high value
- Nexaristerminal - ported and runtime-verified

### Phase 4 - Integration & Polish

- Full libAdapta theming support
- Packaging for major distros (Debian/Ubuntu, Fedora, Arch, etc.)
- Dual-stack period (GTK3 core still available while GTK4 matures)
- Documentation and migration notes for users

### Phase 5 - Transition Period

- Support both GTK3 and GTK4 builds simultaneously
- Clear migration guide for downstream and applet/theme authors
- Freeze feature work on GTK3 branch; focus only on critical fixes

## Commit & Pull Request Guidelines

### Commit Message Conventions

```text
feat:     new feature
fix:      bug fix
port:     GTK3 to GTK4 port
doc:      documentation update
deps:     dependency update
refactor: code refactoring
```

Example commit messages from codebase:

- "build: Fix Wayland auto-detection breaking X11-only builds"
- "Add Meson support (#1571)"
- "wayland: set desktop layer as background not bottom"
- "ci: remove redundant GH CLI installation step"

### Pull Request Requirements

- [ ] Code follows Nexaris conventions
- [ ] GTK3 deprecation flags enabled if not ported yet
- [ ] Wayland compatibility considered
- [ ] Theming compatibility noted (libAdapta)
- [ ] No API breakage without version bump
- [ ] Tests pass (`make check` / `meson test`)
- [ ] NEWS entry added for user-visible changes

## Testing Guidelines

### Test Frameworks

- **autotools**: `make check` runs autotests
- **meson**: `meson test -C builddir`
- **NEWS file**: Maintain changelog entries for user-visible changes

### Running Tests

```bash
# From component source directory
make check

# Individual test
./tests/test-name

# Meson test
meson test -C builddir --suite name
meson test -C builddir_installer
```

### Workspace-level test/build runs

`install.sh` covers the whole matrix; useful flags for iteration:

```bash
./install.sh --dry-run                          # preview commands
./install.sh --no-install --only nexaris-panel  # build+test one component
./install.sh --no-tests                         # skip test suites
./install.sh --keep-going                       # build all, report every failure
./install.sh --only nexaris-desktop --only nexaris-weather-gtk4  # subset
```

Notes:

- `--only` skips unlisted projects entirely — their deps must already be
  installed (e.g. from a previous full `install.sh` run).
- Meson test directories created by `install.sh` are usually
  `<component>/builddir_installer`; `meson test -C builddir_installer`
  is the reproducible workspace-wide form.
- Test coverage is thin: nexaris-weather-gtk4, nexaris-desktop, nexaris-menus,
  nexaris-terminal, and nexaris-control-center (display tests only) define
  Meson tests. nexaris-panel, nexaris-session-manager, libwnck-gtk4,
  and nexaris-kbd-gtk4 have no Meson tests yet.
- Per-component build dirs are `<component>/builddir_installer`; several
  components also have ad-hoc dirs (`builddir_gtk4`, `builddir_test`, ...)
  from manual experiments — prefer `builddir_installer` for reproducibility.
- Autotools components (nexaris-master, nexaris-settings-daemon):
  bare `make check` fails for caja's `eel/check-eel` unless the staged
  libs are on the linker path — run `source ./nexaris-env.sh` first, or go
  through `install.sh` (it exports `LD_LIBRARY_PATH` for the prefix).

### Coverage

- No formal coverage requirements
- Focus on functional correctness for migration-critical paths

## Coding Style & Naming Conventions

### Linter Configs

- **automake** default settings via Makefile.am
- **meson** warning_level=1, buildtype=debugoptimized
- **c_std=gnu11** (marco, historical), **c_std=c11** (others)

### Formatter

- No specific formatter config; rely on consistent style
- Indentation: 4 spaces (standard C style)
- Variable naming: lowercase_with_underscores

### Type Checking

- No strict type checking beyond GCC warnings
- **marco** (removed): was the X11 window manager; the project targets
  Wayland-only (Wayfire compositor, X11/XWayland being dropped), so the
  `marco-master/` tree was deleted from the workspace entirely
  (2026-12-04). `install.sh` no longer builds it; stale staged binaries
  may remain under `stage/` but cannot be rebuilt.
- **General**: Deprecation flags controllable via meson option

### Agent Rules

- Follow Nexaris coding conventions
- When porting to GTK4, prefer libAdapta for libadwaita theming
- Maintain backward compatibility with GTK3 where possible
- Document all API changes between GTK3 and GTK4
- Report verified build results in `GTK4_Porting.md`

## Build, Test, and Development Commands

This workspace targets **Fedora (dnf)**. The supported path is `install.sh`,
which installs dependencies, builds every component in order with Meson, runs
tests, and installs into `stage/` or a prefix:

```bash
./install.sh --dry-run          # preview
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

## Project Structure & Module Organization

Component directories at the repo root (verified status in
`GTK4_Porting.md`). Directory names were de-suffixed: the
canonical name is the directory name, and `install.sh` maps a few
exceptions via `project_dirs` (`nexaris` → `nexaris-master`,
`python-caja` → `python-caja-master`, `caja-dropbox` →
`caja-dropbox`, `mozo` → `mozo`). One compat symlink remains:
`nexaris-session-manager-master -> nexaris-session-manager`.

### Core Shell

1. **libNexaris-desktop** (`nexaris-desktop`) — shared library; GTK4 links
2. **Nexarissession-manager** (`nexaris-session-manager`) — GTK4 links
3. **Nexarissettings-daemon** (`nexaris-settings-daemon`) — GTK4 (autotools; builds and runs on Wayland)
4. **marco** — **removed from the workspace**
   (2026-12-04). Was the X11 window manager, GTK4-linked and
   runtime-verified as WM on X11, frozen pending the Wayland-only
   direction (Wayfire compositor; X11/XWayland being dropped). The
   tree is deleted and `install.sh` no longer builds it.
5. **Nexarispanel** (`nexaris-panel`) + applets — GTK4 links (panel, clock,
   notification-area, wncklet); wncklet Wayland backend **enabled** via the
   in-tree `xfw-lite` shim (`applets/wncklet/xfw-lite/`) — a minimal
   libxfce4windowing-compatible API over `zwlr-foreign-toplevel-management`
   (wayfire's `foreign-toplevel` plugin) plus real workspaces via
   wayfire's JSON IPC (`ipc`/`ipc-rules`/`vswitch` plugins)
6. **Settings UI** — Nexariscontrol-center GTK4 port (capplets + shell;
   see the Applications section)

### Supporting Libraries (GTK4 forks in-tree)

- `nexaris-weather-gtk4` — real upstream port; weather widgets still on GTK4 deprecated API
- `nexaris-kbd-gtk4` — GTK4 fork source tree; **not built by `install.sh`**
  (the panel links the system `libNexariskbd` instead)
- `nexaris-menus` — GTK4 links (own git repo)
- `libwnck-gtk4` — GTK4 port source lives at
  `nexaris-repos/libraries/libwnck-gtk4` (reference checkout, **not**
  built by `install.sh`); the panel consumes `libwnck-4.0` as an
  optional dependency and otherwise uses the `xfw-lite` Wayland shim

### Applications

- **nexaris-master** — file manager (Caja), GTK4 port in progress (autotools
  build links; window maps on X11/Wayland; widget *_event signals
  bridged via compat event-controller shims; DnD target handling being
  ported to GTK4's GdkContentFormats/GtkDropTarget API (in tree,
  pending verification); GtkUIManager partially ported — see
  GTK4_Porting.md)
- **nexaris-terminal** — terminal, GTK4 port done and
  runtime-verified on Wayland (see GTK4_Porting.md)
- **nexaris-control-center** — settings UI, GTK4 port done:
  appearance/mouse/keyboard/display/keybindings capplets + the
  libslab-derived `shell/` launcher build and run (separate nested
  git repo; built last by install.sh with wayland/accountsservice/
  libappindicator disabled, matching the verified builddir_gtk4)

### Workspace-wide GTK4 port (in progress, 2026-12-06)

`install.sh` covers every buildable component (the `projects=` array
is authoritative). Ported and
verified: **nexaris-applets**, **nexaris-notification-daemon** (daemon +
themes; panel applet disabled), **nexaris-polkit**, **nexaris-libmixer** (no
GTK dep), **caja-dropbox**, **nexaris-user-share**, **mozo**,
**python-caja** (C extension; examples still GTK2-era docs-only).
**nexaris-screensaver was removed from the build (2026-12-19)**:
GDM is the sole login screen and there is no in-session lock client.
Its source tree remains in the workspace but `install.sh` no longer
builds it; wayfire's `session-lock` plugin and lock bindings were
removed from `wayfire.ini.in`, and lock entry points fall back to
xscreensaver only if installed. See `GTK4_Porting.md` →
"Screensaver/lock removal".
All GTK3-only and X11-only project directories have been removed from this workspace.
Hard-blocked: None (all previously
hard-blocked X11-only projects have been removed from the workspace).
Full per-component notes: `GTK4_Porting.md` → "Workspace-wide GTK4
port pass".

### Nested git repositories (NOT tracked by this repo)

These directories are separate git checkouts, excluded via `.gitignore`,
and are **absent from a fresh clone** of this repository:

- `nexaris-menus/`, `nexaris-control-center/` — built by `install.sh` but
  live only on this machine
- `nexaris-master/nexaris-submodules/`,
  `nexaris-session-manager/nexaris-submodules/`,
  `nexaris-panel/nexaris-panel/nexaris-submodules/`,
  `nexaris-terminal/subprojects/nexaris-submodules/` — shared
  libegg/egg-smclient submodules
- everything under `nexaris-repos/` — archived upstream MATE/Wayfire
  reference checkouts (incl. `libraries/libwnck-gtk4`)

Their `origin` URLs point at `github.com/nexaris-desktop/*`, which
currently returns 404 — **the only copy of this work is local**. Do not
delete these directories; re-hosting them is a pending task.

### Other top-level directories

- `nexaris-icon-theme/`, `nexaris-backgrounds/`, `nexaris-user-guide/` —
  theme/asset/doc content (tracked, not built by `install.sh`)
- `nexaris-migration/` — Mate→Nexaris rename/migration scripts
- `nexaris-libs/nexaris-sni/` — StatusNotifierItem helper source (2 files)
- `porting-plan/` — Wayfire porting plan notes
- `debug-session/` — headless Wayfire debug session files installed by
  `install.sh`
- `audit-reports/`, `audit-results/` — GTK4 port audit output
- `*.src.rpm` (repo root) — Fedora source-RPM cache used for offline
  dependency builds; gitignored, ~1.2 GB
- `stage/`, `local-rpms/`, `local-tools/`, `local-pkgconfig/`,
  `xvfb-rpms/`, `pkgconfig/` — staged install + local RPM/pkgconfig
  artifacts; all gitignored

### Out of Scope (Do Not Port)

1. **Atril** -> Evince/Papers (GTK4 PDF viewer)
2. **Eye of Nexaris** -> Loupe (modern image viewer)
3. **Pluma** -> GNOME Text Editor (any GTK4 text editor)
4. **Engrampa** -> File Roller (archive manager)
5. **Most Nexarisutils** -> Modern tools
6. **Extra applets, media tools, games** -> Replace with existing apps
