# time-admin GTK4 port — install instructions

`time-admin-porting-template.c` is a standalone, self-contained GTK4 port of
the Nexaris time-admin capplet core window. It compiles as a single translation
unit against GTK4 4.24+ with no external Nexaris libraries (the libnexaris weather
dependency was dropped in this template).

## Prerequisites

On Fedora (dnf):

```
sudo dnf install -y gcc make meson ninja-build pkgconf-pkg-config gtk4-devel glib2-devel
```

Verify:

```
pkg-config --modversion gtk4   # 4.24.x
meson --version
gcc --version | head -1
```

## Build (quick standalone)

From the workspace root:

```
gcc -O2 -Wall -Wextra \
  -o /tmp/time-admin time-admin-porting-template.c \
  $(pkg-config --cflags --libs gtk4)
```

Run:

```
/tmp/time-admin
```

## Build with Meson (recommended for testing)

Create a build directory and compile:

```
meson setup buildtime-admin \
  --prefix=/usr \
  --buildtype=debugoptimized \
  -Denable-deprecation-flags=true \
  time-admin-porting-template.c \
  # NOTE: meson does not accept a bare .c file as a project source dir.
  # Instead use the compile command above, or wrap the file in a small
  # meson.build project (see below).
```

Because `time-admin-porting-template.c` is a single file without a
`meson.build`, the simplest reproducible build is the `gcc` command above.

### Optional: wrap in a Meson project

Create `time-admin/meson.build`:

```
project('time-admin', 'c', version: '1.0', license: 'GPL-2.0-or-later',
  default_options: ['c_std=gnu11', 'warning_level=1'])

gtk4_dep = dependency('gtk4')
glib_dep = dependency('glib-2.0')

executable('time-admin', 'time-admin-porting-template.c',
  dependencies: [gtk4_dep, glib_dep],
  install: true,
  install_dir: get_option('bindir'))
```

Then:

```
meson setup time-admin/builddir time-admin \
  --prefix=/usr --buildtype=debugoptimized -Denable-deprecation-flags=true
meson compile -C time-admin/builddir
meson test -C time-admin/builddir   # no tests defined; still validates config
sudo meson install -C time-admin/builddir
```

## Install into the staged Nexaris prefix

To install alongside the staged Nexaris GTK4 tree:

```
source ./Nexarisenv.sh
meson setup time-admin/builddir time-admin \
  --prefix=$PWD/stage/usr --buildtype=release -Denable-deprecation-flags=true
meson compile -C time-admin/builddir
meson install -C time-admin/builddir
```

Then `source ./Nexarisenv.sh` again to put `stage/usr/bin` on `PATH`, and run:

```
time-admin
```

## Integration into Nexariscontrol-center capplets

The real GTK4 time-admin capplet lives under `Nexariscontrol-center-master/capplets/time-admin/`
and is wired into the build via `subdir('time-admin')` in `capplets/meson.build`
(see `GTK4_Porting_Status.md`, "Nexariscontrol-center time-admin capplet GTK4 port (2026-12-09)").

Build the full capplet via the workspace installer:

```
sudo ./install.sh --only Nexariscontrol-center-master
```

or build everything in dependency order:

```
sudo ./install.sh
```

Use `--no-tests` to skip test suites, `--no-install` to build/test without
installing, or `--keep-going` to continue past failures. See `install.sh --help`.

## Run under the staged session

```
source ./Nexarisenv.sh
./test-wayland-session.sh --nested   # optional nested Wayland smoke test
```

## Verification checklist

- [ ] `pkg-config --modversion gtk4` returns 4.24.x
- [ ] `gcc -Wall -Wextra` compiles `time-admin-porting-template.c` with no warnings
- [ ] `gcc -Werror -Wall -Wextra -Wdeprecated-declarations` compiles cleanly
- [ ] Binary launches and exits 0 (no criticals)
- [ ] `meson compile` / `meson install` succeed (if using Meson wrapper)
