# Guiding Principles

1. Keep the classic MATE look and feel as the primary target
2. Prefer small, focused ports over trying to move every component
3. Treat libAdapta as the official bridge for modern applications
4. Do not block the core desktop on optional applications
5. Users can replace dropped apps with modern GTK4/libAdapta ones today

## Theming & Application Compatibility

## libAdapta Usage

**libAdapta** (XApp soft-fork of libadwaita, based on 1.5) is the practical way
to get proper theming for GTK4/libadwaita apps on non-GNOME desktops including MATE.

### What it is

- Same widgets and default look as libAdwaita
- Adds real theme support: looks for a `libadapta-1.5` directory inside the
  active GTK theme and uses those stylesheets + correct window controls
- Falls back to the normal Adwaita look if the theme has no libAdapta support
- Includes a compatibility header so most code can switch between libAdwaita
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
- Existing pure libAdwaita apps still need either the Mint-style patch or a
  rebuild against libAdapta to theme properly
- libAdapta does NOT port MATE to GTK4; it only provides theming bridge

## GTK4 Migration Plan Summary

## Phase 0 - Preparation (Ongoing)

- Finish GTK3 deprecation cleanup across all components
- Stabilize experimental Wayland support (Marco/Wayfire path)
- Audit every component for GDK/X11 usage, custom drawing, libwnck dependence,
  out-of-process applets, theme engine assumptions
- Decide strategy: full in-place port vs gradual replacement vs hybrid with libAdapta
- Recruit dedicated developers (current core is very small)

## Phase 1 - Foundation (6-18 months)

- Port libmate-desktop first (shared API used everywhere)
- Evaluate/replace libwnck dependence for panel applets
- Establish Meson builds and CI for GTK4
- Prototype basic session startup

## Phase 2 - Core Shell (highest risk/effort)

- Session manager + settings daemon
- Marco (X11 first, then Wayland)
- mate-panel + 6 essential applets only:
  - Main menu
  - Window list / tasklist
  - Workspace switcher
  - Notification area / StatusNotifier
  - Clock
  - Show Desktop
- Minimal settings UI

## Phase 3 - Key Applications

- Caja (file manager) - large but high value
- mate-terminal (if resources allow)

## Phase 4 - Integration & Polish

- Full libAdapta theming support
- Packaging for major distros (Debian/Ubuntu, Fedora, Arch, etc.)
- Dual-stack period (GTK3 core still available while GTK4 matures)
- Documentation and migration notes for users

## Phase 5 - Transition Period

- Support both GTK3 and GTK4 builds simultaneously
- Clear migration guide for downstream and applet/theme authors
- Freeze feature work on GTK3 branch; focus only on critical fixes

## Commit & Pull Request Guidelines

### Commit Message Conventions

Based on last 20 commits review:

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

- [ ] Code follows MATE conventions
- [ ] GTK3 deprecation flags enabled if not ported yet
- [ ] Wayland compatibility considered
- [ ] Theming compatibility noted (libAdapta)
- [ ] No API breakage without version bump
- [ ] Tests pass (`make check`)
- [ ] NEWS entry added for user-visible changes

## Testing Guidelines

### Test Frameworks

- **autotools**: `make check` runs autotests
- **Component-specific**: Each project has its own test suite
- **NEWS file**: Maintain changelog entries for user-visible changes

### Running Tests

```bash
# From component source directory
make check  # runs all tests

# Individual test
./tests/test-name

# Meson test
meson test -C builddir --suite name
```

### Coverage

- No formal coverage requirements
- Focus on functional correctness for migration-critical paths

## Coding Style & Naming Conventions

### Linter Configs

- **automake** default settings via Makefile.am
- **meson** warning_level=1, buildtype=debugoptimized
- **c_std=gnu11** (marco), **c_std=c11** (others)

### Formatter

- No specific formatter config; rely on consistent style
- Indentation: 4 spaces (standard C style)
- Variable naming: lowercase_with_underscores

### Type Checking

