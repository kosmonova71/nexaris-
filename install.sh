#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

# If invoked through sudo, drop back to the invoking user for the whole
# run. Builds and tests must stay unprivileged: a root-run build leaves
# root-owned artifacts in builddir_installer/ and autotools .libs/ that
# make every later unprivileged build fail (the preflight check below
# reports this, but cannot fix it). Install steps still escalate
# individually via run_root. Genuine root invocations (no SUDO_USER)
# are left alone.
if [[ "$(id -u)" -eq 0 && -n "${SUDO_USER:-}" && "${SUDO_USER}" != "root" ]]; then
    exec sudo -u "$SUDO_USER" "$SCRIPT_DIR/install.sh" "$@"
fi

PREFIX="/usr"
BUILD_TYPE="release"
SKIP_UNAVAILABLE=false
NO_INSTALL=false
NO_TESTS=false
NO_DEPS=false
RESTART_GDM=false
KEEP_GOING=false
DRY_RUN=false
WITH_DOCUMENTATION=false
LIST_ONLY=false
JOBS="$(nproc)"
declare -a ONLY_PROJECTS=()
declare -a failed_projects=() skipped_projects=()
built_count=0

usage() {
    cat <<'EOF'
Usage: ./install.sh [options]

Builds and installs the local Nexaris desktop projects in dependency order.

Options:
  --prefix PATH          Installation prefix (default: /usr)
  --buildtype TYPE       Meson build type: debug, debugoptimized, release,
                         plain, or minsize (default: release)
  --with-documentation   Build GTK-Doc documentation where supported
  --no-tests             Skip Meson test suites after each build
  --no-install           Build and test only; do not install or refresh caches
  --no-deps              Skip the dnf dependency install step
  --restart-gdm          When installing to /usr as root, restart GDM so the
                         greeter rescans wayland-sessions (ends the current
                         graphical session; off by default)
  --keep-going           Continue building remaining projects after a failure
  --skip-unavailable     Skip projects with no source/build system and
                         continue; build failures still fail
  --jobs N               Parallel jobs for meson/autotools builds
                         (default: nproc)
  --list                 List selected projects in dependency order and exit
  --only PROJECT         Build only PROJECT (repeatable). Projects are still
                         processed in dependency order, but unlisted projects
                         are skipped entirely — their deps must already be
                         installed for the build to succeed.
  --dry-run              Print commands without building or installing
  -h, --help             Show this help

Examples:
  sudo ./install.sh
  sudo ./install.sh --prefix=/opt/nexaris-gtk4 --buildtype=debugoptimized
  ./install.sh --no-install --only nexaris-panel-master   # build+test one component
  ./install.sh --keep-going                            # build everything, report all failures
  ./install.sh --list                                  # list projects in build order
EOF
}

log() {
    printf '\n==> %s\n' "$*"
}

