# Nexaris

Nexaris is a GTK4 desktop environment for Linux — a Mate-derived
environment being migrated to modern GTK4/Wayland, using the Wayfire
compositor and libAdapta for theming traditional (non-GNOME) desktops.

The workspace contains the full component set: panel and applets,
session manager, settings daemon, control center, file manager (Caja),
terminal, notification daemon, and supporting libraries — all ported or
being ported from GTK3 to GTK4.

## Status

The GTK4 port is in progress and actively built by `install.sh`.
`GTK4_Porting_Status.md` is the authoritative per-component status —
trust it over any other document.

## Building

Target platform: **Fedora (dnf)**.

```bash
./install.sh --dry-run   # preview the build
./install.sh             # build + install everything to /usr
sudo ./install.sh --prefix=$PWD/stage/usr   # staged install instead
```

`install.sh` installs dependencies, builds all components in dependency
order with Meson, runs tests, and installs into a prefix. Useful flags:
`--only <project>`, `--no-tests`, `--no-install`, `--keep-going`,
`--list`. Run `./install.sh --help` for the full list.

After building:

```bash
source ./nexaris-env.sh          # PATH/pkg-config for the staged install
./test-wayland-session.sh        # smoke-test a Wayland session
```

## Repository layout

- Component directories at the root map 1:1 to `install.sh` project
  names (a few historical `-master` names remain via `project_dirs`
  aliases — see `install.sh`).
- `AGENTS.md` — contributor/agent guide: conventions, build commands,
  project map.
- `GTK4_Porting_Status.md` — verified build/port status per component.
- `nexaris-repos/` — archived upstream reference checkouts (not built).

> **Note:** `nexaris-menus/`, `nexaris-control-center/`, the
> `nexaris-submodules/` checkouts, and `nexaris-repos/` are nested git
> repositories that are **not tracked** by this repository. They exist
> only in this workspace until they are re-hosted — a fresh clone will
> not contain them.

## License

Components are GPL (see each component's `COPYING`).