- No strict type checking beyond GCC warnings
- **marco**: -Werror=format-security, -Werror=format=2 enabled
- **General**: Deprecation flags controllable via meson option

### Agent Rules

- Follow MATE coding conventions
- When porting to GTK4, prefer libAdapta for libadwaita theming
- Maintain backward compatibility with GTK3 where possible
- Document all API changes between GTK3 and GTK4

## Build, Test, and Development Commands

### Building the Project
change to dnf
```bash
sudo apt install build-essential meson pkg-config \
    gtk+-3.0-dev devhelp intltool libx11-dev libxinerama-dev \
    libxrandr-dev libxcursor-dev libxcomposite-dev libxdamage-dev \
    libxxf86vm-dev libgl1-mesa-dev libgl1-mesa-dev-wayland \
    libwayland-dev libwayland-cursor-dev libinput-dev \
    libgtk-3-dev libgirepository1.0-dev libglib2.0-dev \
    libsoup-2.4-dev libxml2-dev libsoup2.4-dev \
    libnotify-dev libsecret-1-dev libpolkit-gobject1-dev \
    libcanberra-dev libasound2-dev libudev-dev

./autogen.sh --prefix=/usr --enable-gtk-doc --enable-introspection

meson setup builddir --prefix=/usr -Dgtk_doc=true -Dintrospection=true
meson compile -C builddir
meson install -C builddir

cd /path/to/component-master
./autogen.sh
make
sudo make install
```

### Development Commands (per component)

```bash
# Caja example
cd caja-master
./autogen.sh --prefix=/usr --enable-deprecation-flags
make
sudo make install

# Marco example
cd marco-master
./autogen.sh
make
sudo make install

# Panel example
cd mate-panel-master
./autogen.sh
make
sudo make install
```

### Testing

```bash
make check

./test-name

make check  # From component source directory
```

## Project Structure & Module Organization

The MATE Desktop codebase consists of several core components, each with its own
GTK4 migration status and priority. The structure is organized as follows:

## Core Components (priorities from this plan)

### Must-Port (Core Shell - priority order)

1. **libmate-desktop** - Shared library used everywhere; port first
   - Dependency: gtk+-3.0, gobject-2.0, glib-2.0, gio-2.0, dconf
   - Build: meson.build based
   - Status: GTK3 currently; GTK4 port required for foundation

2. **mate-session-manager** - Session management
   - Dependency: libstartup-notification-1.0, libsystemd
   - Build: autotools (autogen.sh) with meson fallback
   - Critical for session startup

3. **mate-settings-daemon** - Control center backend
   - Dependency: libxfce4util, libxklavier, libxtst
   - Handles display settings, input devices, power management

### Core Shell Components

1. **marco** - Window manager
   - Dependency: gtk+-3.0, gdk-pixbuf-2.0, cairo, libpng
   - X11 extensions: xrandr, xcomposite, xdamage, xpresent, xinerama
   - Wayland support experimental (via Wayfire)
   - Must support X11 first, then Wayland

2. **mate-panel** + 6 essential applets
   - Main menu applet
   - Window list / tasklist applet (wncklet)
   - Workspace switcher applet
   - Notification area / StatusNotifier applet
   - Clock applet
   - Show Desktop applet
   - Dependency: libmate-desktop, libwnck (under evaluation)

3. **Settings UI** - Minimal control-center stripped
   - Reduced from full mate-control-center

### Strongly Recommended

1. **Caja** - File manager (desktop icons, trash integration)
   - Large but high value for desktop integration
   - GTK4 port significant effort

2. **mate-terminal** - Terminal emulator
   - If resources allow

### Out of Scope (Do Not Port)

1. **Atril** -> Evince/Papers (GTK4 PDF viewer)
2. **Eye of MATE** -> Loupe (modern image viewer)
3. **Pluma** -> GNOME Text Editor (any GTK4 text editor)
4. **Engrampa** -> File Roller (archive manager)
5. **Most mate-utils** -> Modern tools
6. **Extra applets, media tools, games** -> Replace with existing apps

## Repository Guidelines