print_summary() {
    log "Summary: $built_count built, ${#skipped_projects[@]} skipped, ${#failed_projects[@]} failed"
    if ((${#skipped_projects[@]})); then
        printf '  skipped: %s\n' "${skipped_projects[*]}"
    fi
}

fail() {
    printf 'ERROR: %s\n' "$*" >&2
    exit 1
}

run() {
    if [[ "$DRY_RUN" == true ]]; then
        printf '  %q' "$@"
        printf '\n'
    else
        "$@"
    fi
}

# Run a command that writes outside the build tree (install steps, dnf,
# cache refresh) with sudo when not root. Builds and tests always run
# unprivileged so builddir_installer/ and .libs/ stay owned by the
# invoking user; a whole-script sudo re-exec poisons them root-owned and
# every later unprivileged build fails with PermissionError.
run_root() {
    if [[ "$(id -u)" -eq 0 ]] || [[ -w "$(dirname -- "$PREFIX")" ]]; then
        run "$@"
    else
        run sudo "$@"
    fi
}

while (($#)); do
    case "$1" in
        --prefix)
            (($# >= 2)) || fail "--prefix requires a path"
            PREFIX="$2"
            shift 2
            ;;
        --prefix=*)
            PREFIX="${1#*=}"
            shift
            ;;
        --buildtype)
            (($# >= 2)) || fail "--buildtype requires a value"
            BUILD_TYPE="$2"
            shift 2
            ;;
        --buildtype=*)
            BUILD_TYPE="${1#*=}"
            shift
            ;;
        --with-documentation)
            WITH_DOCUMENTATION=true
            shift
            ;;
        --no-tests)
            NO_TESTS=true
            shift
            ;;
        --no-install)
            NO_INSTALL=true
            shift
            ;;
        --no-deps)
            NO_DEPS=true
            shift
            ;;
        --restart-gdm)
            RESTART_GDM=true
            shift
            ;;
        --keep-going)
            KEEP_GOING=true
            shift
            ;;
        --skip-unavailable)
            SKIP_UNAVAILABLE=true
            shift
            ;;
        --jobs)
            (($# >= 2)) || fail "--jobs requires a number"
            JOBS="$2"
            shift 2
            ;;
        --jobs=*)
            JOBS="${1#*=}"
            shift
            ;;
        --list)
            LIST_ONLY=true
            shift
            ;;
        --only)
            (($# >= 2)) || fail "--only requires a project name"
            ONLY_PROJECTS+=("$2")
            shift 2
            ;;
        --only=*)
            [[ -n "${1#*=}" ]] || fail "--only requires a project name"
            ONLY_PROJECTS+=("${1#*=}")
            shift
            ;;
        --dry-run)
            DRY_RUN=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            fail "Unknown option: $1"
            ;;
    esac
done

case "$BUILD_TYPE" in
    debug|debugoptimized|release|plain|minsize) ;;
    *) fail "Invalid build type: $BUILD_TYPE" ;;
esac

[[ "$JOBS" =~ ^[0-9]+$ ]] && ((JOBS >= 1)) || fail "Invalid jobs value: $JOBS (positive integer expected)"

[[ -n "$PREFIX" ]] || fail "--prefix requires a path"
[[ "$PREFIX" == /* ]] || fail "Installation prefix must be an absolute path"

# Components are ordered by dependency. GTK4-specific forks are used where the
# classic source tree has not yet been ported.
projects=(
    "nexaris-common-master"
    "nexaris-weather-gtk4"
    "nexaris-desktop-master"
    "nexaris-menus"
    "nexaris-panel-master"
    "nexaris-applets-master"
    "nexaris-session-manager-master"
    "nexaris-libmixer"
    "nexaris-settings-daemon-master"
    "nexaris-accessibility-master"
    "nexaris-master"
    "nexaris-extensions-master"
    "nexaris-terminal-master"
    "nexaris-control-center-master"
    "nexaris-osk-master"
    "nexaris-polkit-master"
    "nexaris-notification-daemon-master"
    "mozo-master"
    "python-caja-master"
)

# Legacy pre-rename names accepted for --only (directories were renamed
# nexaris-* -> nexaris-*; the old spellings remain convenient in scripts/docs).
declare -A project_aliases=(
    [libnexarisweather-gtk4]="nexaris-weather-gtk4"
    [caja-master]="nexaris-master"
    [libnexarismixer-master]="nexaris-libmixer"
)

all_projects=("${projects[@]}")

if ((${#ONLY_PROJECTS[@]})); then
    declare -A wanted=()
    for name in "${ONLY_PROJECTS[@]}"; do
        if [[ -v project_aliases["$name"] ]]; then
            name="${project_aliases["$name"]}"
        fi
        wanted["$name"]=1
    done
    filtered_projects=()
    for project in "${projects[@]}"; do
        if [[ -v wanted["$project"] ]]; then
            filtered_projects+=("$project")
        fi
    done
    for name in "${ONLY_PROJECTS[@]}"; do
        if [[ -v project_aliases["$name"] ]]; then
            name="${project_aliases["$name"]}"
        fi
        found=false
        for project in "${projects[@]}"; do
            [[ "$project" == "$name" ]] && found=true && break
        done
        [[ "$found" == true ]] || fail "Unknown project: $name (valid: ${all_projects[*]})"
    done
    projects=("${filtered_projects[@]}")
fi

if [[ "$LIST_ONLY" == true ]]; then
    printf 'Projects in dependency order (%d):\n' "${#projects[@]}"
    for i in "${!projects[@]}"; do
        printf '%3d. %s\n' "$((i + 1))" "${projects[$i]}"
    done
    exit 0
fi

# Builds/tests run as the invoking user (a sudo invocation is re-exec'd
# as SUDO_USER above) and only install steps escalate (see run_root).
# Installing to a prefix the user cannot write therefore requires sudo
# to be available; staged prefixes under the home tree need neither.
if [[ "$DRY_RUN" != true ]] && [[ "$LIST_ONLY" != true ]] && [[ "$NO_INSTALL" != true ]] && [[ "$(id -u)" -ne 0 ]]; then
    if [[ ! -w "$(dirname -- "$PREFIX")" ]] && ! command -v sudo >/dev/null 2>&1; then
        fail "Installing outside a user prefix requires root; install sudo or use sudo directly"
    fi
fi

require_command() {
    command -v "$1" >/dev/null 2>&1 || fail "Required command not found: $1"
}

check_meson_project() {
    [[ -f "$1/meson.build" ]]
}

project_available() {
    local directory="$1"
    [[ -d "$directory" ]] || return 1
    check_meson_project "$directory" && return 0
    [[ -x "$directory/autogen.sh" ]]
}

meson_options() {
    local directory="$1"
    local project
    project="$(basename "$directory")"
    local gtk_doc_opt=disabled
    if [[ "$WITH_DOCUMENTATION" == true ]]; then
        gtk_doc_opt=enabled
    fi
    local -a options=(
        --prefix="$PREFIX"
        --buildtype="$BUILD_TYPE"
    )

    case "$project" in
        libnexarisweather-gtk4|nexaris-weather-gtk4)
            ;;
        nexaris-desktop-master)
            options+=(
                -Dgtk-doc="$WITH_DOCUMENTATION"
                -Dintrospection=false
                -Denable-deprecation-flags=true
                -Dlibadapta-theme=true
                -Dstartup-notification=enabled
                -Dsystemd=enabled
            )
            ;;
        nexaris-menus)
            options+=(
                -Dintrospection=true
                -Dvapi=false
                -Dcollection=false
                -Dtests=true
            )
            ;;
        nexaris-panel-master)
            options+=(
                -Dgtk-doc="$gtk_doc_opt"
                -Dhelp=disabled
                -Dintrospection=disabled
                -Denable-deprecation-flags=true
                -Dcompile-warnings=yes
                -Denable-debug=disabled
                -Denable-x11=auto
                -Denable-wayland=auto
                -Denable-eds=disabled
                -Din-process-applets=all
            )
            ;;
        nexaris-session-manager-master)
            options+=(
                -Denable-deprecation-flags=true
                -Dstartup-notification=enabled
                -Dsystemd=enabled
                -Ddefault-compositor=wayfire
            )
            ;;
        nexaris-terminal-master)
            options+=(
                -Dskey=false
                -Dsm=true
            )
            ;;
        nexaris-control-center-master)
            # Matches the verified builddir_gtk4 configuration: the
            # wayland option gates nexaris-wayland-protocols (not installed),
            # accountsservice is an optional extra.
            options+=(
                -Daccountsservice=disabled
                -Dwayland=disabled
            )
            ;;
        nexaris-applets-master)
            # GTK4 port; deps come from the staged tree plus system
            # libgtop/upower/json-glib/soup development packages.
            ;;
        *)
            # Projects without special option requirements get only the
            # standard prefix/buildtype options.
            ;;
    esac

    printf '%s\n' "${options[@]}"
}

configure_meson_project() {
    local directory="$1"
    local build_dir="$2"
    shift 2
    local -a command=(meson setup "$build_dir" "$directory" --wipe)
    while IFS= read -r option; do
        command+=("$option")
    done < <(meson_options "$directory")
    command+=("$@")
    run "${command[@]}"
}

build_meson_project() {
    local directory="$1"
    local build_dir="$2"
    log "Building $(basename "$directory")"
    # Explicit status checks: under --keep-going these functions run with
    # errexit suppressed, so a failed step must return nonzero itself.
    run meson compile -C "$build_dir" --jobs="$JOBS" || return 1
    if [[ "$NO_TESTS" == false ]]; then
        run meson test -C "$build_dir" --print-errorlogs --num-processes="$JOBS" || return 1
    fi
    if [[ "$NO_INSTALL" == false ]]; then
        run_root meson install -C "$build_dir" || return 1
    fi
}

build_autotools_project() {
    local directory="$1"
    shift
    log "Building $(basename "$directory")"
    (
        cd "$directory" || exit 1
        if [[ ! -x ./autogen.sh ]]; then
            printf 'ERROR: Missing executable autogen.sh in %s\n' "$directory" >&2
            exit 1
        fi
        run ./autogen.sh "--prefix=$PREFIX" "$@" || exit 1
        # Remove stale build artifacts (in particular libtool .la files whose
        # recorded libdir/rpath may belong to a previous prefix) so the link
        # step regenerates them against the current configure values.
        run make clean || exit 1
        run make -j"$JOBS" || exit 1
        if [[ "$NO_TESTS" == false ]]; then
            run make check || exit 1
        fi
        if [[ "$NO_INSTALL" == false ]]; then
            run_root make install || exit 1
        fi
    )
}

build_project() {
    local directory="$1"
    shift
    local build_dir="$directory/builddir_installer"

    if ! [[ -d "$directory" ]]; then
        printf 'ERROR: Project directory not found: %s\n' "$directory" >&2
        return 1
    fi

    if check_meson_project "$directory"; then
        configure_meson_project "$directory" "$build_dir" "$@" || return 1
        build_meson_project "$directory" "$build_dir" || return 1
    elif [[ -x "$directory/autogen.sh" ]]; then
        build_autotools_project "$directory" "$@" || return 1
    else
        printf 'ERROR: Unsupported build system in %s\n' "$directory" >&2
        return 1
    fi
}

# Keep shared-library lookups usable by Python-based install scripts.
export LD_LIBRARY_PATH="$PREFIX/lib64:$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# Stage prefix must be visible to pkg-config during builds so that
# already-built dependencies (e.g. nexaris-desktop, nexarisweather) can be found.
export PKG_CONFIG_PATH="$SCRIPT_DIR/stage/usr/lib64/pkgconfig:$SCRIPT_DIR/stage/usr/lib/pkgconfig:$SCRIPT_DIR/stage/usr/share/pkgconfig:$PREFIX/lib/pkgconfig:$PREFIX/lib64/pkgconfig:$PREFIX/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
# Vendored dependency packages unpacked under local-rpms/ (e.g. libsoup3
# -devel, wayfire) must be visible to meson/pkg-config during builds.
if [[ -d "$SCRIPT_DIR/local-rpms/usr/lib64/pkgconfig" ]]; then
    export PKG_CONFIG_PATH="$SCRIPT_DIR/local-rpms/usr/lib64/pkgconfig:$SCRIPT_DIR/local-rpms/usr/lib/pkgconfig:$SCRIPT_DIR/local-rpms/usr/share/pkgconfig:$PKG_CONFIG_PATH"
fi
if [[ -d "$SCRIPT_DIR/local-tools/lib64/pkgconfig" ]]; then
    export PKG_CONFIG_PATH="$SCRIPT_DIR/local-tools/lib64/pkgconfig:$SCRIPT_DIR/local-tools/share/pkgconfig:$PKG_CONFIG_PATH"
fi
# Autotools components source nexaris-autogen and need the nexaris-*.m4
# macros at autoreconf time. Prefer the installed copies in the prefix,
# but always fall back to the in-tree nexaris-common macros dir so
# --no-install and --only builds work without a prior install.
export PATH="$PREFIX/bin:$SCRIPT_DIR/stage/usr/bin:$SCRIPT_DIR/nexaris-common-master/macros:$PATH"
export ACLOCAL_PATH="$SCRIPT_DIR/nexaris-common-master/macros:$PREFIX/share/aclocal:$SCRIPT_DIR/stage/usr/share/aclocal${ACLOCAL_PATH:+:$ACLOCAL_PATH}"

log "Installing build tools and Nexaris dependencies with dnf"
# shellcheck disable=SC2206
packages=(
    autoconf-archive
    automake
    cairo-gobject-devel
    dconf-devel
    dbus-glib-devel
    desktop-file-utils
    expat-devel
    gcc
    gcc-c++
    git
    gobject-introspection-devel
    gtk4-layer-shell-devel
    gtk4-devel
    iso-codes-devel
    itstool
    json-glib-devel
    libSM-devel
    libcanberra-devel
    libexif-devel
    #libnexarismixer-devel
    libnotify-devel
    libsecret-devel
    libselinux-devel
    libsoup3-devel
    startup-notification-devel
    libX11-devel
    libXdamage-devel
    libXext-devel
    libXinerama-devel
    libXrandr-devel
    libXtst-devel
    make
   # nexaris-common
    meson
    ninja-build
    pkgconf-pkg-config
    pam-devel
    polkit-devel
    pulseaudio-libs-devel
    python3
    python3-gobject-devel
    redhat-rpm-config
    vte291-gtk4-devel
    wayfire
    wayland-devel
    wayland-protocols-devel
    xorg-x11-proto-devel
)

if [[ "$NO_DEPS" == true ]]; then
    log "Skipping dnf dependency install (--no-deps)"
elif [[ "$(id -u)" -eq 0 ]]; then
    run dnf install -y "${packages[@]}"
elif [[ "$NO_INSTALL" != true && "$PREFIX" == "/usr" ]] && command -v sudo >/dev/null 2>&1; then
    run_root dnf install -y "${packages[@]}"
else
    log "Skipping dnf dependency install (not root); using existing system packages"
fi
require_command meson
require_command ninja
require_command make
require_command pkg-config

log "Configuring and building ${#projects[@]} local projects"

# Preflight: report every unavailable selected project up front instead
# of aborting mid-build on the first missing one. With
# --skip-unavailable they are skipped below; build failures are never
# masked as "skipped".
unavailable_projects=()
for project in "${projects[@]}"; do
    project_available "$SCRIPT_DIR/$project" || unavailable_projects+=("$project")
done
if ((${#unavailable_projects[@]})) && [[ "$SKIP_UNAVAILABLE" != true ]]; then
    fail "Unavailable project(s): ${unavailable_projects[*]} (use --skip-unavailable to continue without them)"
fi

# Preflight: builds run under sudo leave root-owned artifacts behind
# (builddir_installer/, autotools .libs/), after which unprivileged
# rebuilds die with opaque meson/make PermissionErrors on every project.
# Detect unwritable artifacts up front and name the fix.
if [[ "$(id -u)" -ne 0 ]]; then
    unwritable_projects=()
    for project in "${projects[@]}"; do
        directory="$SCRIPT_DIR/$project"
        [[ -d "$directory" ]] || continue
        build_dir="$directory/builddir_installer"
        if [[ -d "$build_dir" ]] && [[ -n "$(find "$build_dir" \! -writable -print -quit 2>/dev/null)" ]]; then
            unwritable_projects+=("$directory")
            continue
        fi
        if ! check_meson_project "$directory"; then
            libs_dir="$(find "$directory" -maxdepth 3 -type d -name .libs \! -writable -print -quit 2>/dev/null)"
            [[ -n "$libs_dir" ]] && unwritable_projects+=("$directory")
        fi
    done
    if ((${#unwritable_projects[@]})); then
        fail "Unwritable build artifacts from a previous root/sudo build in: ${unwritable_projects[*]}. Reclaim them with: sudo chown -R \"$(id -un)\" ${unwritable_projects[*]}"
    fi
fi

for project in "${projects[@]}"; do
    directory="$SCRIPT_DIR/$project"
    if [[ "$SKIP_UNAVAILABLE" == true ]] && ! project_available "$directory"; then
        skipped_projects+=("$project")
        log "SKIPPED: $project (source or build system unavailable)"
        continue
    fi
    log "Preparing $project"
    if [[ "$KEEP_GOING" == true ]]; then
        if build_project "$directory"; then
            built_count=$((built_count + 1))
        else
            failed_projects+=("$project")
            log "FAILED: $project (continuing)"
        fi
    else
        build_project "$directory"
        built_count=$((built_count + 1))
    fi
done

print_summary
if ((${#failed_projects[@]})); then
    printf 'ERROR: %d project(s) failed: %s\n' "${#failed_projects[@]}" "${failed_projects[*]}" >&2
    exit 1
fi

if [[ "$NO_INSTALL" == true ]]; then
    log "Build and test complete (--no-install: nothing installed)"
    exit 0
fi

log "Refreshing desktop database and icon cache"
if command -v update-desktop-database >/dev/null 2>&1 &&
   [[ -d "$PREFIX/share/applications" ]]; then
    run_root update-desktop-database "$PREFIX/share/applications"
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1 &&
   [[ -d "$PREFIX/share/icons/hicolor" ]]; then
    run_root gtk-update-icon-cache -f -t "$PREFIX/share/icons/hicolor"
fi

# Ensure the Wayland session launcher and desktop file are on the install
# prefix so the display manager can list the Nexaris session. meson install
# already places these under $PREFIX; this is a belt-and-suspenders copy in
# case the launcher was built into a separate staging tree.
if [[ -x "$PREFIX/bin/startnexariswayland" ]]; then
    :
elif [[ -x "$SCRIPT_DIR/nexaris-session-manager-master/builddir_installer/wayfire/startnexariswayland" ]]; then
    run_root install -m 0755 "$SCRIPT_DIR/nexaris-session-manager-master/builddir_installer/wayfire/startnexariswayland" "$PREFIX/bin/startnexariswayland"
fi

# When installing to the system prefix as root with --restart-gdm, restart
# GDM so the greeter rescans the wayland-sessions directory and the Nexaris
# session appears at the login screen. (Restarting GDM ends the current
# graphical session, so it is opt-in.)
if [[ "$RESTART_GDM" == true ]] && [[ "$(id -u)" -eq 0 ]] && [[ "$PREFIX" == /usr ]] && command -v systemctl >/dev/null 2>&1; then
    if systemctl is-active --quiet gdm 2>/dev/null; then
        log "Restarting GDM to refresh the session list"
        run systemctl restart gdm
    fi
elif [[ "$(id -u)" -eq 0 ]] && [[ "$PREFIX" == /usr ]] && command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet gdm 2>/dev/null; then
    log "Note: GDM is running; pass --restart-gdm to refresh the session list (ends the current session)"
fi

log "Installation complete"
cat <<EOF
Nexaris components were installed under $PREFIX.
To use the locally built session, select the Nexaris session at the display
manager or start it with your preferred session launcher.
EOF
